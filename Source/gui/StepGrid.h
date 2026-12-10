#pragma once

#include "Widgets.h"
#include "../PluginProcessor.h"

// The step sequencer view: 4 lanes x 32 steps (two bars per page).
// The cell layer is cached in an image and re-rendered only when the pattern or the page
// changes; while playing only the playhead columns are repainted.
class StepCells : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr int rulerH = 16, rowGap = 6;
    int cols = 32;   // 16 steps per visible bar
    explicit StepCells (AlphaPerXProcessor&);

    void update();      // UI timer
    void paint (juce::Graphics&) override;
    void resized() override { cache.invalidate(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

    juce::Rectangle<int> rowBounds (int lane) const;

private:
    void render (juce::Graphics&);
    juce::Rectangle<float> cellRect (int lane, int col) const;
    juce::Rectangle<int> columnArea (int col) const;
    bool hitTestCell (juce::Point<int>, int& lane, int& col) const;
    void applyPaint (int lane, int col);

    AlphaPerXProcessor& proc;
    ImageCache cache;
    int shownVersion = -1, shownPage = -1, shownBars = -1, shownBpp = -1, playCol = -1;
    int paintLane = -1; PerX::Step paintValue; int lastPaintCol = -1;
};

//==============================================================================
// Overview of all bars (up to 32): click to choose the page shown in the grid.
class BarStrip : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit BarStrip (AlphaPerXProcessor&);
    void update();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> barRect (int bar) const;
    AlphaPerXProcessor& proc;
    int shownBars = -1, shownPage = -1, shownBpp = -1, playBar = -1, shownVersion = -1;
};

//==============================================================================
class LaneHeader : public juce::Component
{
public:
    LaneHeader (AlphaPerXProcessor&, int lane);
    void paint (juce::Graphics&) override;
    void resized() override;
    void update();
    std::function<void (const juce::String&)> onStatus;

private:
    AlphaPerXProcessor& proc;
    int lane;
    HitLed led;
    LedToggle mute, solo, lock;
    LedButton dice { "NEW" };
    MidiDragButton drag { "MIDI" }, wav { "WAV" };
};
