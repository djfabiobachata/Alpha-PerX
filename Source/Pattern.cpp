#include "Pattern.h"

namespace PerX
{
namespace
{
    // One beat = 4 sixteenths. Cells are written as 4-character strings.
    //  Guira:   L long scrape (2/16)  K extra-long scrape (3/16)  A accented long
    //           S short   s ghost short   a accented short   . rest
    //  Bongo:   lower case = macho (high drum), upper case = hembra (low drum)
    //           o open   m muted (finger)   s slap   t tip / thumb (soft)   . rest
    //  Campana: B mouth accented   b mouth   n neck   . rest
    using Cells = std::initializer_list<const char*>;

    struct StyleDef
    {
        const char* base[4];          // main groove, one cell per beat
        std::vector<const char*> alt[4]; // alternatives per beat
        std::vector<const char*> fill1;  // fills replacing beat 4
        std::vector<const char*> fill2;  // fills replacing beats 3+4 (8 chars)
        const char* fillLead = nullptr;  // optional beat-2 lead-in played before a two-beat fill
    };

    const StyleDef& guiraDef (int style)
    {
        static const StyleDef defs[numStyles] = {
            // Derecho: straight eighths, all equal ("1 and 2 and 3 and 4 and ...").
            // Fill: 16th pickup on beat 2, two long scrapes on beat 3, then "chiki-cha" into the next bar.
            { { "S.S.", "S.S.", "S.S.", "S.S." },
              { {}, { "S.Ss", "S.ss" }, { "S.Ss" }, { "S.Ss", "S.ss" } },
              { "sSS.", "S.ss", "ssS." }, { "L.L.sSS.", "L.L.s.S.", "L.L.ss.." }, "S.ss" },
            // Majao: short strokes on the downbeats only
            { { "S...", "S...", "S...", "S..." },
              { {}, { "S.s.", "S..s" }, { "S..s" }, { "S.s.", "S..s" } },
              { "L.sS", "L.ss", "sSss" }, { "L.ssL.sS", "sSssL.ss", "L.S.L.ss" }, "S.ss" },
            // Mambo: the strict "1, 2-and, 3, 4-and" figure, played hard
            { { "A...", "A.a.", "A...", "A.a." },
              { { "A..S", "A.S." }, { "A.aS", "AS a" }, { "A..S", "A.S." }, { "A.aS", "ASSa" } },
              { "aSSS", "ASSS", "A.aa" }, { "A.SSaSSS", "ASSSASSS", "A.aaaSSS" } },
        };
        return defs[juce::jlimit (0, numStyles - 1, style)];
    }

    const StyleDef& bongoDef (int style)
    {
        static const StyleDef defs[numStyles] = {
            // Derecho: all eighths, high (macho) on 1 and 3, low (hembra) on 4
            { { "o.t.", "m.t.", "o.t.", "O.m." },
              { { "s.t.", "o.m.", "otm." }, { "m.o.", "mtt.", "t.o." }, { "s.t.", "o.m.", "otm." }, { "O.O.", "OtO.", "O.mt" } },
              { "oOoO", "ooOO", "oooO", "o.OO" }, { "oooOoOOO", "o.o.oOoO", "s.ooOOoO" } },
            // Majao: downbeats only, all four even, low drum still on 4
            { { "o...", "o...", "o...", "O..." },
              { { "o..t", "s..." }, { "o.t.", "o..t", "s..." }, { "o..t", "s..." }, { "O..T", "O.t.", "O..m" } },
              { "O.oO", "oOoO", "O.OO" }, { "o.o.oOoO", "s...oOOO", "o..ooOoO" } },
            // Mambo: driving, slaps on 2 and 4, open tones on the low drum
            { { "o.to", "s.tO", "o.to", "O.O." },
              { { "otmo", "o.mo" }, { "s.so", "s.OO" }, { "otmo", "OOo." }, { "o.OO", "OtOt" } },
              { "oOoO", "OOOO", "sOsO" }, { "oooOoOOO", "sosoOOOO", "oOoOoOOO" } },
        };
        return defs[juce::jlimit (0, numStyles - 1, style)];
    }

    const StyleDef& bellDef()
    {
        // The bongo player switches to the bell in the mambo.
        static const StyleDef def {
            { "B.n.", "b.n.", "B.n.", "b.n." },
            { { "B.nn", "B..n" }, { "b.nb", "bnn." }, { "B.nn", "B..n" }, { "b.nb", "bn.n" } },
            { "BBBB", "b.bb", "BnBn" }, { "B.n.BBBB", "b.bbB.BB", "BnBnBBBB" } };
        return def;
    }

    struct Hit { int lane; uint8_t stroke, vel, len; };

    bool decodeGuira (char c, Hit& h)
    {
        h.lane = Guira;
        switch (c)
        {
            case 'L': h.stroke = GuiraLong;  h.vel = 96;  h.len = 2; return true;
            case 'K': h.stroke = GuiraLong;  h.vel = 98;  h.len = 3; return true;
            case 'A': h.stroke = GuiraLong;  h.vel = 120; h.len = 2; return true;
            case 'S': h.stroke = GuiraShort; h.vel = 78;  h.len = 1; return true;
            case 's': h.stroke = GuiraShort; h.vel = 54;  h.len = 1; return true;
            case 'a': h.stroke = GuiraShort; h.vel = 108; h.len = 1; return true;
            default: return false;
        }
    }

    bool decodeBongo (char c, Hit& h)
    {
        const bool high = juce::CharacterFunctions::isLowerCase ((juce::juce_wchar) c);
        h.lane = high ? Macho : Hembra;
        h.len = 1;
        switch (juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) c))
        {
            case 'o': h.stroke = DrumOpen; h.vel = 100; return true;
            case 'm': h.stroke = DrumMute; h.vel = 80;  return true;
            case 's': h.stroke = DrumSlap; h.vel = 112; return true;
            case 't': h.stroke = DrumTip;  h.vel = 58;  return true;
            default: return false;
        }
    }

    bool decodeBell (char c, Hit& h)
    {
        h.lane = Campana; h.len = 1;
        switch (c)
        {
            case 'B': h.stroke = BellMouth; h.vel = 118; return true;
            case 'b': h.stroke = BellMouth; h.vel = 94;  return true;
            case 'n': h.stroke = BellNeck;  h.vel = 84;  return true;
            default: return false;
        }
    }

    enum class Family { Guira, Bongo, Bell };

    // A bar as 16 characters.
    using BarText = std::array<char, stepsPerBar>;

    BarText makeBar (const StyleDef& d, juce::Random& rng, float altProb)
    {
        BarText bar;
        for (int beat = 0; beat < 4; ++beat)
        {
            const char* cell = d.base[beat];
            // beat 1 is the anchor: vary it less
            const float p = beat == 0 ? altProb * 0.5f : altProb;
            if (! d.alt[beat].empty() && rng.nextFloat() < p)
                cell = d.alt[beat][(size_t) rng.nextInt ((int) d.alt[beat].size())];
            for (int i = 0; i < 4; ++i)
                bar[(size_t) (beat * 4 + i)] = cell[i] == ' ' ? '.' : cell[i];
        }
        return bar;
    }

    void mutateBar (BarText& bar, const StyleDef& d, juce::Random& rng, float prob)
    {
        for (int beat = 1; beat < 4; ++beat)
            if (! d.alt[beat].empty() && rng.nextFloat() < prob)
            {
                const char* cell = d.alt[beat][(size_t) rng.nextInt ((int) d.alt[beat].size())];
                for (int i = 0; i < 4; ++i)
                    bar[(size_t) (beat * 4 + i)] = cell[i] == ' ' ? '.' : cell[i];
            }
    }

    void applyFill (BarText& bar, const StyleDef& d, juce::Random& rng, bool twoBeats)
    {
        if (twoBeats && ! d.fill2.empty())
        {
            if (d.fillLead != nullptr)
                for (int i = 0; i < 4; ++i) bar[(size_t) (4 + i)] = d.fillLead[i];
            const char* f = d.fill2[(size_t) rng.nextInt ((int) d.fill2.size())];
            for (int i = 0; i < 8; ++i) bar[(size_t) (8 + i)] = f[i];
        }
        else if (! d.fill1.empty())
        {
            const char* f = d.fill1[(size_t) rng.nextInt ((int) d.fill1.size())];
            for (int i = 0; i < 4; ++i) bar[(size_t) (12 + i)] = f[i];
        }
    }

    // Density: thin out or add ghost notes on the off-sixteenths.
    void applyDensity (BarText& bar, Family fam, juce::Random& rng, float density, bool fillBar)
    {
        const float add = juce::jmax (0.0f, density - 0.5f) * 0.9f;
        const float remove = juce::jmax (0.0f, 0.5f - density) * 1.6f;
        const int fillStart = fillBar ? 12 : 16;

        for (int i = 0; i < stepsPerBar; ++i)
        {
            if (i >= fillStart) break;
            char& c = bar[(size_t) i];
            const bool offSixteenth = (i % 2) == 1;

            if (fam == Family::Guira)
            {
                if (c == '.' && offSixteenth && rng.nextFloat() < add && (i == 0 || bar[(size_t) i - 1] != 'K'))
                    c = 's';
                else if ((c == 's' || (c == 'S' && offSixteenth)) && rng.nextFloat() < remove)
                    c = '.';
            }
            else if (fam == Family::Bongo)
            {
                if (c == '.' && offSixteenth && rng.nextFloat() < add)
                    c = rng.nextFloat() < 0.75f ? 't' : 'T';
                else if ((c == 't' || c == 'T') && rng.nextFloat() < remove)
                    c = '.';
            }
            else if (fam == Family::Bell)
            {
                if (c == '.' && offSixteenth && rng.nextFloat() < add * 0.4f)
                    c = 'n';
                else if (c == 'n' && rng.nextFloat() < remove * 0.5f)
                    c = '.';
            }
        }
    }

    void writeBar (Pattern& p, uint32_t laneMask, Family fam, const BarText& bar, int barIndex, int style,
                   bool accentDownbeat, juce::Random& rng)
    {
        for (int i = 0; i < stepsPerBar; ++i)
        {
            Hit h {};
            const char c = bar[(size_t) i];
            const bool ok = fam == Family::Guira ? decodeGuira (c, h)
                          : fam == Family::Bongo ? decodeBongo (c, h)
                                                 : decodeBell (c, h);
            if (! ok) continue;
            if ((laneMask & (1u << h.lane)) == 0) continue;

            int vel = h.vel;
            const bool onBeat = (i % 4) == 0;
            if (fam == Family::Bongo && onBeat && (h.stroke == DrumOpen || h.stroke == DrumSlap))
            {
                const int beat = i / 4;
                if (style == Derecho) vel += (beat == 0 || beat == 2) && h.lane == Macho ? 16 : (beat == 3 && h.lane == Hembra ? 14 : 0);
                else if (style == Majao) vel += 10;
                else vel += beat == 1 || beat == 3 ? 12 : 6;
            }
            if (i == 0 && accentDownbeat) vel += 14;
            vel += rng.nextInt ({ -5, 6 });

            auto& s = p.steps[(size_t) h.lane][(size_t) (barIndex * stepsPerBar + i)];
            s.stroke = h.stroke;
            s.vel = (uint8_t) juce::jlimit (1, 127, vel);
            s.len = h.len;
        }

        // Guira: a long scrape never runs into the next stroke
        if (fam == Family::Guira && (laneMask & (1u << Guira)))
        {
            auto& lane = p.steps[(size_t) Guira];
            const int base = barIndex * stepsPerBar;
            for (int i = 0; i < stepsPerBar; ++i)
            {
                auto& s = lane[(size_t) (base + i)];
                if (s.stroke == 0) continue;
                int free = 1;
                while (free < s.len && base + i + free < maxSteps && lane[(size_t) (base + i + free)].stroke == 0) ++free;
                s.len = (uint8_t) free;
            }
        }
    }

    void generateFamily (Pattern& p, const GenSettings& gs, uint32_t laneMask, Family fam, uint32_t seed)
    {
        const StyleDef& d = fam == Family::Guira ? guiraDef (gs.style)
                          : fam == Family::Bongo ? bongoDef (gs.style)
                                                 : bellDef();
        juce::Random rng ((juce::int64) hash32 (seed * 2654435761u ^ gs.hash()));

        const float v = juce::jlimit (0.0f, 1.0f, gs.variation);
        // Motifs: A (main), B and C (variations of A); phrase of 4 bars = A B A C
        BarText a = makeBar (d, rng, v * 0.35f);
        BarText b = a; mutateBar (b, d, rng, v * 0.6f);
        BarText c = a; mutateBar (c, d, rng, v * 0.75f);

        for (int bar = 0; bar < gs.bars; ++bar)
        {
            const int phrasePos = bar % 4;
            BarText t = phrasePos == 1 ? b : phrasePos == 3 ? c : a;
            if (bar >= 4) mutateBar (t, d, rng, v * 0.22f);

            const bool fill = gs.fillEvery > 0 && gs.bars >= gs.fillEvery && ((bar + 1) % gs.fillEvery) == 0;
            if (fill) applyFill (t, d, rng, rng.nextFloat() < (fam == Family::Guira ? 0.55f + v * 0.4f : 0.15f + v * 0.5f));
            applyDensity (t, fam, rng, gs.density, fill);

            const bool afterFill = gs.fillEvery > 0 && bar > 0 && (bar % gs.fillEvery) == 0;
            writeBar (p, laneMask, fam, t, bar, gs.style, afterFill || bar == 0, rng);
        }
    }

    juce::String strokeNames[numLanes][5] = {
        { "", "Short", "Long", "", "" },
        { "", "Open", "Muted", "Slap", "Tip" },
        { "", "Open", "Muted", "Slap", "Tip" },
        { "", "Mouth", "Neck", "", "" },
    };
}

//==============================================================================
uint32_t GenSettings::hash() const noexcept
{
    uint32_t h = 0x9e3779b9u;
    auto mix = [&h] (uint32_t v) { h = hash32 (h ^ (v + 0x7f4a7c15u + (h << 6) + (h >> 2))); };
    mix ((uint32_t) style);
    mix ((uint32_t) bars);
    mix ((uint32_t) fillEvery);
    mix ((uint32_t) juce::roundToInt (variation * 1000.0f));
    mix ((uint32_t) juce::roundToInt (density * 1000.0f));
    return h;
}

void resizePattern (Pattern& p, int newBars)
{
    newBars = juce::jlimit (1, maxBars, newBars);
    const int old = juce::jlimit (1, maxBars, p.bars);
    if (newBars > old)
        for (auto& lane : p.steps)
            for (int i = old * stepsPerBar; i < newBars * stepsPerBar; ++i)
                lane[(size_t) i] = lane[(size_t) (i % (old * stepsPerBar))];
    else
        for (auto& lane : p.steps)
            for (int i = newBars * stepsPerBar; i < maxSteps; ++i)
                lane[(size_t) i] = {};
    p.bars = newBars;
}

void generate (Pattern& p, const GenSettings& gsIn, uint32_t laneMask)
{
    GenSettings gs = gsIn;
    gs.bars = juce::jlimit (1, maxBars, gs.bars);

    resizePattern (p, gs.bars);
    for (int l = 0; l < numLanes; ++l)
        if (laneMask & (1u << l))
            p.clearLane (l);

    if (laneMask & (1u << Guira))
        generateFamily (p, gs, laneMask, Family::Guira, p.laneSeed[Guira]);
    if (laneMask & ((1u << Macho) | (1u << Hembra)))
        generateFamily (p, gs, laneMask, Family::Bongo, p.laneSeed[Macho] ^ (p.laneSeed[Hembra] << 1));
    if ((laneMask & (1u << Campana)) && gs.style == Mambo)
        generateFamily (p, gs, laneMask, Family::Bell, p.laneSeed[Campana]);

    p.settingsHash = gs.hash();
}

//==============================================================================
juce::StringArray styleNames() { return { "Derecho", "Majao", "Mambo" }; }
juce::StringArray barChoices() { return { "1", "2", "4", "8", "16", "32" }; }
int barsForIndex (int i) noexcept { static const int b[] = { 1, 2, 4, 8, 16, 32 }; return b[juce::jlimit (0, 5, i)]; }
juce::StringArray fillChoices() { return { "Off", "2", "4", "8" }; }
int fillForIndex (int i) noexcept { static const int f[] = { 0, 2, 4, 8 }; return f[juce::jlimit (0, 3, i)]; }

juce::String laneName (int lane)
{
    static const char* n[] = { "Guira", "Bongo Macho", "Bongo Hembra", "Campana" };
    return n[juce::jlimit (0, numLanes - 1, lane)];
}

juce::String laneShortName (int lane)
{
    static const char* n[] = { "GUIRA", "MACHO", "HEMBRA", "CAMPANA" };
    return n[juce::jlimit (0, numLanes - 1, lane)];
}

int numStrokes (int lane) noexcept { return lane == Macho || lane == Hembra ? 4 : 2; }

juce::String strokeName (int lane, int stroke)
{
    if (lane < 0 || lane >= numLanes || stroke < 0 || stroke > 4) return {};
    return strokeNames[lane][stroke];
}

uint8_t defaultVelocity (int lane, int stroke) noexcept
{
    if (lane == Guira) return stroke == GuiraLong ? 100 : 80;
    if (lane == Campana) return stroke == BellMouth ? 104 : 84;
    switch (stroke) { case DrumOpen: return 100; case DrumMute: return 80; case DrumSlap: return 112; default: return 60; }
}

// MIDI map. Guira and the open bongo tones and the bell use General MIDI percussion numbers.
int midiNoteFor (int lane, int stroke) noexcept
{
    switch (lane)
    {
        case Guira:   return stroke == GuiraLong ? 74 : 73;               // GM Long / Short Guiro
        case Macho:   switch (stroke) { case DrumOpen: return 60; case DrumMute: return 62; case DrumSlap: return 63; default: return 66; }
        case Hembra:  switch (stroke) { case DrumOpen: return 61; case DrumMute: return 64; case DrumSlap: return 65; default: return 67; }
        case Campana: return stroke == BellMouth ? 56 : 57;               // GM Cowbell / neck
        default: return -1;
    }
}

bool laneStrokeForNote (int note, int& lane, int& stroke) noexcept
{
    for (int l = 0; l < numLanes; ++l)
        for (int s = 1; s <= numStrokes (l); ++s)
            if (midiNoteFor (l, s) == note) { lane = l; stroke = s; return true; }
    return false;
}

double stepTimeOffsetPpq (int stepIndex, int lane, uint32_t loopIndex, float swing, float humanize, double bpm) noexcept
{
    double off = 0.0;
    if ((stepIndex & 1) == 1)
        off += 0.25 * (double) juce::jlimit (0.0f, 1.0f, swing) / 3.0;   // up to 1/3 of a 16th
    if (humanize > 0.0f)
    {
        const uint32_t h = hash32 ((uint32_t) stepIndex * 73856093u ^ (uint32_t) lane * 19349663u ^ loopIndex * 83492791u);
        // Late only (0..12 ms): a hit is never moved before its grid position, so the first
        // downbeat after pressing play is never lost and loop points stay clean.
        const double ms = 12.0 * (double) humanize * (double) (h & 0xffffff) / (double) 0xffffff;
        off += ms * 0.001 * juce::jmax (1.0, bpm) / 60.0;
    }
    return off;
}

int humanizedVelocity (int vel, int stepIndex, int lane, uint32_t loopIndex, float humanize) noexcept
{
    if (humanize <= 0.0f) return vel;
    const uint32_t h = hash32 ((uint32_t) stepIndex * 2246822519u ^ (uint32_t) lane * 3266489917u ^ loopIndex * 668265263u);
    return juce::jlimit (1, 127, vel + juce::roundToInt (14.0f * humanize * hashToBipolar (h)));
}
}
