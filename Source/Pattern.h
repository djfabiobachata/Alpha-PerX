#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <cstdint>

// Pattern model and the rhythm generator.
// Everything here is plain data, so the audio thread can read a Pattern without locks.
namespace PerX
{
    enum Lane { Guira = 0, Macho, Hembra, Campana, numLanes };
    enum Style { Derecho = 0, Majao, Mambo, numStyles };

    // Stroke ids per lane (0 = rest).
    enum GuiraStroke : uint8_t { GuiraShort = 1, GuiraLong = 2 };
    enum DrumStroke  : uint8_t { DrumOpen = 1, DrumMute = 2, DrumSlap = 3, DrumTip = 4 };
    enum BellStroke  : uint8_t { BellMouth = 1, BellNeck = 2 };

    constexpr int stepsPerBeat = 4;
    constexpr int stepsPerBar  = 16;
    constexpr int maxBars      = 32;
    constexpr int maxSteps     = maxBars * stepsPerBar;

    struct Step
    {
        uint8_t stroke = 0;   // 0 = rest
        uint8_t vel    = 0;   // 1..127
        uint8_t len    = 1;   // length in 16ths (gates MIDI note length, guira scrape length)
        uint8_t pad    = 0;
    };

    struct Pattern
    {
        int bars = 4;
        std::array<std::array<Step, maxSteps>, numLanes> steps {};
        std::array<uint32_t, numLanes> laneSeed { 1, 2, 3, 4 };
        uint32_t settingsHash = 0;  // generator settings this pattern was generated from

        int numSteps() const noexcept { return bars * stepsPerBar; }
        void clearLane (int lane) noexcept { for (auto& s : steps[(size_t) lane]) s = {}; }
    };

    struct GenSettings
    {
        int style = Derecho;
        int bars = 4;
        int fillEvery = 4;       // 0 = no fills, otherwise every N bars
        float variation = 0.35f; // 0..1
        float density = 0.5f;    // 0..1
        uint32_t hash() const noexcept;
    };

    // Regenerates the lanes whose bit is set in laneMask. Other lanes are kept; if the
    // pattern length changed they are extended by repeating their existing content.
    void generate (Pattern&, const GenSettings&, uint32_t laneMask);

    // Resize to a new bar count without regenerating (repeats content when growing).
    void resizePattern (Pattern&, int newBars);

    // Names / display
    juce::StringArray styleNames();
    juce::StringArray barChoices();         // "1","2","4","8","16","32"
    int barsForIndex (int index) noexcept;
    juce::StringArray fillChoices();        // "OFF","2","4","8"
    int fillForIndex (int index) noexcept;
    juce::String laneName (int lane);
    juce::String laneShortName (int lane);
    int numStrokes (int lane) noexcept;
    juce::String strokeName (int lane, int stroke);
    uint8_t defaultVelocity (int lane, int stroke) noexcept;

    // MIDI mapping (shared by MIDI export, MIDI output and the MIDI input that plays the sounds)
    int midiNoteFor (int lane, int stroke) noexcept;
    bool laneStrokeForNote (int note, int& lane, int& stroke) noexcept;

    // Deterministic per-hit hash used for humanize (same result for the same hit every time it is asked).
    inline uint32_t hash32 (uint32_t x) noexcept
    {
        x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
        return x;
    }
    inline float hashToBipolar (uint32_t h) noexcept { return (float) (h & 0xffffff) / (float) 0x7fffff - 1.0f; }

    // Swing (0..1 -> delays odd 16ths by up to a third of a 16th) and humanize offsets, in quarter notes.
    double stepTimeOffsetPpq (int stepIndex, int lane, uint32_t loopIndex, float swing, float humanize, double bpm) noexcept;
    int humanizedVelocity (int vel, int stepIndex, int lane, uint32_t loopIndex, float humanize) noexcept;
}
