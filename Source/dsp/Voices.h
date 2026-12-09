#pragma once

#include <juce_core/juce_core.h>
#include <cmath>
#include <array>

// Synthesized percussion voices. No samples: every hit is computed from small physical models.
// All voices are allocation-free and branch-light; the audio thread only calls trigger() and render().
namespace PerX::dsp
{
    constexpr float twoPi = juce::MathConstants<float>::twoPi;

    struct Noise
    {
        uint32_t s = 0x12345678u;
        void seed (uint32_t v) noexcept { s = v ? v : 0x9e3779b9u; }
        inline float next() noexcept
        {
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            return (float) (int32_t) s * (1.0f / 2147483648.0f);
        }
    };

    // Topology-preserving-transform state variable filter (Zavalishin). Stable under modulation.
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
        // returns band-pass; low/high available through refs
        inline float process (float x, float& lp, float& hp) noexcept
        {
            const float v3 = x - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
            lp = v2; hp = x - k * v1 - v2;
            return v1;
        }
        inline float bp (float x) noexcept { float l, h; return process (x, l, h); }
        inline float hp (float x) noexcept { float l, h; process (x, l, h); return h; }
        inline float lp (float x) noexcept { float l, h; process (x, l, h); return l; }
    };

    // Damped sinusoid computed by complex rotation (no sin() per sample).
    struct Mode
    {
        float re = 0, im = 0, c = 1, s = 0, r = 1;
        void start (float amp) noexcept { re = 0; im = amp; }
        void setFreq (float hz, float fs, float decaySec) noexcept
        {
            const float w = twoPi * juce::jlimit (1.0f, fs * 0.45f, hz) / fs;
            c = std::cos (w); s = std::sin (w);
            r = std::exp (-1.0f / (juce::jmax (0.0005f, decaySec) * fs));
        }
        inline float tick() noexcept
        {
            const float nr = (re * c - im * s) * r;
            const float ni = (re * s + im * c) * r;
            re = nr; im = ni;
            return im;
        }
        // Adds energy in phase (used for the excitation of resonant modes)
        inline void excite (float x) noexcept { im += x; }
    };

    //==============================================================================
    struct SoundParams
    {
        int model = 0;
        float tuneSemis = 0.0f;  // -12..12
        float decay = 1.0f;      // 0.25..2 (scale)
        float tone = 0.0f;       // -1..1
    };

    //==============================================================================
    // GUIRA: a brush/fork scraped over a ridged steel cylinder.
    // Noise is gated by a "ridge" pulse train (the fork crossing each ridge), then shaped by
    // the metallic resonances of the cylinder. Long strokes sweep the scrape speed.
    class GuiraVoice
    {
    public:
        bool active = false;
        int age = 0;

        void prepare (float sampleRate, uint32_t seed) noexcept { fs = sampleRate; noise.seed (seed); }

        void trigger (int stroke, float velocity, float lengthSec, const SoundParams& sp) noexcept
        {
            struct Model { float hp, f1, f2, f3, q, ridge, grit, bright; };
            static const Model models[] = {
                { 2300.0f, 3400.0f, 5900.0f,  9200.0f, 7.0f, 950.0f,  0.70f, 0.55f },   // Classic Steel
                { 3200.0f, 4300.0f, 7200.0f, 11000.0f, 9.0f, 1250.0f, 0.60f, 0.85f },   // Bright Bachatera
                { 1600.0f, 2500.0f, 4300.0f,  6900.0f, 5.0f, 720.0f,  0.90f, 0.30f },   // Dark Vintage
                { 2800.0f, 3900.0f, 6500.0f, 10100.0f, 8.0f, 1100.0f, 0.55f, 0.65f },   // Tight Studio
            };
            const auto& m = models[juce::jlimit (0, 3, sp.model)];
            const float tune = std::pow (2.0f, sp.tuneSemis / 12.0f);
            const float toneMul = std::pow (2.0f, sp.tone * 0.6f);

            longStroke = stroke == 2;
            vel = juce::jlimit (0.05f, 1.0f, velocity);
            grit = m.grit;
            bright = juce::jlimit (0.0f, 1.0f, m.bright + sp.tone * 0.3f);
            ridgeRate = m.ridge * tune * (0.85f + 0.3f * vel);

            hpf.set (m.hp * toneMul, 0.7f, fs);
            bp1.set (m.f1 * tune * toneMul, m.q, fs);
            bp2.set (m.f2 * tune * toneMul, m.q, fs);
            bp3.set (m.f3 * tune * toneMul, m.q * 1.2f, fs);
            air.set (juce::jmin (fs * 0.42f, 12500.0f * toneMul), 0.7f, fs);
            hpf.reset(); bp1.reset(); bp2.reset(); bp3.reset(); air.reset();

            const float dScale = juce::jlimit (0.25f, 2.0f, sp.decay);
            attack = (longStroke ? 0.004f : 0.0008f) * fs;
            hold = longStroke ? juce::jlimit (0.03f, 0.6f, lengthSec * 0.8f * dScale) * fs : 0.006f * fs;
            relCoef = std::exp (-1.0f / ((longStroke ? 0.035f : 0.018f) * dScale * fs));
            sweepLen = juce::jmax (1.0f, attack + hold);

            t = 0; env = 0; phase = 0; ridgeJitter = 1.0f; choking = false; active = true; age = 0;
            static const float modelGain[] = { 1.0f, 0.8f, 0.75f, 0.9f };
            gain = vel * (longStroke ? 0.066f : 0.076f) * modelGain[juce::jlimit (0, 3, sp.model)];
        }

        void choke() noexcept { if (active) { choking = true; chokeCoef = std::exp (-1.0f / (0.004f * fs)); } }

        // Adds mono output to out[0..n)
        void render (float* out, int n) noexcept
        {
            for (int i = 0; i < n; ++i)
            {
                // envelope
                float target;
                if (choking) { env *= chokeCoef; target = env; }
                else if (t < attack) target = env = t / attack;
                else if (t < attack + hold) target = env = 1.0f;
                else { env *= relCoef; target = env; }
                (void) target;

                // scrape speed sweep: slower at the edges of a long stroke, fastest in the middle
                float rate = ridgeRate;
                if (longStroke)
                {
                    const float x = juce::jmin (1.0f, t / sweepLen);
                    rate *= 0.65f + 0.55f * std::sin (juce::MathConstants<float>::pi * x);
                }
                phase += rate * ridgeJitter / fs;
                if (phase >= 1.0f) { phase -= 1.0f; ridgeJitter = 0.88f + 0.24f * (noise.next() * 0.5f + 0.5f); }

                // ridge click: sharp decaying pulse each time the fork crosses a ridge
                const float p = 1.0f - phase;
                const float p2 = p * p, p4 = p2 * p2;
                const float click = p4 * p4;

                const float n0 = noise.next();
                const float exc = n0 * ((1.0f - grit) * 0.55f + grit * click * 2.2f);

                const float h = hpf.hp (exc);
                const float metal = bp1.bp (h) * 0.95f + bp2.bp (h) * 0.8f + bp3.bp (h) * (0.25f + 0.35f * bright);
                const float sizzle = air.hp (h) * bright;
                out[i] += (metal * 1.6f + h * 0.35f + sizzle * 0.6f) * env * gain;

                ++t;
                if (env < 0.0002f && t > attack) { active = false; break; }
            }
            ++age;
        }

    private:
        float fs = 48000.0f;
        Noise noise;
        Svf hpf, bp1, bp2, bp3, air;
        bool longStroke = false, choking = false;
        float vel = 1, grit = 0.7f, bright = 0.5f, ridgeRate = 1000, ridgeJitter = 1, phase = 0;
        float attack = 1, hold = 1, relCoef = 0.99f, chokeCoef = 0.99f, sweepLen = 1, env = 0, gain = 1, t = 0;
    };

    //==============================================================================
    // BONGO: membrane modes (circular membrane ratios, adjusted for the small bongo shell)
    // excited by a short filtered noise burst (the hand). Strokes change damping and excitation.
    class BongoVoice
    {
    public:
        static constexpr int numModes = 6;
        bool active = false;
        int age = 0;

        void prepare (float sampleRate, uint32_t seed) noexcept { fs = sampleRate; noise.seed (seed); }

        void trigger (bool highDrum, int stroke, float velocity, const SoundParams& sp) noexcept
        {
            struct Model { float fHigh, fLow, decay, ratios[numModes], amps[numModes], noiseFreq, noiseAmt; };
            static const Model models[] = {
                // Wood Classic: warm, round
                { 430.0f, 262.0f, 0.10f, { 1.0f, 1.52f, 1.98f, 2.44f, 2.92f, 3.50f }, { 1.0f, 0.50f, 0.34f, 0.22f, 0.14f, 0.08f }, 2200.0f, 0.55f },
                // Fiberglass: brighter, longer ring
                { 470.0f, 285.0f, 0.13f, { 1.0f, 1.58f, 2.11f, 2.60f, 3.12f, 3.71f }, { 1.0f, 0.62f, 0.48f, 0.34f, 0.24f, 0.15f }, 3200.0f, 0.65f },
                // Vintage Skin: darker, more thump, shorter
                { 400.0f, 240.0f, 0.08f, { 1.0f, 1.49f, 1.93f, 2.37f, 2.85f, 3.36f }, { 1.0f, 0.40f, 0.24f, 0.14f, 0.08f, 0.05f }, 1500.0f, 0.75f },
                // Tight Studio: high tuning, punchy and dry
                { 505.0f, 310.0f, 0.065f, { 1.0f, 1.55f, 2.03f, 2.50f, 3.00f, 3.60f }, { 1.0f, 0.55f, 0.40f, 0.28f, 0.18f, 0.10f }, 2800.0f, 0.60f },
            };
            const auto& m = models[juce::jlimit (0, 3, sp.model)];
            const float tune = std::pow (2.0f, sp.tuneSemis / 12.0f);
            const float dScale = juce::jlimit (0.25f, 2.0f, sp.decay);
            const float tone = juce::jlimit (-1.0f, 1.0f, sp.tone);
            vel = juce::jlimit (0.05f, 1.0f, velocity);

            base = (highDrum ? m.fHigh : m.fLow) * tune;
            float decay = m.decay * (highDrum ? 1.0f : 1.35f) * dScale;
            float upperDamp = 1.0f, upperGain = 1.0f + tone * 0.6f, exAmt = m.noiseAmt, exDecay = 0.0025f, exFreq = m.noiseFreq;
            glideDepth = 0.045f + 0.04f * vel;
            float level = 1.0f;

            switch (stroke)
            {
                case 2: // Muted (closed tone): fingers stay on the skin
                    decay = 0.032f * dScale; upperDamp = 2.2f; upperGain *= 0.8f; exAmt *= 1.1f; exDecay = 0.003f; level = 0.85f; break;
                case 3: // Slap: sharp, cracking
                    decay = 0.055f * dScale; upperDamp = 1.2f; upperGain *= 1.7f; exAmt *= 2.2f; exDecay = 0.006f; exFreq *= 1.6f; glideDepth *= 1.6f; level = 0.75f; break;
                case 4: // Tip / thumb: soft, short, mostly fundamental
                    decay = 0.025f * dScale; upperDamp = 3.0f; upperGain *= 0.35f; exAmt *= 0.5f; exDecay = 0.0015f; glideDepth *= 0.5f; level = 0.55f; break;
                default: break; // Open
            }

            for (int i = 0; i < numModes; ++i)
            {
                ratio[i] = m.ratios[i];
                dec[i] = decay / (1.0f + upperDamp * 0.45f * (float) i);
                const float a = i == 0 ? 1.0f : m.amps[i] * upperGain;
                modes[i].start (a * (0.55f + 0.45f * vel));
                modes[i].setFreq (base * ratio[i] * (1.0f + glideDepth), fs, dec[i]);
            }

            exFilter.set (exFreq * (1.0f + 0.4f * tone), 1.1f, fs);
            exFilter.reset();
            exEnv = 1.0f;
            exCoef = std::exp (-1.0f / (exDecay * fs));
            exGain = exAmt * (0.4f + 0.6f * vel);
            glide = 1.0f;
            glideCoef = std::exp (-1.0f / (0.012f * fs));
            gain = vel * level * 0.19f;
            env = 1.0f; choking = false; active = true; counter = 0; age = 0;
            silenceSamples = 0;
        }

        void choke (float seconds = 0.012f) noexcept
        {
            if (active && ! choking) { choking = true; chokeCoef = std::exp (-1.0f / (seconds * fs)); }
        }

        void render (float* out, int n) noexcept
        {
            for (int i = 0; i < n; ++i)
            {
                // pitch glide (skin tension drop after the hit), coefficients updated every 32 samples
                if ((counter++ & 31) == 0)
                {
                    glide *= std::pow (glideCoef, 32.0f);
                    const float f = base * (1.0f + glideDepth * glide);
                    for (int k = 0; k < numModes; ++k)
                    {
                        const float w = twoPi * juce::jmin (f * ratio[k], fs * 0.45f) / fs;
                        modes[k].c = std::cos (w); modes[k].s = std::sin (w);
                    }
                }

                float y = 0.0f;
                for (int k = 0; k < numModes; ++k) y += modes[k].tick();

                float ex = 0.0f;
                if (exEnv > 0.0005f)
                {
                    ex = exFilter.bp (noise.next()) * exEnv * exGain;
                    exEnv *= exCoef;
                }

                if (choking) env *= chokeCoef;
                const float s = (y + ex * 2.5f) * gain * env;
                out[i] += s;

                if (std::abs (s) < 1.0e-5f) { if (++silenceSamples > 256 && exEnv < 0.0005f) { active = false; break; } }
                else silenceSamples = 0;
                if (env < 0.0005f) { active = false; break; }
            }
            ++age;
        }

    private:
        float fs = 48000.0f;
        Noise noise;
        Mode modes[numModes];
        float ratio[numModes] {}, dec[numModes] {};
        Svf exFilter;
        float base = 400, vel = 1, glide = 1, glideCoef = 0.99f, glideDepth = 0.05f;
        float exEnv = 0, exCoef = 0.99f, exGain = 0.5f, gain = 0.4f, env = 1, chokeCoef = 0.99f;
        bool choking = false;
        uint32_t counter = 0;
        int silenceSamples = 0;
    };

    //==============================================================================
    // CAMPANA (bongo bell): a few strongly inharmonic plate modes plus a stick click.
    class BellVoice
    {
    public:
        static constexpr int numModes = 5;
        bool active = false;
        int age = 0;

        void prepare (float sampleRate, uint32_t seed) noexcept { fs = sampleRate; noise.seed (seed); }

        void trigger (int stroke, float velocity, const SoundParams& sp) noexcept
        {
            struct Model { float f0, decay, ratios[numModes], amps[numModes]; };
            static const Model models[] = {
                { 720.0f, 0.42f, { 1.0f, 1.48f, 2.09f, 2.76f, 3.62f }, { 1.0f, 0.85f, 0.30f, 0.20f, 0.10f } }, // Mambo Bell
                { 900.0f, 0.36f, { 1.0f, 1.52f, 2.24f, 2.98f, 4.05f }, { 1.0f, 0.70f, 0.40f, 0.28f, 0.16f } }, // Bright Bell
                { 560.0f, 0.50f, { 1.0f, 1.44f, 1.98f, 2.61f, 3.40f }, { 1.0f, 0.90f, 0.25f, 0.14f, 0.07f } }, // Dark Bell
            };
            const auto& m = models[juce::jlimit (0, 2, sp.model)];
            const float tune = std::pow (2.0f, sp.tuneSemis / 12.0f);
            const float dScale = juce::jlimit (0.25f, 2.0f, sp.decay);
            const float tone = juce::jlimit (-1.0f, 1.0f, sp.tone);
            vel = juce::jlimit (0.05f, 1.0f, velocity);

            const bool neck = stroke == 2;   // neck: higher, choked by the hand
            const float f0 = m.f0 * tune * (neck ? 1.32f : 1.0f);
            const float decay = m.decay * dScale * (neck ? 0.22f : 1.0f);
            for (int i = 0; i < numModes; ++i)
            {
                const float a = i < 2 ? m.amps[i] : m.amps[i] * (1.0f + tone * 0.8f);
                modes[i].start (a * (0.6f + 0.4f * vel));
                modes[i].setFreq (f0 * m.ratios[i], fs, decay / (1.0f + 0.5f * (float) i));
            }
            click.set (4200.0f * (1.0f + 0.3f * tone), 0.9f, fs);
            click.reset();
            clickEnv = 1.0f;
            clickCoef = std::exp (-1.0f / (0.0012f * fs));
            gain = vel * (neck ? 0.24f : 0.31f);
            env = 1.0f; choking = false; active = true; age = 0; silenceSamples = 0;
        }

        void choke() noexcept { if (active && ! choking) { choking = true; chokeCoef = std::exp (-1.0f / (0.01f * fs)); } }

        void render (float* out, int n) noexcept
        {
            for (int i = 0; i < n; ++i)
            {
                float y = 0.0f;
                for (int k = 0; k < numModes; ++k) y += modes[k].tick();
                // gentle saturation: a cowbell is loud and a bit gritty
                y = y / (1.0f + std::abs (y) * 0.6f);
                float c = 0.0f;
                if (clickEnv > 0.0005f) { c = click.bp (noise.next()) * clickEnv * 1.4f; clickEnv *= clickCoef; }
                if (choking) env *= chokeCoef;
                const float s = (y + c) * gain * env;
                out[i] += s;
                if (std::abs (s) < 1.0e-5f) { if (++silenceSamples > 256 && clickEnv < 0.0005f) { active = false; break; } }
                else silenceSamples = 0;
                if (env < 0.0005f) { active = false; break; }
            }
            ++age;
        }

    private:
        float fs = 48000.0f;
        Noise noise;
        Mode modes[numModes];
        Svf click;
        float vel = 1, clickEnv = 0, clickCoef = 0.99f, gain = 0.3f, env = 1, chokeCoef = 0.99f;
        bool choking = false;
        int silenceSamples = 0;
    };

    inline juce::StringArray guiraModels() { return { "Classic Steel", "Bright Bachatera", "Dark Vintage", "Tight Studio" }; }
    inline juce::StringArray bongoModels() { return { "Wood Classic", "Fiberglass", "Vintage Skin", "Tight Studio" }; }
    inline juce::StringArray bellModels()  { return { "Mambo Bell", "Bright Bell", "Dark Bell" }; }
}
