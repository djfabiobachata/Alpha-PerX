#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>
#include <array>
#include <vector>
#include "../Pattern.h"

// Sample playback engine. The sounds are real recordings (see Resources/samples and
// tools/build_samples.py); the user can replace any of them with a folder of WAV files.
namespace PerX::dsp
{
    // Topology-preserving-transform state variable filter (Zavalishin).
    struct Svf
    {
        float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
        void set (float fc, float q, float fs) noexcept
        {
            fc = juce::jlimit (10.0f, fs * 0.45f, fc);
            g = std::tan (juce::MathConstants<float>::pi * fc / fs);
            k = 1.0f / juce::jmax (0.05f, q);
            a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }
        void reset() noexcept { ic1 = ic2 = 0; }
        inline void process (float x, float& lp, float& bp, float& hp) noexcept
        {
            const float v3 = x - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
            lp = v2; bp = v1; hp = x - k * v1 - v2;
        }
    };

    //==============================================================================
    struct Sample
    {
        std::vector<float> data;   // mono, peak-normalised, padded with 4 zeros for interpolation
        double rate = 44100.0;
        int length() const noexcept { return (int) data.size() - 4; }
    };

    // Stroke banks: [lane][stroke 1..4][velocity layer 0..2] -> round robins.
    // Campana has two banks (two different bells).
    struct Kit
    {
        static constexpr int numLayers = 3;
        using RoundRobins = std::vector<Sample>;
        std::array<std::array<std::array<RoundRobins, numLayers>, 5>, numLanes> slots;
        std::array<std::array<RoundRobins, numLayers>, 5> bell2;
        juce::String name;
        bool isUser = false;
        int numFiles = 0;

        RoundRobins& bank (int lane, int stroke, int layer, int bellBank)
        {
            if (lane == Campana && bellBank == 1) return bell2[(size_t) stroke][(size_t) layer];
            return slots[(size_t) lane][(size_t) stroke][(size_t) layer];
        }
        bool strokeEmpty (int lane, int stroke, int bellBank) const
        {
            auto& s = (lane == Campana && bellBank == 1) ? bell2[(size_t) stroke] : slots[(size_t) lane][(size_t) stroke];
            for (auto& l : s) if (! l.empty()) return false;
            return true;
        }
        const RoundRobins* find (int lane, int stroke, int layer, int bellBank) const noexcept
        {
            auto& s = (lane == Campana && bellBank == 1) ? bell2[(size_t) stroke] : slots[(size_t) lane][(size_t) stroke];
            for (int d = 0; d < numLayers; ++d)   // the requested layer, else the nearest available one
                for (int l : { layer - d, layer + d })
                    if (l >= 0 && l < numLayers && ! s[(size_t) l].empty())
                        return &s[(size_t) l];
            if (lane == Campana && bellBank == 1) return find (lane, stroke, layer, 0);
            return nullptr;
        }
    };

    // Parses names like "macho_open_v3_rr1.wav", "guira-long 2.wav", "Campana Mouth.wav", "bell2_neck.wav".
    inline bool parseSampleName (const juce::String& fileName, int& lane, int& stroke, int& layer, int& bellBank)
    {
        auto n = fileName.toLowerCase().upToLastOccurrenceOf (".", false, false).replaceCharacters ("- .", "___");
        juce::StringArray t;
        t.addTokens (n, "_", "");
        t.removeEmptyStrings();
        lane = stroke = -1; layer = 1; bellBank = 0;
        for (auto& s : t)
        {
            if (s == "guira" || s == juce::String (juce::CharPointer_UTF8 ("g\xc3\xbcira"))) lane = Guira;
            else if (s == "macho") lane = Macho;
            else if (s == "hembra") lane = Hembra;
            else if (s == "campana" || s == "bell" || s == "bell1" || s == "cowbell") lane = Campana;
            else if (s == "bell2" || s == "campana2") { lane = Campana; bellBank = 1; }
            else if (s == "short") stroke = GuiraShort;
            else if (s == "long") stroke = GuiraLong;
            else if (s == "open") stroke = DrumOpen;
            else if (s == "mute" || s == "muted" || s == "closed") stroke = DrumMute;
            else if (s == "slap") stroke = DrumSlap;
            else if (s == "tip" || s == "thumb") stroke = DrumTip;
            else if (s == "mouth") stroke = BellMouth;
            else if (s == "neck") stroke = BellNeck;
            else if (s.length() == 2 && s[0] == 'v' && juce::CharacterFunctions::isDigit (s[1]))
                layer = juce::jlimit (0, 2, s.getTrailingIntValue() - 1);
        }
        if (lane < 0 || stroke < 0) return false;
        if (lane == Guira)   return stroke == GuiraShort || stroke == GuiraLong;
        if (lane == Campana) return stroke == BellMouth || stroke == BellNeck;
        return stroke >= DrumOpen && stroke <= DrumTip;
    }

    inline bool readSample (juce::AudioFormatReader& r, Sample& out, double maxSeconds = 4.0)
    {
        const int len = (int) juce::jmin ((juce::int64) (r.sampleRate * maxSeconds), r.lengthInSamples);
        if (len < 16 || r.sampleRate < 8000) return false;
        const int nch = (int) juce::jmax (1u, r.numChannels);
        juce::AudioBuffer<float> b (nch, len);
        r.read (&b, 0, len, 0, true, true);
        out.rate = r.sampleRate;
        out.data.assign ((size_t) len + 4, 0.0f);
        for (int c = 0; c < nch; ++c)
            for (int i = 0; i < len; ++i)
                out.data[(size_t) i] += b.getSample (c, i) / (float) nch;
        float pk = 0.0f;
        for (int i = 0; i < len; ++i) pk = juce::jmax (pk, std::abs (out.data[(size_t) i]));
        if (pk < 1.0e-5f) return false;
        for (auto& v : out.data) v /= pk;   // every sample at the same peak: velocity sets the level
        const int fo = juce::jmin (len, (int) (r.sampleRate * 0.002));   // never click at the end
        for (int i = 0; i < fo; ++i) out.data[(size_t) (len - 1 - i)] *= (float) i / (float) fo;
        return true;
    }

    //==============================================================================
    // One playing sample: cubic interpolation, tone filter, decay and gate envelopes, choke.
    class SampleVoice
    {
    public:
        bool active = false;
        int age = 0;

        void prepare (float sampleRate) noexcept { fs = sampleRate; active = false; }

        void trigger (const Sample& s, float gainIn, float pitch, float decay, float gateSec, float toneIn) noexcept
        {
            data = s.data.data();
            len = s.length();
            pos = 0.0;
            inc = s.rate / (double) fs * (double) pitch;
            gain = gainIn;
            env = 1.0f;
            // Decay < 100 % shortens the natural ring with an exponential fade after the attack
            decayCoef = decay >= 0.995f ? 1.0f : std::exp (-1.0f / (juce::jmax (0.01f, 0.3f * decay * decay) * fs));
            decayStart = (int) (0.012f * fs);
            gate = gateSec > 0.0f ? (int) (gateSec * fs) : -1;
            gateCoef = std::exp (-1.0f / (0.025f * fs));
            tone = juce::jlimit (-1.0f, 1.0f, toneIn);
            if (tone < 0.0f) filter.set (juce::jmap (-tone, 18000.0f, 1800.0f), 0.6f, fs);
            else             filter.set (2800.0f, 0.6f, fs);
            filter.reset();
            choking = false; t = 0; age = 0; active = len > 0;
        }

        void choke (float seconds) noexcept
        {
            if (active && ! choking) { choking = true; chokeCoef = std::exp (-1.0f / (juce::jmax (0.001f, seconds) * fs)); }
        }

        void render (float* out, int n) noexcept
        {
            for (int i = 0; i < n; ++i)
            {
                const int ip = (int) pos;
                if (ip >= len) { active = false; break; }
                const float f = (float) (pos - ip);
                const float xm1 = ip > 0 ? data[ip - 1] : 0.0f, x0 = data[ip], x1 = data[ip + 1], x2 = data[ip + 2];
                const float c1 = 0.5f * (x1 - xm1);                                  // 4-point Hermite
                const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
                const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
                float x = ((c3 * f + c2) * f + c1) * f + x0;

                if (tone != 0.0f)
                {
                    float lp, bp, hp;
                    filter.process (x, lp, bp, hp);
                    x = tone < 0.0f ? lp : x + hp * tone * 1.3f;
                }

                if (t > decayStart) env *= decayCoef;
                if (gate >= 0 && t > gate) env *= gateCoef;
                if (choking) env *= chokeCoef;

                out[i] += x * gain * env;
                pos += inc;
                ++t;
                if (env < 0.0003f) { active = false; break; }
            }
            ++age;
        }

    private:
        float fs = 48000.0f;
        const float* data = nullptr;
        int len = 0, t = 0, decayStart = 0, gate = -1;
        double pos = 0, inc = 1;
        float gain = 1, env = 1, decayCoef = 1, gateCoef = 1, chokeCoef = 1, tone = 0;
        bool choking = false;
        Svf filter;
    };

    struct SoundParams
    {
        int model = 0;
        float tuneSemis = 0.0f;  // -12..12
        float decay = 1.0f;      // 0.2..1
        float tone = 0.0f;       // -1..1
    };

    // Character presets per model, added to the user's Tone and multiplied with Decay
    struct Character { float tone, decay; int bellBank; };
    inline Character guiraCharacter (int m) { static const Character c[] = { { 0, 1, 0 }, { 0.45f, 1, 0 }, { -0.35f, 1, 0 }, { 0.1f, 0.55f, 0 } }; return c[juce::jlimit (0, 3, m)]; }
    inline Character bongoCharacter (int m) { static const Character c[] = { { 0, 1, 0 }, { -0.3f, 1, 0 }, { 0.4f, 1, 0 }, { 0.15f, 0.5f, 0 } }; return c[juce::jlimit (0, 3, m)]; }
    inline Character bellCharacter  (int m) { static const Character c[] = { { 0, 1, 0 }, { 0, 1, 1 }, { 0.45f, 0.8f, 0 } }; return c[juce::jlimit (0, 2, m)]; }

    inline juce::StringArray guiraModels() { return { "Natural", "Bright", "Dark", "Tight" }; }
    inline juce::StringArray bongoModels() { return { "Natural", "Warm", "Bright", "Tight" }; }
    inline juce::StringArray bellModels()  { return { "Mambo Bell", "Big Bell", "Bright Bell" }; }
}
