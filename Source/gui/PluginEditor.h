#pragma once

#include "../PluginProcessor.h"
#include "AlphaLookAndFeel.h"
#include "Widgets.h"
#include "StepGrid.h"

// All controls live in a fixed-size panel that is scaled with an affine transform,
// so the layout is identical at every editor size. Static artwork is cached once.
class MainPanel : public juce::Component
{
public:
    static constexpr int W = 1180, H = 770;
    explicit MainPanel (AlphaPerXProcessor&);
    ~MainPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    void timerTick();
    void setStatus (const juce::String&);
    void setWide (bool wide);              // wide sequencer view (4 or 8 bars, no sound knobs)
    void setWideBars (int barsPerPage);    // 4 or 8

private:
    void renderBackground (juce::Graphics&);
    void exportMenu();
    void exportTo (int what, const juce::File& folder);

    AlphaPerXProcessor& proc;
    juce::AudioProcessorValueTreeState& state;
    ImageCache background;

    // Header
    LedButton playButton { "PLAY" };
    LcdNumber tempo;
    LedToggle hostSync, midiOut;
    InfoScreen patternLcd;
    Knob room, output;
    StereoMeter meter;

    // Generator
    ChoiceSelector style, bars, fills;
    Knob variation, density, swing, humanize;
    LedButton generateButton { "GENERATE" };

    // Sequencer
    LedButton wideButton { "WIDE VIEW" }, view4 { "4 BARS" }, view8 { "8 BARS" };
    BarStrip barStrip;
    StepCells cells;
    juce::OwnedArray<LaneHeader> laneHeaders;

    // Sound modules
    LcdSelector guiraModel, bongoModel;
    Knob guiraTune, guiraDecay, guiraTone, guiraLevel, guiraPan;
    Knob bongoTune, bongoDecay, bongoTone, machoLevel, machoPan, hembraLevel, hembraPan;

    // Footer
    MidiDragButton dragAll { "DRAG MIDI", true }, dragStems { "DRAG STEMS", true };
    LedButton exportButton { "EXPORT" };
    LedButton kitButton { "USER KIT" }, factoryButton { "FACTORY" };
    void chooseKit();
    InfoScreen info;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::String status;
    int statusTicks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainPanel)
};

//==============================================================================
class AlphaPerXEditor : public juce::AudioProcessorEditor,
                        private juce::Timer
{
public:
    explicit AlphaPerXEditor (AlphaPerXProcessor&);
    ~AlphaPerXEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    MainPanel& getPanel() { return panel; }

private:
    void timerCallback() override;

    AlphaPerXProcessor& proc;
    AlphaLookAndFeel lnf;
    MainPanel panel;
    juce::TooltipWindow tooltips { this, 700 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AlphaPerXEditor)
};
