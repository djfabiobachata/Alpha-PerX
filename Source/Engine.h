#pragma once

#include "dsp/Sampler.h"

namespace PerX
{
    // The voice pools of the three lanes. Used by the real-time processor and,
    // as separate instances, by the offline renderer (WAV stems).
    struct VoiceEngine
    {
        std::array<dsp::SampleVoice, 4> guira;
        std::array<dsp::SampleVoice, 6> macho, hembra;
        std::array<std::array<uint32_t, 5>, numLanes> roundRobin {};
        dsp::SoundParams guiraSp, bongoSp;
        const dsp::Kit* kit = nullptr;

        void prepare (float sampleRate) noexcept
        {
            for (auto& v : guira)  v.prepare (sampleRate);
            for (auto& v : macho)  v.prepare (sampleRate);
            for (auto& v : hembra) v.prepare (sampleRate);
        }

        void stopAll() noexcept
        {
            for (auto& v : guira)  v.active = false;
            for (auto& v : macho)  v.active = false;
            for (auto& v : hembra) v.active = false;
        }

        // Adds lane output (mono) to out[0..n)
        void renderLane (int lane, float* out, int n) noexcept
        {
            auto run = [out, n] (auto& pool) { for (auto& v : pool) if (v.active) v.render (out, n); };
            if (lane == Guira) run (guira);
            else if (lane == Macho) run (macho);
            else run (hembra);
        }

        void trigger (int lane, int stroke, float vel, float lengthSec) noexcept
        {
    if (kit == nullptr || lane < 0 || lane >= numLanes || stroke < 1 || stroke > 4) return;

    auto pickVoice = [] (auto& pool) -> dsp::SampleVoice&
    {
        int best = 0, oldest = -1;
        for (int i = 0; i < (int) pool.size(); ++i)
        {
            if (! pool[(size_t) i].active) return pool[(size_t) i];
            if (pool[(size_t) i].age > oldest) { oldest = pool[(size_t) i].age; best = i; }
        }
        return pool[(size_t) best];
    };

    const dsp::SoundParams& sp = lane == Guira ? guiraSp : bongoSp;
    const dsp::Character ch = lane == Guira ? dsp::guiraCharacter (sp.model) : dsp::bongoCharacter (sp.model);
    vel = juce::jlimit (0.01f, 1.0f, vel);
    const int layer = vel < 0.45f ? 0 : vel < 0.8f ? 1 : 2;
    const auto* rrs = kit->find (lane, stroke, layer);
    if (rrs == nullptr || rrs->empty()) return;
    auto& counter = roundRobin[(size_t) lane][(size_t) stroke];
    const auto& sample = (*rrs)[(size_t) (counter++ % (uint32_t) rrs->size())];

    // Relative stroke levels (samples are peak-normalised; velocity sets the dynamics)
    static const float strokeGain[numLanes][5] = {
        { 0, 0.58f, 0.55f, 0, 0 },          // guira short / long
        { 0, 0.62f, 0.50f, 0.60f, 0.24f },  // macho open / muted / slap / tip
        { 0, 0.66f, 0.52f, 0.62f, 0.26f },  // hembra
    };
    const float gain = strokeGain[lane][stroke] * std::pow (vel, 1.35f);
    const float pitch = std::pow (2.0f, sp.tuneSemis / 12.0f);
    const float decay = juce::jlimit (0.05f, 1.0f, sp.decay * ch.decay);
    const float tone = juce::jlimit (-1.0f, 1.0f, sp.tone + ch.tone);

    switch (lane)
    {
        case Guira:
        {
            for (auto& v : guira) v.choke (0.006f);            // a new stroke stops the previous scrape
            const float gate = stroke == GuiraLong ? juce::jmax (0.06f, lengthSec * (0.55f + 0.45f * sp.decay)) : -1.0f;
            pickVoice (guira).trigger (sample, gain, pitch, stroke == GuiraShort ? decay : 1.0f, gate, tone);
            break;
        }
        case Macho:
        case Hembra:
        {
            auto& pool = lane == Macho ? macho : hembra;
            const float chokeTime = stroke == DrumOpen || stroke == DrumSlap ? 0.03f : 0.08f;  // the hand damps the skin
            for (auto& v : pool) v.choke (chokeTime);
            pickVoice (pool).trigger (sample, gain, pitch, decay, -1.0f, tone);
            break;
        }
        default: break;
    }
        }
    };
}
