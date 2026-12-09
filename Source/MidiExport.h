#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "Pattern.h"

namespace PerX
{
    struct ExportOptions
    {
        uint32_t laneMask = 0xf;
        double bpm = 128.0;
        float swing = 0.0f;
        float humanize = 0.0f;
        int style = 0;
    };

    // Standard MIDI file (type 1, 960 PPQ, channel 10) of the whole pattern.
    juce::MidiFile buildMidiFile (const Pattern&, const ExportOptions&);

    // Writes the MIDI file into a temporary folder (for drag & drop) and returns it.
    juce::File writeTempMidiFile (const Pattern&, const ExportOptions&);

    juce::String suggestedFileName (const Pattern&, const ExportOptions&);
}
