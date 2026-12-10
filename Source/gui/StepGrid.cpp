#include "StepGrid.h"
#include "../MidiExport.h"

using namespace juce;
using namespace PerX;

namespace
{
    void drawStroke (Graphics& g, int lane, const Step& s, Rectangle<float> cell, float cellW)
    {
        const Colour c = Theme::laneColour (lane);
        const float a = 0.45f + 0.55f * (float) s.vel / 127.0f;
        const auto ctr = cell.getCentre();
        const float d = jmin (cell.getWidth(), cell.getHeight());

        // Narrow cells (wide view, 8 bars): tall glyphs that use the row height
        if (cell.getWidth() < 14.0f)
        {
            const float w = cell.getWidth(), h = cell.getHeight();
            g.setColour (c.withAlpha (a));
            if (lane == Guira)
            {
                if (s.stroke == GuiraLong)
                    g.fillRoundedRectangle ({ cell.getX() + 0.5f, ctr.y - h * 0.11f, cellW * (float) jmax (1, (int) s.len) - 2.0f, h * 0.22f }, 2.0f);
                else
                    g.fillRoundedRectangle (Rectangle<float> (w * 0.7f, h * 0.42f).withCentre (ctr), 1.5f);
            }
            else
            {
                const float barH = s.stroke == DrumOpen ? 0.5f : s.stroke == DrumSlap ? 0.62f : s.stroke == DrumMute ? 0.36f : 0.16f;
                auto r = Rectangle<float> (w * 0.75f, h * barH).withCentre (ctr);
                if (s.stroke == DrumMute) g.drawRoundedRectangle (r, 1.5f, 1.4f);
                else g.fillRoundedRectangle (r, 1.5f);
                if (s.stroke == DrumSlap)
                {
                    g.setColour (Colours::white.withAlpha (0.8f * a));
                    g.fillRect (r.withHeight (3.0f));
                }
            }
            if (s.vel >= 112)
            {
                g.setColour (Colours::white.withAlpha (0.85f));
                g.fillEllipse (ctr.x - 1.5f, cell.getY() + 3.0f, 3.0f, 3.0f);
            }
            return;
        }

        if (lane == Guira)
        {
            if (s.stroke == GuiraLong)
            {
                const float w = cellW * (float) jmax (1, (int) s.len) - 4.0f;
                auto bar = Rectangle<float> (cell.getX() + 1.0f, ctr.y - d * 0.17f, w, d * 0.34f);
                g.setColour (c.withAlpha (a * 0.3f));
                g.fillRoundedRectangle (bar.expanded (1.5f), 4.0f);
                g.setColour (c.withAlpha (a));
                g.fillRoundedRectangle (bar, 3.0f);
            }
            else
            {
                auto tick = Rectangle<float> (d * 0.32f, d * 0.62f).withCentre (ctr);
                g.setColour (c.withAlpha (a));
                g.fillRoundedRectangle (tick, 2.0f);
            }
        }
        else
        {
            g.setColour (c.withAlpha (a));
            switch (s.stroke)
            {
                case DrumOpen: { auto e = Rectangle<float> (d * 0.64f, d * 0.64f).withCentre (ctr); g.fillEllipse (e); break; }
                case DrumMute:
                {
                    auto e = Rectangle<float> (d * 0.58f, d * 0.58f).withCentre (ctr);
                    g.drawEllipse (e, 2.0f);
                    g.fillEllipse (Rectangle<float> (d * 0.2f, d * 0.2f).withCentre (ctr));
                    break;
                }
                case DrumSlap:
                {
                    Path p;
                    const float r = d * 0.38f;
                    p.addStar (ctr, 4, r * 0.42f, r, MathConstants<float>::pi * 0.25f);
                    g.fillPath (p);
                    break;
                }
                default: g.fillEllipse (Rectangle<float> (d * 0.26f, d * 0.26f).withCentre (ctr)); break; // tip
            }
        }

        if (s.vel >= 112)
        {
            g.setColour (Colours::white.withAlpha (0.85f));
            g.fillEllipse (cell.getX() + 3.0f, cell.getY() + 3.0f, 3.0f, 3.0f);
        }
    }
}

//==============================================================================
StepCells::StepCells (AlphaPerXProcessor& p) : proc (p)
{
    setOpaque (true);
    setTooltip ("Click: next stroke  |  Right-click: clear  |  Shift+click: accent  |  Drag: paint");
}

Rectangle<int> StepCells::rowBounds (int lane) const
{
    const float rowH = ((float) getHeight() - rulerH - rowGap * (numLanes - 1)) / (float) numLanes;
    const int y = roundToInt (rulerH + (float) lane * (rowH + rowGap));
    return { 0, y, getWidth(), roundToInt (rowH) };
}

Rectangle<float> StepCells::cellRect (int lane, int col) const
{
    const auto row = rowBounds (lane).toFloat();
    const float cw = (float) getWidth() / (float) cols;
    const float inset = cw < 10.0f ? 0.5f : 1.0f;
    return Rectangle<float> (row.getX() + cw * (float) col + inset, row.getY(), cw - 2.0f * inset, row.getHeight()).reduced (0.0f, 1.0f);
}

Rectangle<int> StepCells::columnArea (int col) const
{
    const float cw = (float) getWidth() / (float) cols;
    return Rectangle<float> (cw * (float) col - 1.0f, 0.0f, cw + 4.0f, (float) getHeight()).getSmallestIntegerContainer();
}

bool StepCells::hitTestCell (Point<int> pt, int& lane, int& col) const
{
    col = jlimit (0, cols - 1, (int) ((float) pt.x / ((float) getWidth() / (float) cols)));
    for (int l = 0; l < numLanes; ++l)
        if (rowBounds (l).expanded (0, rowGap / 2).contains (pt)) { lane = l; return true; }
    return false;
}

void StepCells::update()
{
    const int v = proc.patternVersion.load();
    const int bars = proc.getPattern().bars;
    const int bpp = jlimit (1, 8, proc.uiBarsPerPage);
    const int pages = (bars + bpp - 1) / bpp;
    proc.uiPage = jlimit (0, jmax (0, pages - 1), proc.uiPage);
    if (v != shownVersion || proc.uiPage != shownPage || bars != shownBars || bpp != shownBpp)
    {
        if (bpp != shownBpp && playCol >= 0) { repaint(); playCol = -1; }
        shownVersion = v; shownPage = proc.uiPage; shownBars = bars; shownBpp = bpp;
        cols = 16 * bpp;
        cache.invalidate();
        repaint();
    }

    int col = -1;
    const int ps = proc.playStep.load();
    if (ps >= 0)
    {
        const int pageStart = shownPage * cols;
        if (ps >= pageStart && ps < pageStart + cols) col = ps - pageStart;
    }
    if (col != playCol)
    {
        if (playCol >= 0) repaint (columnArea (playCol));
        playCol = col;
        if (playCol >= 0) repaint (columnArea (playCol));
    }
}

void StepCells::render (Graphics& g)
{
    g.fillAll (Colour (0xff0d0812));
    const auto& pat = proc.getPattern();
    const int numSteps = pat.numSteps();
    const float cw = (float) getWidth() / (float) cols;

    // Ruler: bar numbers, and beat numbers when there is room for them
    g.setFont (Theme::font (Theme::FontKind::Mono, 11.0f));
    const bool beatNumbers = cw * 4.0f >= 36.0f;
    for (int c = 0; c < cols; c += 4)
    {
        const int beat = (c % 16) / 4 + 1;
        if (beat != 1 && ! beatNumbers) continue;
        const int barNo = shownPage * shownBpp + c / 16 + 1;
        const bool inPattern = shownPage * cols + c < numSteps;
        g.setColour (beat == 1 ? Theme::orange.withAlpha (inPattern ? 1.0f : 0.35f) : Theme::textDim.withAlpha (inPattern ? 0.9f : 0.3f));
        const String label = beat == 1 ? "BAR " + String (barNo) : String (beat);
        g.drawText (label, Rectangle<float> (cw * (float) c + 2.0f, 0.0f, cw * (beat == 1 ? 16.0f : 4.0f), (float) rulerH - 2.0f), Justification::centredLeft, false);
    }
    const float corner = jmin (3.0f, cw * 0.3f);

    for (int l = 0; l < numLanes; ++l)
    {
        const auto row = rowBounds (l).toFloat();
        g.setColour (Colour (0xff07040a));
        g.fillRoundedRectangle (row.expanded (1.0f, 2.0f), 4.0f);

        for (int c = 0; c < cols; ++c)
        {
            const int stepIndex = shownPage * cols + c;
            const bool inPattern = stepIndex < numSteps;
            auto cell = cellRect (l, c);
            const int beat = (c % 16) / 4;
            Colour bgc = beat % 2 == 0 ? Colour (0xff22153a) : Colour (0xff1a102c);
            if (c % 4 == 0) bgc = bgc.brighter (0.12f);
            if (! inPattern) bgc = Colour (0xff100b16);
            g.setColour (bgc);
            g.fillRoundedRectangle (cell, corner);
        }
    }

    // Bar separators
    g.setColour (Theme::orange.withAlpha (0.35f));
    for (int c = 16; c < cols; c += 16)
        g.fillRect (cw * (float) c - 1.0f, (float) rulerH, 2.0f, (float) getHeight() - rulerH);

    // Strokes (drawn after the cells so long guira scrapes can overlap the next cell)
    for (int l = 0; l < numLanes; ++l)
        for (int c = 0; c < cols; ++c)
        {
            const int stepIndex = shownPage * cols + c;
            if (stepIndex >= numSteps) break;
            const auto& s = pat.steps[(size_t) l][(size_t) stepIndex];
            if (s.stroke != 0)
                drawStroke (g, l, s, cellRect (l, c), cw);
        }

    // Past the end of the pattern: it loops
    const int visibleEnd = numSteps - shownPage * cols;
    if (visibleEnd < cols)
    {
        g.setColour (Theme::textDim.withAlpha (0.6f));
        g.setFont (Theme::font (Theme::FontKind::Label, 12.0f));
        g.drawText ("LOOPS TO BAR 1", Rectangle<float> (cw * (float) visibleEnd, (float) rulerH, cw * (float) (cols - visibleEnd), (float) getHeight() - rulerH),
                    Justification::centred, false);
    }
}

void StepCells::paint (Graphics& g)
{
    if (cache.needsRender (g, getLocalBounds()))
    {
        auto cg = cache.beginRender();
        render (*cg);
    }
    cache.draw (g, getLocalBounds());

    if (playCol >= 0)
    {
        const float cw = (float) getWidth() / (float) cols;
        auto r = Rectangle<float> (cw * (float) playCol, (float) rulerH, cw, (float) getHeight() - rulerH);
        g.setColour (Theme::orange.withAlpha (0.16f));
        g.fillRect (r);
        g.setColour (Theme::orangeHot);
        g.fillRect (r.withHeight (3.0f).translated (0, -3.0f));
    }
}

void StepCells::applyPaint (int lane, int col)
{
    const int stepIndex = shownPage * cols + col;
    if (stepIndex >= proc.getPattern().numSteps()) return;
    proc.setStep (lane, stepIndex, paintValue);
}

void StepCells::mouseDown (const MouseEvent& e)
{
    int lane, col;
    paintLane = -1;
    if (! hitTestCell (e.getPosition(), lane, col)) return;
    const int stepIndex = shownPage * cols + col;
    if (stepIndex >= proc.getPattern().numSteps()) return;

    Step s = proc.getPattern().steps[(size_t) lane][(size_t) stepIndex];
    if (e.mods.isPopupMenu())
        s = {};
    else if (e.mods.isShiftDown() && s.stroke != 0)
        s.vel = (uint8_t) (s.vel >= 112 ? defaultVelocity (lane, s.stroke) : 122);
    else
    {
        const int next = (s.stroke + 1) % (numStrokes (lane) + 1);
        s.stroke = (uint8_t) next;
        s.vel = next == 0 ? 0 : defaultVelocity (lane, next);
        s.len = (uint8_t) (lane == Guira && next == GuiraLong ? 2 : 1);
    }
    paintLane = lane; paintValue = s; lastPaintCol = col;
    proc.setStep (lane, stepIndex, s);
}

void StepCells::mouseDrag (const MouseEvent& e)
{
    if (paintLane < 0) return;
    const int col = jlimit (0, cols - 1, (int) ((float) e.x / ((float) getWidth() / (float) cols)));
    if (col == lastPaintCol) return;
    const int step = col > lastPaintCol ? 1 : -1;
    for (int c = lastPaintCol + step; c != col + step; c += step)
        applyPaint (paintLane, c);
    lastPaintCol = col;
}

//==============================================================================
BarStrip::BarStrip (AlphaPerXProcessor& p) : proc (p)
{
    setOpaque (false);
    setTooltip ("Pattern overview: click a bar to show its page in the grid");
}

Rectangle<float> BarStrip::barRect (int bar) const
{
    const float w = (float) getWidth() / (float) maxBars;
    return { w * (float) bar + 1.0f, 2.0f, w - 2.0f, (float) getHeight() - 4.0f };
}

void BarStrip::update()
{
    const int bars = proc.getPattern().bars;
    const int ps = proc.playStep.load();
    const int pb = ps >= 0 ? ps / stepsPerBar : -1;
    const int v = proc.patternVersion.load();
    const int bpp = jlimit (1, 8, proc.uiBarsPerPage);
    if (bars != shownBars || proc.uiPage != shownPage || v != shownVersion || bpp != shownBpp)
    {
        shownBars = bars; shownPage = proc.uiPage; shownVersion = v; shownBpp = bpp;
        repaint();
    }
    if (pb != playBar)
    {
        if (playBar >= 0) repaint (barRect (playBar).expanded (2.0f).getSmallestIntegerContainer());
        playBar = pb;
        if (playBar >= 0) repaint (barRect (playBar).expanded (2.0f).getSmallestIntegerContainer());
    }
}

void BarStrip::paint (Graphics& g)
{
    const auto& pat = proc.getPattern();
    for (int b = 0; b < maxBars; ++b)
    {
        auto r = barRect (b);
        const bool used = b < shownBars;
        const bool onPage = b / jmax (1, shownBpp) == shownPage;
        Colour c = ! used ? Colour (0xff120b1a) : onPage ? Theme::orange : Colour (0xff3b2660);
        if (b == playBar && used) c = onPage ? Theme::orangeHot : Theme::violetBright;
        g.setColour (c);
        g.fillRoundedRectangle (r, 2.0f);

        if (used)
        {
            // tiny density hint: does this bar contain a fill (notes in the last beat of bongo)?
            int hits = 0;
            for (int i = 12; i < 16; ++i)
                hits += (pat.steps[Macho][(size_t) (b * 16 + i)].stroke != 0) + (pat.steps[Hembra][(size_t) (b * 16 + i)].stroke != 0);
            if (hits >= 4)
            {
                g.setColour (onPage ? Colour (0xff2a1204) : Theme::orange);
                g.fillRect (r.getX() + 2.0f, r.getBottom() - 4.0f, r.getWidth() - 4.0f, 2.0f);
            }
        }
    }
}

void BarStrip::mouseDown (const MouseEvent& e)
{
    const int bar = jlimit (0, maxBars - 1, (int) ((float) e.x / ((float) getWidth() / (float) maxBars)));
    if (bar < shownBars) proc.uiPage = bar / jmax (1, proc.uiBarsPerPage);
}

//==============================================================================
LaneHeader::LaneHeader (AlphaPerXProcessor& p, int l)
    : proc (p), lane (l), led (Theme::laneColour (l)),
      mute (p.apvts, ParamIDs::mute (l), "M"), solo (p.apvts, ParamIDs::solo (l), "S"), lock (p.apvts, ParamIDs::lock (l), "LOCK")
{
    for (auto* b : { (LedButton*) &mute, (LedButton*) &solo, (LedButton*) &lock, &dice })
    {
        b->ledStyle = false;
        b->fontSize = 11.5f;
        addAndMakeVisible (b);
    }
    mute.ledColour = Theme::hot;
    solo.ledColour = Theme::orangeHot;
    lock.ledColour = Theme::violetBright;
    mute.setTooltip ("Mute " + laneName (l));
    solo.setTooltip ("Solo " + laneName (l));
    lock.setTooltip ("Lock: keep this lane when you generate or change the style");
    dice.setTooltip ("Generate a new variation for this lane only");
    dice.onClick = [this]
    {
        proc.regenerateLane (lane);
        if (onStatus) onStatus ("New " + laneName (lane) + " variation.");
    };

    drag.createFile = [this] { return proc.writeMidi (1u << lane, PerX::dragFolder()); };
    drag.setTooltip ("Drag the " + laneName (l) + " part into your DAW as a MIDI clip");
    drag.onStatus = [this] (const String& s) { if (onStatus) onStatus (s); };
    wav.createFile = [this] { return proc.writeStem (1u << lane, PerX::dragFolder()); };
    wav.setTooltip ("Drag the " + laneName (l) + " part into your DAW as audio (WAV stem that loops seamlessly)");
    wav.hint = "Hold WAV and drag it into your DAW to drop the audio stem.";
    wav.onStatus = drag.onStatus;
    addAndMakeVisible (led);
    addAndMakeVisible (drag);
    addAndMakeVisible (wav);
}

void LaneHeader::resized()
{
    auto r = getLocalBounds().reduced (4, 4);
    r = r.withSizeKeepingCentre (r.getWidth(), jmin (r.getHeight(), 58));
    auto top = r.removeFromTop (jmin (26, r.getHeight() / 2));
    wav.setBounds (top.removeFromRight (40).reduced (0, 1));
    top.removeFromRight (3);
    drag.setBounds (top.removeFromRight (44).reduced (0, 1));
    led.setBounds (top.removeFromRight (16));
    r.removeFromTop (4);
    auto row = r.removeFromTop (jmin (24, r.getHeight()));
    mute.setBounds (row.removeFromLeft (26)); row.removeFromLeft (3);
    solo.setBounds (row.removeFromLeft (26)); row.removeFromLeft (3);
    lock.setBounds (row.removeFromLeft (48)); row.removeFromLeft (3);
    dice.setBounds (row.removeFromLeft (44));
}

void LaneHeader::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0d0812));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (Theme::laneColour (lane).withAlpha (0.9f));
    g.fillRoundedRectangle (r.withWidth (4.0f).reduced (0, 6.0f), 2.0f);
    g.setFont (Theme::font (Theme::FontKind::Display, 17.0f));
    g.setColour (Theme::laneColour (lane));
    const float top = 4.0f + jmax (0.0f, (r.getHeight() - 8.0f - 58.0f) * 0.5f);
    g.setFont (Theme::font (Theme::FontKind::Display, 15.0f));
    g.drawText (laneShortName (lane), Rectangle<float> (12.0f, top, r.getWidth() - 120.0f, 24.0f), Justification::centredLeft, false);
}

void LaneHeader::update()
{
    led.setLevel (proc.laneHit[(size_t) lane].exchange (0.0f));
}
