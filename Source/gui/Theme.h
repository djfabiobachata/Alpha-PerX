#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "AlphaAssets.h"

namespace Theme
{
    using juce::Colour;

    // Palette: black chassis, violet panels, orange lights
    inline const Colour bg            { 0xff060408 };
    inline const Colour chassis       { 0xff141019 };
    inline const Colour chassisEdge   { 0xff2e2438 };
    inline const Colour panelTop      { 0xff3b1f60 };
    inline const Colour panelBottom   { 0xff25123f };
    inline const Colour panelEdge     { 0xff0e0619 };
    inline const Colour panelLight    { 0xff7b4fbb };
    inline const Colour headerFill    { 0xff170b29 };
    inline const Colour violet        { 0xffa766ff };
    inline const Colour violetBright  { 0xffc996ff };
    inline const Colour violetDim     { 0xff5b2f99 };
    inline const Colour orange        { 0xffff8a1c };
    inline const Colour orangeHot     { 0xffffb54a };
    inline const Colour orangeMid     { 0xffc9620c };
    inline const Colour orangeDim     { 0xff6e3208 };
    inline const Colour orangeDark    { 0xff2a1204 };
    inline const Colour lcdBg         { 0xff0a0503 };
    inline const Colour lcdGhost      { 0xff2a1307 };
    inline const Colour text          { 0xfff1e9ff };
    inline const Colour textDim       { 0xffa898c2 };
    inline const Colour knobBody      { 0xff1a181f };
    inline const Colour knobEdge      { 0xff45404f };
    inline const Colour buttonFill    { 0xff1d1726 };
    inline const Colour hot           { 0xffff4d6a };

    // Lane colours
    inline Colour laneColour (int lane)
    {
        static const Colour c[] = { Colour (0xffffc247), Colour (0xffff8a1c), Colour (0xffb77bff), Colour (0xffff5c74) };
        return c[juce::jlimit (0, 3, lane)];
    }

    enum class FontKind { Display, Label, Mono };

    struct Fonts
    {
        juce::Typeface::Ptr display, label, mono;
        Fonts()
        {
            display = juce::Typeface::createSystemTypefaceFor (AlphaAssets::AntonRegular_ttf, (size_t) AlphaAssets::AntonRegular_ttfSize);
            label   = juce::Typeface::createSystemTypefaceFor (AlphaAssets::FiraSansSemiBold_ttf, (size_t) AlphaAssets::FiraSansSemiBold_ttfSize);
            mono    = juce::Typeface::createSystemTypefaceFor (AlphaAssets::AnonymousProBold_ttf, (size_t) AlphaAssets::AnonymousProBold_ttfSize);
        }
    };

    inline const Fonts& fonts()
    {
        static Fonts f;
        return f;
    }

    inline juce::Font font (FontKind kind, float height)
    {
        auto& f = fonts();
        auto tf = kind == FontKind::Display ? f.display : kind == FontKind::Mono ? f.mono : f.label;
        return juce::Font (juce::FontOptions (tf).withHeight (height));
    }

    // Physical pixel scale of a graphics context (display scale x component transform).
    inline float physicalScale (juce::Graphics& g)
    {
        return juce::jmax (0.25f, g.getInternalContext().getPhysicalPixelScaleFactor());
    }
}
