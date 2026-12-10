#include "Widgets.h"

using namespace juce;

//==============================================================================
namespace Draw
{
    void lcdFrame (Graphics& g, Rectangle<float> r)
    {
        g.setColour (Colour (0xff050304));
        g.fillRoundedRectangle (r, 4.0f);
        auto in = r.reduced (2.0f);
        g.setColour (Theme::lcdBg);
        g.fillRoundedRectangle (in, 3.0f);
        ColourGradient vignette (Colour (0x00000000), in.getCentreX(), in.getCentreY(),
                                 Colour (0x70000000), in.getX(), in.getY(), true);
        g.setGradientFill (vignette);
        g.fillRoundedRectangle (in, 3.0f);
        g.setColour (Colour (0x18ff8a1c));
        g.drawRoundedRectangle (in, 3.0f, 1.0f);
    }

    void scanlines (Graphics& g, Rectangle<int> r)
    {
        g.setColour (Colour (0x09ffffff));
        for (int y = r.getY(); y < r.getBottom(); y += 3)
            g.fillRect (r.getX(), y, r.getWidth(), 1);
    }

    void screw (Graphics& g, Point<float> c, float rad)
    {
        g.setGradientFill (ColourGradient (Colour (0xffb9b2c2), c.x - rad, c.y - rad, Colour (0xff3a3540), c.x + rad, c.y + rad, false));
        g.fillEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2);
        g.setColour (Colour (0xaa000000));
        g.drawEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2, 0.8f);
        g.setColour (Colour (0xcc1a1720));
        Path slot;
        slot.addRectangle (-rad * 0.75f, -rad * 0.14f, rad * 1.5f, rad * 0.28f);
        g.fillPath (slot, AffineTransform::rotation (0.6f).translated (c));
    }

    void panel (Graphics& g, Rectangle<int> area, const String& title, bool withHeader)
    {
        auto r = area.toFloat();
        // drop shadow
        g.setColour (Colour (0x80000000));
        g.fillRoundedRectangle (r.translated (0, 3), 9.0f);
        // body
        g.setGradientFill (ColourGradient (Theme::panelTop, 0, r.getY(), Theme::panelBottom, 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 9.0f);
        // subtle texture
        Random rng (area.getX() * 31 + area.getY());
        g.setColour (Colour (0x0cffffff));
        for (int i = 0; i < area.getWidth() * area.getHeight() / 220; ++i)
            g.fillRect ((float) area.getX() + rng.nextFloat() * (float) area.getWidth(), (float) area.getY() + rng.nextFloat() * (float) area.getHeight(), 1.0f, 1.0f);
        // bevel
        g.setColour (Theme::panelLight.withAlpha (0.55f));
        g.drawRoundedRectangle (r.reduced (1.0f), 8.0f, 1.2f);
        g.setColour (Theme::panelEdge);
        g.drawRoundedRectangle (r, 9.0f, 1.5f);

        if (withHeader)
        {
            auto h = r.reduced (8.0f, 0).withHeight (24.0f).translated (0, 7.0f);
            g.setColour (Theme::headerFill);
            g.fillRoundedRectangle (h, 4.0f);
            g.setColour (Colour (0x30ffffff));
            g.drawLine (h.getX() + 4, h.getBottom() + 0.5f, h.getRight() - 4, h.getBottom() + 0.5f, 1.0f);
            g.setFont (Theme::font (Theme::FontKind::Display, 17.0f));
            g.setColour (Theme::orange);
            g.drawText (title.toUpperCase(), h.reduced (12.0f, 0), Justification::centredLeft, false);
        }

        // corner screws
        const float sr = 4.0f;
        screw (g, { r.getX() + 9.0f, r.getBottom() - 9.0f }, sr);
        screw (g, { r.getRight() - 9.0f, r.getBottom() - 9.0f }, sr);
    }

    void glowText (Graphics& g, const String& text, Rectangle<float> r, Justification j, Colour c)
    {
        g.setColour (c.withAlpha (0.22f));
        g.drawText (text, r.translated (0.6f, 0.6f), j, false);
        g.drawText (text, r.translated (-0.6f, -0.6f), j, false);
        g.setColour (c);
        g.drawText (text, r, j, false);
    }
}

//==============================================================================
Knob::Knob (AudioProcessorValueTreeState& state, const String& paramID, const String& n, bool bipolar)
    : name (n)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setMouseDragSensitivity (220);
    slider.getProperties().set ("bipolar", bipolar);
    addAndMakeVisible (slider);

    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (state, paramID, slider);

    if (auto* p = state.getParameter (paramID))
    {
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        slider.setTooltip (p->getName (64) + "  (double-click: default)");
    }

    valueText = slider.getTextFromValue (slider.getValue());
    slider.onValueChange = [this]
    {
        auto t = slider.getTextFromValue (slider.getValue());
        if (t != valueText) { valueText = t; repaint (textArea); }
    };
}

void Knob::resized()
{
    auto r = getLocalBounds();
    textArea = r.removeFromBottom (28);
    const int d = jmin (r.getWidth(), r.getHeight());
    slider.setBounds (r.withSizeKeepingCentre (d, d));
}

void Knob::paint (Graphics& g)
{
    auto t = textArea;
    g.setFont (Theme::font (Theme::FontKind::Label, 11.5f));
    g.setColour (Theme::text);
    g.drawText (name, t.removeFromTop (14), Justification::centred, false);
    g.setFont (Theme::font (Theme::FontKind::Mono, 12.0f));
    g.setColour (Theme::orangeHot);
    g.drawText (valueText, t, Justification::centred, false);
}

//==============================================================================
LedButton::LedButton (const String& buttonText) : Button (buttonText) {}

void LedButton::paintButton (Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = getToggleState();

    g.setColour (Colour (0xff050407));
    g.fillRoundedRectangle (r, 4.0f);
    auto inner = r.reduced (1.5f);

    if (! ledStyle && on)
        g.setGradientFill (ColourGradient (ledColour.withMultipliedBrightness (0.95f), 0, inner.getY(),
                                           ledColour.withMultipliedBrightness (0.55f), 0, inner.getBottom(), false));
    else
        g.setGradientFill (ColourGradient (Theme::buttonFill.brighter (highlighted ? 0.3f : 0.12f), 0, inner.getY(),
                                           Theme::buttonFill.darker (down ? 0.6f : 0.3f), 0, inner.getBottom(), false));
    g.fillRoundedRectangle (inner, 3.0f);
    g.setColour (! ledStyle && on ? ledColour.brighter (0.4f).withAlpha (0.9f) : Colour (0x22ffffff));
    g.drawRoundedRectangle (inner, 3.0f, 1.0f);

    auto content = inner.reduced (5.0f, 0.0f);
    if (ledStyle)
    {
        const float d = jmin (8.0f, inner.getHeight() * 0.42f);
        auto led = content.removeFromLeft (d).withSizeKeepingCentre (d, d);
        content.removeFromLeft (4.0f);
        if (on)
        {
            g.setColour (ledColour.withAlpha (0.25f));
            g.fillEllipse (led.expanded (3.0f));
            g.setColour (ledColour);
        }
        else
            g.setColour (ledColour.withMultipliedBrightness (0.25f));
        g.fillEllipse (led);
    }

    g.setFont (Theme::font (Theme::FontKind::Label, fontSize));
    g.setColour (on ? (ledStyle ? Theme::text : Colour (0xff1a0c02)) : Theme::textDim);
    g.drawText (getButtonText(), content, ledStyle ? Justification::centredLeft : Justification::centred, false);
}

LedToggle::LedToggle (AudioProcessorValueTreeState& state, const String& paramID, const String& buttonText)
    : LedButton (buttonText)
{
    setClickingTogglesState (true);
    attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (state, paramID, *this);
    if (auto* p = state.getParameter (paramID)) setTooltip (p->getName (64));
}

//==============================================================================
ChoiceSelector::ChoiceSelector (AudioProcessorValueTreeState& state, const String& paramID, const StringArray& labels)
{
    for (int i = 0; i < labels.size(); ++i)
    {
        auto* b = buttons.add (new LedButton (labels[i].toUpperCase()));
        b->ledStyle = false;
        b->onClick = [this, i] { if (attachment) attachment->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }

    if (auto* p = state.getParameter (paramID))
    {
        attachment = std::make_unique<ParameterAttachment> (*p, [this] (float v) { setSelected (roundToInt (v)); }, nullptr);
        attachment->sendInitialUpdate();
    }
}

void ChoiceSelector::setSelected (int index)
{
    selected = index;
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setToggleState (i == index, dontSendNotification);
}

void ChoiceSelector::resized()
{
    const int n = buttons.size();
    if (n == 0) return;
    const float w = (float) getWidth() / (float) n;
    for (int i = 0; i < n; ++i)
    {
        buttons[i]->fontSize = fontSize;
        buttons[i]->setBounds (roundToInt (w * (float) i), 0, roundToInt (w * (float) (i + 1)) - roundToInt (w * (float) i) - 2, getHeight());
    }
}

//==============================================================================
LcdSelector::LcdSelector (AudioProcessorValueTreeState& state, const String& paramID)
{
    param = state.getParameter (paramID);
    if (auto* c = dynamic_cast<AudioParameterChoice*> (param))
        choices = c->choices;
    if (param != nullptr)
    {
        attachment = std::make_unique<ParameterAttachment> (*param, [this] (float v) { index = roundToInt (v); repaint(); }, nullptr);
        attachment->sendInitialUpdate();
        setTooltip (param->getName (64) + ": click the arrows or the name");
    }
}

void LcdSelector::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    Draw::lcdFrame (g, r);
    auto in = r.reduced (4.0f, 2.0f);
    auto left = in.removeFromLeft (16.0f), right = in.removeFromRight (16.0f);

    auto tri = [&g] (Rectangle<float> a, bool pointLeft)
    {
        Path p;
        const auto c = a.getCentre();
        if (pointLeft) p.addTriangle (c.x + 3.5f, c.y - 5, c.x + 3.5f, c.y + 5, c.x - 3.5f, c.y);
        else           p.addTriangle (c.x - 3.5f, c.y - 5, c.x - 3.5f, c.y + 5, c.x + 3.5f, c.y);
        g.setColour (Theme::orangeMid);
        g.fillPath (p);
    };
    tri (left, true); tri (right, false);

    g.setFont (Theme::font (Theme::FontKind::Mono, jmin (15.0f, r.getHeight() * 0.56f)));
    Draw::glowText (g, choices[index].toUpperCase(), in, Justification::centred, Theme::orange);
}

void LcdSelector::step (int delta)
{
    if (attachment == nullptr || choices.isEmpty()) return;
    const int n = choices.size();
    attachment->setValueAsCompleteGesture ((float) (((index + delta) % n + n) % n));
}

void LcdSelector::mouseDown (const MouseEvent& e)
{
    if (e.x < 22) { step (-1); return; }
    if (e.x > getWidth() - 22) { step (1); return; }

    PopupMenu m;
    for (int i = 0; i < choices.size(); ++i)
        m.addItem (i + 1, choices[i], true, i == index);
    SafePointer<LcdSelector> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this), [safe] (int r)
    {
        if (safe != nullptr && r > 0 && safe->attachment != nullptr)
            safe->attachment->setValueAsCompleteGesture ((float) (r - 1));
    });
}

//==============================================================================
LcdNumber::LcdNumber (AudioProcessorValueTreeState& state, const String& paramID, const String& sfx) : suffix (sfx)
{
    param = state.getParameter (paramID);
    if (param != nullptr)
    {
        attachment = std::make_unique<ParameterAttachment> (*param, [this] (float v) { value = v; repaint(); }, nullptr);
        attachment->sendInitialUpdate();
    }
    setMouseCursor (MouseCursor::UpDownResizeCursor);
}

void LcdNumber::setOverride (bool active, double v)
{
    v = std::round (v * 10.0) / 10.0;
    if (active == overrideActive && (! active || std::abs (v - overrideValue) < 0.01)) return;
    overrideActive = active; overrideValue = v;
    repaint();
}

void LcdNumber::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    Draw::lcdFrame (g, r);
    auto in = r.reduced (6.0f, 2.0f);
    const auto sfxArea = in.removeFromRight (34.0f);

    String num = overrideActive ? (std::abs (overrideValue - std::round (overrideValue)) < 0.05 ? String (roundToInt (overrideValue)) : String (overrideValue, 1))
                                : String (roundToInt (value));
    g.setFont (Theme::font (Theme::FontKind::Mono, r.getHeight() * 0.62f));
    g.setColour (Theme::lcdGhost);
    g.drawText ("888", in, Justification::centredRight, false);
    Draw::glowText (g, num, in, Justification::centredRight, overrideActive ? Theme::violetBright : Theme::orange);
    g.setFont (Theme::font (Theme::FontKind::Label, 10.5f));
    g.setColour (Theme::textDim);
    g.drawText (overrideActive ? "HOST" : suffix, sfxArea, Justification::centred, false);
}

void LcdNumber::mouseDown (const MouseEvent&) { dragStart = value; if (attachment) attachment->beginGesture(); }
void LcdNumber::mouseUp (const MouseEvent&) { if (attachment) attachment->endGesture(); }

void LcdNumber::mouseDrag (const MouseEvent& e)
{
    if (attachment == nullptr || param == nullptr) return;
    const auto range = param->getNormalisableRange();
    const float v = range.snapToLegalValue (dragStart - (float) e.getDistanceFromDragStartY() * 0.35f);
    attachment->setValueAsPartOfGesture (v);
}

void LcdNumber::mouseDoubleClick (const MouseEvent&)
{
    if (attachment && param) attachment->setValueAsCompleteGesture (param->convertFrom0to1 (param->getDefaultValue()));
}

void LcdNumber::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    if (attachment == nullptr || param == nullptr) return;
    const float v = param->getNormalisableRange().snapToLegalValue (value + (w.deltaY > 0 ? 1.0f : -1.0f));
    attachment->setValueAsCompleteGesture (v);
}

//==============================================================================
int StereoMeter::segmentsFor (float db)
{
    // -48 .. +0 dB over the segments
    return jlimit (0, numSegments, (int) std::ceil ((db + 48.0f) / 48.0f * (float) numSegments));
}

void StereoMeter::setLevels (float peakL, float peakR)
{
    auto fall = [] (float& shown, float peak)
    {
        const float db = Decibels::gainToDecibels (peak, -100.0f);
        shown = db > shown ? db : jmax (-100.0f, shown - 2.2f);
    };
    fall (dbL, peakL); fall (dbR, peakR);
    const int l = segmentsFor (dbL), r = segmentsFor (dbR);
    if (l != litL || r != litR) { litL = l; litR = r; repaint(); }
}

void StereoMeter::paint (Graphics& g)
{
    g.fillAll (Colour (0xff050304));
    const auto area = getLocalBounds().toFloat().reduced (2.0f);
    const float colW = (area.getWidth() - 2.0f) * 0.5f;
    const float segH = area.getHeight() / (float) numSegments;
    for (int ch = 0; ch < 2; ++ch)
    {
        const int lit = ch == 0 ? litL : litR;
        const float x = area.getX() + (float) ch * (colW + 2.0f);
        for (int s = 0; s < numSegments; ++s)
        {
            const float y = area.getBottom() - (float) (s + 1) * segH;
            const Colour on = s >= numSegments - 2 ? Theme::hot : s >= numSegments - 6 ? Theme::orangeHot : Theme::orange;
            g.setColour (s < lit ? on : on.withMultipliedBrightness (0.18f));
            g.fillRect (x, y + 1.0f, colW, segH - 1.5f);
        }
    }
}

//==============================================================================
void HitLed::setLevel (float v)
{
    level = jmax (v, level * 0.78f);
    const int q = roundToInt (level * 8.0f);
    if (q != shown) { shown = q; repaint(); }
}

void HitLed::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (9.0f, 9.0f);
    const float a = (float) shown / 8.0f;
    if (a > 0.05f)
    {
        g.setColour (colour.withAlpha (0.3f * a));
        g.fillEllipse (r.expanded (3.0f));
    }
    g.setColour (colour.withMultipliedBrightness (0.22f + 0.78f * a));
    g.fillEllipse (r);
    g.setColour (Colour (0x66000000));
    g.drawEllipse (r, 1.0f);
}

//==============================================================================
MidiDragButton::MidiDragButton (const String& l, bool b) : label (l), big (b)
{
    setMouseCursor (MouseCursor::DraggingHandCursor);
    setTooltip ("Drag into your DAW (playlist, piano roll or a track) to drop the pattern as a MIDI clip");
}

void MidiDragButton::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool over = isMouseOver() || dragging;
    g.setColour (Colour (0xff050407));
    g.fillRoundedRectangle (r, 5.0f);
    auto in = r.reduced (1.5f);
    g.setGradientFill (ColourGradient ((over ? Theme::orangeHot : Theme::orange), 0, in.getY(),
                                       Theme::orangeMid.darker (pressed ? 0.4f : 0.1f), 0, in.getBottom(), false));
    g.fillRoundedRectangle (in, 4.0f);
    g.setColour (Colour (0x55ffffff));
    g.drawRoundedRectangle (in, 4.0f, 1.0f);

    // grip dots
    auto grip = in.removeFromLeft (big ? 22.0f : 14.0f).reduced (big ? 7.0f : 4.0f, in.getHeight() * 0.25f);
    g.setColour (Colour (0x90200c00));
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 2; ++col)
            g.fillEllipse (grip.getX() + (float) col * 4.0f, grip.getY() + (float) row * (grip.getHeight() / 2.5f), 2.2f, 2.2f);

    g.setColour (Colour (0xff1a0b02));
    g.setFont (Theme::font (big ? Theme::FontKind::Display : Theme::FontKind::Label, big ? 19.0f : 11.0f));
    g.drawText (label, in, Justification::centred, false);
}

void MidiDragButton::mouseDown (const MouseEvent&) { pressed = true; dragging = false; repaint(); }

void MidiDragButton::mouseDrag (const MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6 || ! (createFile || createFiles)) return;
    dragging = true;
    StringArray paths;
    if (createFiles) { for (auto& f : createFiles()) if (f.existsAsFile()) paths.add (f.getFullPathName()); }
    else if (auto f = createFile(); f.existsAsFile()) paths.add (f.getFullPathName());
    if (paths.isEmpty()) { dragging = false; pressed = false; repaint(); return; }
    if (onStatus) onStatus (paths.size() == 1 ? "Dropping " + File (paths[0]).getFileName() : "Dropping " + String (paths.size()) + " files");
    SafePointer<MidiDragButton> safe (this);
    DragAndDropContainer::performExternalDragDropOfFiles (paths, false, this,
        [safe] { if (safe != nullptr) { safe->dragging = false; safe->pressed = false; safe->repaint(); } });
}

void MidiDragButton::mouseUp (const MouseEvent&)
{
    if (! dragging && onStatus)
        onStatus (hint);
    pressed = false;
    if (! dragging) repaint();
}

//==============================================================================
void InfoScreen::setLines (const StringArray& l)
{
    if (l == lines) return;
    lines = l;
    cache.invalidate();
    repaint();
}

void InfoScreen::paint (Graphics& g)
{
    if (cache.needsRender (g, getLocalBounds()))
    {
        auto cg = cache.beginRender();
        auto r = getLocalBounds().toFloat();
        Draw::lcdFrame (*cg, r);
        Draw::scanlines (*cg, getLocalBounds().reduced (3));
        cg->setFont (Theme::font (Theme::FontKind::Mono, 13.0f));
        auto t = r.reduced (10.0f, 7.0f);
        for (int i = 0; i < lines.size(); ++i)
        {
            const auto row = t.removeFromTop (16.0f);
            Draw::glowText (*cg, lines[i], row, Justification::centredLeft, i == 0 ? Theme::orangeHot : Theme::orange.withAlpha (0.85f));
        }
    }
    cache.draw (g, getLocalBounds());
}
