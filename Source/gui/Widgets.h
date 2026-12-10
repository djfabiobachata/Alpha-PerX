#pragma once

#include "Theme.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>

// Renders a static layer once (at the real pixel density) and blits it afterwards.
struct ImageCache
{
    juce::Image image;
    float scale = 0.0f;

    bool needsRender (juce::Graphics& g, juce::Rectangle<int> bounds)
    {
        const float s = Theme::physicalScale (g);
        const int w = juce::roundToInt ((float) bounds.getWidth() * s), h = juce::roundToInt ((float) bounds.getHeight() * s);
        if (image.isValid() && std::abs (s - scale) < 0.001f && image.getWidth() == w && image.getHeight() == h)
            return false;
        scale = s;
        image = juce::Image (juce::Image::ARGB, juce::jmax (1, w), juce::jmax (1, h), true);
        return true;
    }

    std::unique_ptr<juce::Graphics> beginRender()
    {
        auto g = std::make_unique<juce::Graphics> (image);
        g->addTransform (juce::AffineTransform::scale (scale));
        return g;
    }

    void draw (juce::Graphics& g, juce::Rectangle<int> bounds) const
    {
        g.drawImage (image, bounds.toFloat(), juce::RectanglePlacement::stretchToFit);
    }

    void invalidate() { image = {}; }
};

namespace Draw
{
    void lcdFrame (juce::Graphics&, juce::Rectangle<float>);
    void scanlines (juce::Graphics&, juce::Rectangle<int>);
    void screw (juce::Graphics&, juce::Point<float> centre, float radius);
    void panel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title, bool withHeader = true);
    void glowText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Justification, juce::Colour);
}

//==============================================================================
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramID, const juce::String& name, bool bipolar = false);
    void resized() override;
    void paint (juce::Graphics&) override;

    juce::Slider slider;

private:
    juce::String name, valueText;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::Rectangle<int> textArea;
};

//==============================================================================
class LedButton : public juce::Button
{
public:
    explicit LedButton (const juce::String& text);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    bool ledStyle = true;     // LED dot + text, or lit button
    juce::Colour ledColour = Theme::orange;
    float fontSize = 13.0f;
};

class LedToggle : public LedButton
{
public:
    LedToggle (juce::AudioProcessorValueTreeState&, const juce::String& paramID, const juce::String& text);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

//==============================================================================
// Row of buttons bound to a choice parameter.
class ChoiceSelector : public juce::Component, public juce::SettableTooltipClient
{
public:
    ChoiceSelector (juce::AudioProcessorValueTreeState&, const juce::String& paramID, const juce::StringArray& labels);
    void resized() override;
    int getSelected() const { return selected; }
    float fontSize = 13.0f;

private:
    void setSelected (int index);
    juce::OwnedArray<LedButton> buttons;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    int selected = -1;
};

//==============================================================================
// LCD showing a choice parameter, with < > arrows (click the text for a menu).
class LcdSelector : public juce::Component, public juce::SettableTooltipClient
{
public:
    LcdSelector (juce::AudioProcessorValueTreeState&, const juce::String& paramID);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void step (int delta);
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    juce::StringArray choices;
    int index = 0;
};

//==============================================================================
// Number on an LCD, changed by vertical drag / wheel / double-click reset (BPM).
class LcdNumber : public juce::Component, public juce::SettableTooltipClient
{
public:
    LcdNumber (juce::AudioProcessorValueTreeState&, const juce::String& paramID, const juce::String& suffix);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void setOverride (bool active, double value);   // shows the host tempo when the host drives it

private:
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    juce::String suffix;
    float value = 0, dragStart = 0;
    bool overrideActive = false; double overrideValue = 0;
};

//==============================================================================
class StereoMeter : public juce::Component
{
public:
    StereoMeter() { setOpaque (true); }
    void setLevels (float peakL, float peakR);   // linear peaks since the last call
    void paint (juce::Graphics&) override;

private:
    static constexpr int numSegments = 18;
    float dbL = -100, dbR = -100;
    int litL = -1, litR = -1;
    static int segmentsFor (float db);
};

//==============================================================================
// Small activity LED (lights on every hit of a lane)
class HitLed : public juce::Component
{
public:
    explicit HitLed (juce::Colour c) : colour (c) { setInterceptsMouseClicks (false, false); }
    void setLevel (float v);
    void paint (juce::Graphics&) override;

private:
    juce::Colour colour;
    float level = 0.0f;
    int shown = -1;
};

//==============================================================================
// Drag this into the DAW to drop a MIDI file. Click = callback (e.g. export).
class MidiDragButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit MidiDragButton (const juce::String& label, bool big = false);
    std::function<juce::File()> createFile;
    std::function<juce::Array<juce::File>()> createFiles;   // several files in one drag (stems)
    juce::String hint = "Hold the button and drag it into your DAW to drop the MIDI clip.";
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<void (const juce::String&)> onStatus;

private:
    juce::String label;
    bool big = false, dragging = false, pressed = false;
};

//==============================================================================
// Terminal-style help / status screen.
class InfoScreen : public juce::Component
{
public:
    InfoScreen() { setOpaque (true); }
    void setLines (const juce::StringArray& lines);
    void paint (juce::Graphics&) override;
    void resized() override { cache.invalidate(); }

private:
    juce::StringArray lines;
    ImageCache cache;
};
