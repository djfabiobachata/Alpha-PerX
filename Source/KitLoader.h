#pragma once

#include "dsp/Sampler.h"
#include <memory>

namespace PerX
{
    // The built-in kit: real recordings compiled into the plugin.
    std::unique_ptr<dsp::Kit> loadFactoryKit();

    // A folder of WAV / AIFF / FLAC files named like "guira_long_1.wav", "macho_open_v2.wav", "campana_neck.wav".
    // Strokes that are not in the folder keep the factory sound. Returns nullptr if no file matched.
    std::unique_ptr<dsp::Kit> loadUserKit (const juce::File& folder, const dsp::Kit& factory, juce::String& report);
}
