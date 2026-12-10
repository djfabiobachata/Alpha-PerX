#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include "Pattern.h"

namespace PerX
{
    struct ExportOptions
    {
        uint32_t laneMask = 0x7;
        double bpm = 128.0;
        float swing = 0.0f;
        float humanize = 0.0f;
        int style = 0;
    };

    // Standard MIDI file (type 1, 960 PPQ, channel 10) of the whole pattern.
    juce::MidiFile buildMidiFile (const Pattern&, const ExportOptions&);

    // Writes the MIDI file into a temporary folder (for drag & drop) and returns it.
    juce::File writeTempMidiFile (const Pattern&, const ExportOptions&);

    juce::String suggestedFileName (const Pattern&, const ExportOptions&, const juce::String& extension = ".mid");
    constexpr uint32_t allLanes = (1u << numLanes) - 1u;

    // A folder in the temp directory used for drag & drop files
    juce::File dragFolder();
    bool writeWavFile (const juce::AudioBuffer<float>&, double sampleRate, const juce::File&);
}
