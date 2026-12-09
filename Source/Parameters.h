#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Pattern.h"
#include "dsp/Voices.h"

namespace ParamIDs
{
    // Generator
    inline constexpr const char* style     = "style";
    inline constexpr const char* bars      = "bars";
    inline constexpr const char* fills     = "fills";
    inline constexpr const char* variation = "variation";
    inline constexpr const char* density   = "density";
    inline constexpr const char* swing     = "swing";
    inline constexpr const char* humanize  = "humanize";

    // Transport / MIDI
    inline constexpr const char* hostSync  = "hostSync";
    inline constexpr const char* midiOut   = "midiOut";
    inline constexpr const char* tempo     = "tempo";

    // Sound modules
    inline constexpr const char* guiraModel = "guiraModel";
    inline constexpr const char* guiraTune  = "guiraTune";
    inline constexpr const char* guiraDecay = "guiraLength";
    inline constexpr const char* guiraTone  = "guiraTone";
    inline constexpr const char* bongoModel = "bongoModel";
    inline constexpr const char* bongoTune  = "bongoTune";
    inline constexpr const char* bongoDecay = "bongoDecay";
    inline constexpr const char* bongoTone  = "bongoTone";
    inline constexpr const char* bellModel  = "bellModel";
    inline constexpr const char* bellTune   = "bellTune";
    inline constexpr const char* bellDecay  = "bellDecay";
    inline constexpr const char* bellTone   = "bellTone";

    // Master
    inline constexpr const char* room   = "room";
    inline constexpr const char* output = "output";

    // Per lane: "level0", "pan0", "mute0", "solo0", "lock0" ...
    inline juce::String level (int lane) { return "level" + juce::String (lane); }
    inline juce::String pan   (int lane) { return "pan"   + juce::String (lane); }
    inline juce::String mute  (int lane) { return "mute"  + juce::String (lane); }
    inline juce::String solo  (int lane) { return "solo"  + juce::String (lane); }
    inline juce::String lock  (int lane) { return "lock"  + juce::String (lane); }
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    int v = 1;
    auto pid = [&v] (const String& id) { return ParameterID { id, v }; };

    auto pct = [] (float x, int) { return String (roundToInt (x * 100.0f)) + " %"; };
    auto pctFrom = [] (const String& t) { return t.retainCharacters ("-0123456789.").getFloatValue() / 100.0f; };
    auto semis = [] (float x, int) { return (x > 0.05f ? "+" : "") + String (x, 1) + " st"; };
    auto dbText = [] (float x, int) { return x <= -59.9f ? String ("-inf") : String (x, 1) + " dB"; };
    auto panText = [] (float x, int)
    {
        const int p = roundToInt (x * 100.0f);
        return p == 0 ? String ("C") : (p < 0 ? "L" + String (-p) : "R" + String (p));
    };
    auto scaleText = [] (float x, int) { return String (x, 2) + "x"; };
    auto bipolarPct = [] (float x, int) { const int p = roundToInt (x * 100.0f); return (p > 0 ? "+" : "") + String (p) + " %"; };

    using APF = AudioParameterFloat;
    using APC = AudioParameterChoice;
    using APB = AudioParameterBool;
    using Attr = AudioParameterFloatAttributes;

    // Generator
    layout.add (std::make_unique<APC> (pid (ParamIDs::style), "Style", PerX::styleNames(), 0));
    layout.add (std::make_unique<APC> (pid (ParamIDs::bars), "Length (bars)", PerX::barChoices(), 2));
    layout.add (std::make_unique<APC> (pid (ParamIDs::fills), "Fill every (bars)", PerX::fillChoices(), 2));
    layout.add (std::make_unique<APF> (pid (ParamIDs::variation), "Variation", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.35f,
                                       Attr().withStringFromValueFunction (pct).withValueFromStringFunction (pctFrom)));
    layout.add (std::make_unique<APF> (pid (ParamIDs::density), "Density", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f,
                                       Attr().withStringFromValueFunction (pct).withValueFromStringFunction (pctFrom)));
    layout.add (std::make_unique<APF> (pid (ParamIDs::swing), "Swing", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f,
                                       Attr().withStringFromValueFunction (pct).withValueFromStringFunction (pctFrom)));
    layout.add (std::make_unique<APF> (pid (ParamIDs::humanize), "Humanize", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.3f,
                                       Attr().withStringFromValueFunction (pct).withValueFromStringFunction (pctFrom)));

    layout.add (std::make_unique<APB> (pid (ParamIDs::hostSync), "Play with host", true));
    layout.add (std::make_unique<APB> (pid (ParamIDs::midiOut), "MIDI output", true));
    layout.add (std::make_unique<APF> (pid (ParamIDs::tempo), "Tempo (standalone / preview)", NormalisableRange<float> (60.0f, 200.0f, 1.0f), 128.0f,
                                       Attr().withStringFromValueFunction ([] (float x, int) { return String (roundToInt (x)) + " BPM"; })));

    // Sounds
    auto tuneRange = NormalisableRange<float> (-12.0f, 12.0f, 0.1f);
    auto decayRange = NormalisableRange<float> (0.25f, 2.0f, 0.01f);
    decayRange.setSkewForCentre (1.0f);
    auto toneRange = NormalisableRange<float> (-1.0f, 1.0f, 0.01f);

    auto addSound = [&] (const char* model, const char* tune, const char* decay, const char* tone, const String& name,
                         const StringArray& models, const String& decayName)
    {
        layout.add (std::make_unique<APC> (pid (model), name + " Model", models, 0));
        layout.add (std::make_unique<APF> (pid (tune), name + " Tune", tuneRange, 0.0f, Attr().withStringFromValueFunction (semis)));
        layout.add (std::make_unique<APF> (pid (decay), name + " " + decayName, decayRange, 1.0f, Attr().withStringFromValueFunction (scaleText)));
        layout.add (std::make_unique<APF> (pid (tone), name + " Tone", toneRange, 0.0f, Attr().withStringFromValueFunction (bipolarPct)));
    };
    addSound (ParamIDs::guiraModel, ParamIDs::guiraTune, ParamIDs::guiraDecay, ParamIDs::guiraTone, "Guira", PerX::dsp::guiraModels(), "Length");
    addSound (ParamIDs::bongoModel, ParamIDs::bongoTune, ParamIDs::bongoDecay, ParamIDs::bongoTone, "Bongo", PerX::dsp::bongoModels(), "Decay");
    addSound (ParamIDs::bellModel,  ParamIDs::bellTune,  ParamIDs::bellDecay,  ParamIDs::bellTone,  "Campana", PerX::dsp::bellModels(), "Decay");

    // Mixer
    static const float defaultLevels[PerX::numLanes] = { -2.0f, 0.0f, 0.0f, -4.0f };
    static const float defaultPans[PerX::numLanes]   = { 0.25f, -0.18f, 0.12f, -0.3f };
    auto levelRange = NormalisableRange<float> (-60.0f, 6.0f, 0.1f);
    levelRange.setSkewForCentre (-12.0f);
    for (int l = 0; l < PerX::numLanes; ++l)
    {
        const auto n = PerX::laneName (l);
        layout.add (std::make_unique<APF> (pid (ParamIDs::level (l)), n + " Level", levelRange, defaultLevels[l], Attr().withStringFromValueFunction (dbText)));
        layout.add (std::make_unique<APF> (pid (ParamIDs::pan (l)), n + " Pan", NormalisableRange<float> (-1.0f, 1.0f, 0.01f), defaultPans[l], Attr().withStringFromValueFunction (panText)));
        layout.add (std::make_unique<APB> (pid (ParamIDs::mute (l)), n + " Mute", false));
        layout.add (std::make_unique<APB> (pid (ParamIDs::solo (l)), n + " Solo", false));
        layout.add (std::make_unique<APB> (pid (ParamIDs::lock (l)), n + " Lock", false));
    }

    // Master
    layout.add (std::make_unique<APF> (pid (ParamIDs::room), "Room", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.18f,
                                       Attr().withStringFromValueFunction (pct).withValueFromStringFunction (pctFrom)));
    layout.add (std::make_unique<APF> (pid (ParamIDs::output), "Output", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                       Attr().withStringFromValueFunction (dbText)));
    return layout;
}
