// Offline test harness: generator, DSP sanity and CPU cost, MIDI, state handling and GUI paint timing.
#include "PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include "MidiExport.h"
#include "gui/PluginEditor.h"
#include <chrono>
#include <iostream>
#include <limits>

using namespace juce;
using namespace PerX;
using Clock = std::chrono::high_resolution_clock;

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::cout << "  FAIL: " << msg << "\n"; } else std::cout << "  ok: " << msg << "\n"; } while (0)

static void setParam (AlphaPerXProcessor& p, const String& id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

static int countHits (const Pattern& p, int lane)
{
    int n = 0;
    for (int i = 0; i < p.numSteps(); ++i) n += p.steps[(size_t) lane][(size_t) i].stroke != 0;
    return n;
}

struct RenderResult { double load = 0; bool finite = true; float peak = 0; int midiNotes = 0; double rms = 0; };

static RenderResult render (AlphaPerXProcessor& p, double fs, int block, double seconds, AudioBuffer<float>* capture = nullptr)
{
    p.setPlayConfigDetails (0, 2, fs, block);
    p.prepareToPlay (fs, block);
    AudioBuffer<float> buf (2, block);
    MidiBuffer midi;
    const int total = (int) (fs * seconds);
    if (capture) capture->setSize (2, total);
    RenderResult r;
    double sum = 0;
    auto t0 = Clock::now();
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = jmin (block, total - pos);
        AudioBuffer<float> view (buf.getArrayOfWritePointers(), 2, n);
        midi.clear();
        p.processBlock (view, midi);
        for (const auto m : midi) r.midiNotes += m.getMessage().isNoteOn() ? 1 : 0;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                const float s = view.getSample (c, i);
                if (! std::isfinite (s)) r.finite = false;
                r.peak = jmax (r.peak, std::abs (s));
                sum += (double) s * s;
                if (capture) capture->setSample (c, pos + i, s);
            }
    }
    r.load = std::chrono::duration<double> (Clock::now() - t0).count() / seconds;
    r.rms = std::sqrt (sum / (2.0 * total));
    return r;
}

static void writeWav (const AudioBuffer<float>& b, double fs, const File& f)
{
    f.deleteFile();
    WavAudioFormat wav;
    std::unique_ptr<OutputStream> os (f.createOutputStream().release());
    if (auto w = std::unique_ptr<AudioFormatWriter> (wav.createWriterFor (os.get(), fs, 2, 24, {}, 0)))
    {
        os.release();
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
}

// ---- recovery from NaN / Inf ---------------------------------------------------------------
// Majao pattern with the room on, 4 s; at 2 s one voice produces a NaN / Inf. Returns the peak
// of the last second, -1 if a non-finite value came out. Before the fix the NaN stayed in the
// room reverb (silence) and an Inf gave a constant full-scale signal, until re-inserted.
static float recoveryRun (float poison, bool doPoison, int block)
{
    AlphaPerXProcessor p;
    p.previewPlaying = true;
    setParam (p, ParamIDs::style, Majao);
    setParam (p, ParamIDs::room, 0.6f);
    p.regenerateIfSettingsChanged();
    const double fs = 48000.0;
    p.setPlayConfigDetails (0, 2, fs, block);
    p.prepareToPlay (fs, block);
    AudioBuffer<float> buf (2, block);
    MidiBuffer midi;
    const int total = (int) (fs * 4.0), poisonAt = (int) (fs * 2.0);
    float peak = 0.0f;
    bool finite = true, poisoned = false;
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = jmin (block, total - pos);
        AudioBuffer<float> view (buf.getArrayOfWritePointers(), 2, n);
        midi.clear();
        if (doPoison && ! poisoned && pos >= poisonAt) { p.debugPoisonNext (poison); poisoned = true; }
        p.processBlock (view, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                const float s = view.getSample (c, i);
                if (! std::isfinite (s)) finite = false;
                else if (pos + i >= (int) (fs * 3.0)) peak = jmax (peak, std::abs (s));
            }
    }
    return finite ? peak : -1.0f;
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const File outDir (File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "."));
    outDir.createDirectory();

    if (argc > 2 && String (argv[2]) == "calib")
    {
        AlphaPerXProcessor q;
        q.setPlayConfigDetails (0, 2, 48000, 512);
        q.prepareToPlay (48000, 512);
        setParam (q, ParamIDs::output, -24.0f); setParam (q, ParamIDs::room, 0.0f);
        for (int l = 0; l < numLanes; ++l) { setParam (q, ParamIDs::pan (l), 0.0f); setParam (q, ParamIDs::level (l), 0.0f); }
        for (int model = 0; model < 4; ++model)
        {
            setParam (q, ParamIDs::guiraModel, (float) model); setParam (q, ParamIDs::bongoModel, (float) model);
            for (int l = 0; l < numLanes; ++l)
                for (int s = 1; s <= numStrokes (l); ++s)
                {
                    AudioBuffer<float> b (2, 512); MidiBuffer m;
                    for (int k = 0; k < 40; ++k) { q.processBlock (b, m); m.clear(); }
                    m.addEvent (MidiMessage::noteOn (10, midiNoteFor (l, s), (uint8) 110), 0);
                    float pk = 0; double e = 0; int len = 0;
                    AudioBuffer<float> cap (2, 40 * 512);
                    for (int k = 0; k < 40; ++k)
                    {
                        q.processBlock (b, m); m.clear();
                        for (int c = 0; c < 2; ++c) cap.copyFrom (c, k * 512, b, c, 0, 512);
                        const float mg = b.getMagnitude (0, 512);
                        pk = jmax (pk, mg); e += b.getRMSLevel (0, 0, 512);
                        if (mg > pk * 0.03f) len = k;
                    }
                    writeWav (cap, 48000, outDir.getChildFile ("stroke_m" + String (model) + "_l" + String (l) + "_s" + String (s) + ".wav"));
                    std::cout << "model " << model << " " << laneName (l) << " " << strokeName (l, s) << "  peak(dBFS@0dB) " << String (Decibels::gainToDecibels (pk) + 24.0f, 1) << "  len~" << (len * 512 / 48) << "ms\n";
                }
        }
        return 0;
    }

    std::cout << "== Generator ==\n";
    {
        int problems = 0;
        for (int style = 0; style < numStyles; ++style)
            for (int bi = 0; bi < 6; ++bi)
                for (int fi = 0; fi < 4; ++fi)
                    for (float dens : { 0.0f, 0.5f, 1.0f })
                    {
                        Pattern p;
                        GenSettings gs { style, barsForIndex (bi), fillForIndex (fi), 0.8f, dens };
                        generate (p, gs, 0xf);
                        if (p.bars != gs.bars) ++problems;
                        for (int l = 0; l < numLanes; ++l)
                            for (int i = 0; i < maxSteps; ++i)
                            {
                                const auto& s = p.steps[(size_t) l][(size_t) i];
                                if (i >= p.numSteps() && s.stroke != 0) ++problems;
                                if (s.stroke > numStrokes (l) || (s.stroke != 0 && (s.vel == 0 || s.vel > 127 || s.len == 0))) ++problems;
                            }
                        if (countHits (p, Guira) < p.bars * 4 || countHits (p, Macho) + countHits (p, Hembra) < p.bars * 4) ++problems;
                    }
        CHECK (problems == 0, "all styles x lengths x fills x densities produce valid patterns (" + String (problems) + " problems)");

        Pattern a, b;
        GenSettings gs { Derecho, 8, 4, 0.5f, 0.5f };
        generate (a, gs, 0xf);
        generate (b, gs, 0xf);
        CHECK (std::memcmp (a.steps.data(), b.steps.data(), sizeof (a.steps)) == 0, "generation is deterministic for the same seeds");

        Pattern c = a;
        c.laneSeed[Guira] = 999;
        generate (c, gs, 1u << Guira);
        CHECK (std::memcmp (a.steps[Macho].data(), c.steps[Macho].data(), sizeof (a.steps[Macho])) == 0, "regenerating one lane leaves the others");
        CHECK (std::memcmp (a.steps[Guira].data(), c.steps[Guira].data(), sizeof (a.steps[Guira])) != 0, "a new lane seed changes that lane");

        // Derecho bongo: high drum on 1 and 3, low drum on 4 in the first bar
        Pattern d; generate (d, { Derecho, 4, 0, 0.0f, 0.5f }, 0xf);
        CHECK (d.steps[Macho][0].stroke == DrumOpen && d.steps[Macho][8].stroke == DrumOpen && d.steps[Hembra][12].stroke == DrumOpen,
               "derecho: macho open on 1 and 3, hembra open on 4");
        bool straightEighths = true;
        for (int i = 0; i < 64; ++i)
        {
            const auto& g = d.steps[Guira][(size_t) i];
            if ((i % 2 == 0) != (g.stroke == GuiraShort) || (g.stroke != 0 && std::abs ((int) g.vel - 78) > 20 && i % 16 != 0)) straightEighths = false;
        }
        CHECK (straightEighths, "derecho guira: straight even eighths (1 and 2 and 3 and 4 and)");
        Pattern m; generate (m, { Mambo, 4, 0, 0.0f, 0.5f }, 0xf);
        CHECK (m.steps[Guira][0].stroke && m.steps[Guira][4].stroke && m.steps[Guira][6].stroke && m.steps[Guira][8].stroke
               && m.steps[Guira][12].stroke && m.steps[Guira][14].stroke && ! m.steps[Guira][2].stroke,
               "mambo guira plays 1, 2-and, 3, 4-and");
        Pattern j; generate (j, { Majao, 4, 0, 0.0f, 0.5f }, 0xf);
        bool downbeatsOnly = true;
        for (int i = 0; i < 16; ++i) if ((i % 4) != 0 && (j.steps[Macho][(size_t) i].stroke == DrumOpen || j.steps[Hembra][(size_t) i].stroke == DrumOpen)) downbeatsOnly = false;
        CHECK (downbeatsOnly && j.steps[Hembra][12].stroke == DrumOpen, "majao: open tones on the downbeats, low drum on 4");

        Pattern r = d;
        resizePattern (r, 16);
        CHECK (r.bars == 16 && r.steps[Macho][4 * 16 + 8].stroke == d.steps[Macho][8].stroke, "growing a pattern repeats its content");
    }

    std::cout << "== DSP ==\n";
    {
        AlphaPerXProcessor p;
        p.previewPlaying = true;
        setParam (p, ParamIDs::style, Majao);
        p.regenerateIfSettingsChanged();
        for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            auto r = render (p, fs, 256, 6.0);
            std::cout << "  fs " << fs << "  CPU " << String (r.load * 100.0, 3) << "% of one core, peak " << String (r.peak, 3) << ", rms " << String (r.rms, 4) << "\n";
            CHECK (r.finite && r.peak < 0.85f, "finite, peaks below -1.5 dBFS (no limiting) at " + String (fs));
            CHECK (r.rms > 0.005, "audible output at " + String (fs));
            CHECK (r.load < 0.05, "CPU below 5% of a core");
        }
        for (int block : { 1, 7, 64, 333, 4096, 8192 })
        {
            auto r = render (p, 48000, block, 2.0);
            CHECK (r.finite && r.peak < 1.0f && r.rms > 0.003, "block size " + String (block) + " (peak " + String (r.peak, 2) + ")");
        }

        // Worst case: mambo, 32 bars, full density, all lanes loud, room up, 8 kHz-ish tiny blocks
        setParam (p, ParamIDs::style, Mambo); setParam (p, ParamIDs::bars, 5); setParam (p, ParamIDs::density, 1.0f);
        setParam (p, ParamIDs::variation, 1.0f); setParam (p, ParamIDs::room, 1.0f); setParam (p, ParamIDs::output, 12.0f);
        for (int l = 0; l < numLanes; ++l) setParam (p, ParamIDs::level (l), 6.0f);
        setParam (p, ParamIDs::bongoDecay, 2.0f); setParam (p, ParamIDs::guiraDecay, 2.0f);
        p.regenerateIfSettingsChanged();
        auto r = render (p, 192000, 32, 3.0);
        std::cout << "  worst case CPU " << String (r.load * 100.0, 3) << "%, peak " << r.peak << "\n";
        CHECK (r.finite && r.peak <= 1.0f, "extreme settings stay finite and under 0 dBFS");
        CHECK (r.load < 0.08, "worst case CPU below 8% of a core");

        // The downbeat right after PLAY must sound immediately, even with full humanize
        {
            AlphaPerXProcessor h;
            h.previewPlaying = true;
            setParam (h, ParamIDs::humanize, 1.0f);
            AudioBuffer<float> cap;
            render (h, 48000, 256, 0.03, &cap);
            CHECK (cap.getMagnitude (0, 0, 48000 / 50) > 0.02f, "first downbeat plays within 20 ms of PLAY");
        }

        // Every sound model and stroke, through MIDI input (no transport)
        AlphaPerXProcessor q;
        q.setPlayConfigDetails (0, 2, 48000, 512);
        q.prepareToPlay (48000, 512);
        int silent = 0;
        for (int model = 0; model < 4; ++model)
        {
            setParam (q, ParamIDs::guiraModel, (float) model); setParam (q, ParamIDs::bongoModel, (float) model);
            for (int l = 0; l < numLanes; ++l)
                for (int s = 1; s <= numStrokes (l); ++s)
                {
                    AudioBuffer<float> b (2, 512); MidiBuffer m;
                    m.addEvent (MidiMessage::noteOn (10, midiNoteFor (l, s), (uint8) 110), 0);
                    float pk = 0;
                    for (int k = 0; k < 20; ++k)
                    {
                        q.processBlock (b, m); m.clear();
                        pk = jmax (pk, b.getMagnitude (0, 512));
                    }
                    if (! (pk > 0.02f && pk < 1.0f)) { ++silent; std::cout << "  model " << model << " lane " << l << " stroke " << s << " peak " << pk << "\n"; }
                }
        }
        CHECK (silent == 0, "every model and stroke sounds (MIDI input mapping)");

        // Short vs long guira stroke
        auto energy = [&q] (int note)
        {
            AudioBuffer<float> b (2, 512); MidiBuffer m; double e = 0;
            for (int k = 0; k < 30; ++k) { q.processBlock (b, m); m.clear(); }   // let previous ring out
            m.addEvent (MidiMessage::noteOn (10, note, (uint8) 100), 0);
            for (int k = 0; k < 20; ++k) { q.processBlock (b, m); m.clear(); e += b.getRMSLevel (0, 0, 512); }
            return e;
        };
        CHECK (energy (74) > energy (73) * 1.5, "long guira scrape lasts longer than a short stroke");

        // Capture demos for listening
        for (int style = 0; style < numStyles; ++style)
        {
            AlphaPerXProcessor d;
            d.previewPlaying = true;
            setParam (d, ParamIDs::style, (float) style);
            setParam (d, ParamIDs::bars, 2);  // 4 bars
            d.regenerateIfSettingsChanged();
            AudioBuffer<float> cap;
            render (d, 48000, 512, 4 * 4 * 60.0 / 128.0, &cap);
            writeWav (cap, 48000, outDir.getChildFile ("demo_" + styleNames()[style].toLowerCase() + ".wav"));
        }
    }

    std::cout << "== MIDI ==\n";
    {
        AlphaPerXProcessor p;
        p.previewPlaying = true;
        setParam (p, ParamIDs::humanize, 0.0f);
        setParam (p, ParamIDs::bars, 2);       // 4 bars
        p.regenerateIfSettingsChanged();
        const auto& pat = p.getPattern();
        int hits = 0;
        for (int l = 0; l < numLanes; ++l) hits += countHits (pat, l);
        // exactly one loop = 4 bars at 128 bpm, stop a few ms before the loop point
        auto r = render (p, 48000, 480, 4 * 4 * 60.0 / 128.0 - 0.003);
        CHECK (r.midiNotes == hits, "MIDI output: one note per hit over one loop (" + String (r.midiNotes) + " / " + String (hits) + ")");

        ExportOptions o; o.bpm = 128;
        auto mf = buildMidiFile (pat, o);
        int ons = 0;
        for (int t = 0; t < mf.getNumTracks(); ++t)
            for (auto* e : *mf.getTrack (t)) ons += e->message.isNoteOn() ? 1 : 0;
        CHECK (ons == hits, "MIDI file contains every hit");
        auto f = writeTempMidiFile (pat, o);
        FileInputStream in (f);
        MidiFile back;
        CHECK (f.existsAsFile() && back.readFrom (in) && back.getTimeFormat() == 960, "temporary MIDI file for drag & drop is valid: " + f.getFileName());
    }

    std::cout << "== Stems ==\n";
    {
        AlphaPerXProcessor p;
        setParam (p, ParamIDs::bars, 2);   // 4 bars
        p.regenerateIfSettingsChanged();
        const double fs = 48000, bpm = 128;
        const int expected = roundToInt (4 * 4 * fs * 60.0 / bpm);
        AudioBuffer<float> sum (2, expected); sum.clear();
        bool allSound = true;
        auto t0 = Clock::now();
        for (int l = 0; l < numLanes; ++l)
        {
            auto b = p.renderLoop (1u << l, fs, bpm);
            allSound &= b.getNumSamples() == expected && b.getRMSLevel (0, 0, expected) > 0.002f;
            for (int c = 0; c < 2; ++c) sum.addFrom (c, 0, b, c, 0, expected);
        }
        const double ms = std::chrono::duration<double, std::milli> (Clock::now() - t0).count();
        auto mix = p.renderLoop (allLanes, fs, bpm);
        float maxDiff = 0;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < expected; ++i) maxDiff = jmax (maxDiff, std::abs (mix.getSample (c, i) - sum.getSample (c, i)));
        std::cout << "  3 stems of 4 bars rendered in " << ms << " ms, stems vs mix max diff " << maxDiff << "\n";
        CHECK (allSound, "every stem has audio and exactly the loop length (" + String (expected) + " samples)");
        CHECK (maxDiff < 1.0e-4f, "the stems add up to the mix");
        CHECK (mix.getMagnitude (0, expected) <= 0.981f, "stems never clip");
        // Seamless loop: the end of the file continues into its start without a jump
        const float edge = std::abs (mix.getSample (0, expected - 1) - mix.getSample (0, 0));
        CHECK (edge < 0.25f, "loop point has no discontinuity");

        auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("perx_stems_test");
        dir.deleteRecursively(); dir.createDirectory();
        int ok = 0;
        for (int l = 0; l < numLanes; ++l)
        {
            auto f = p.writeStem (1u << l, dir);
            AudioFormatManager fm; fm.registerBasicFormats();
            std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (f));
            ok += r != nullptr && r->numChannels == 2 && r->bitsPerSample == 24;
            auto m = p.writeMidi (1u << l, dir);
            FileInputStream in (m); MidiFile mf;
            ok += mf.readFrom (in) ? 1 : 0;
        }
        CHECK (ok == 2 * numLanes, "per-instrument WAV (24-bit stereo) and MIDI files are written");
        auto t1 = Clock::now();
        setParam (p, ParamIDs::bars, 5);   // 32 bars
        p.regenerateIfSettingsChanged();
        p.writeStem (1u << Guira, dir);
        std::cout << "  32-bar stem written in " << std::chrono::duration<double, std::milli> (Clock::now() - t1).count() << " ms\n";
        dir.deleteRecursively();
    }

    std::cout << "== State ==\n";
    {
        AlphaPerXProcessor p;
        setParam (p, ParamIDs::style, Mambo);
        setParam (p, ParamIDs::bars, 3);
        p.regenerateIfSettingsChanged();
        p.setStep (Guira, 5, { GuiraShort, 99, 1, 0 });   // user edit
        const Pattern before = p.getPattern();
        MemoryBlock mb;
        p.getStateInformation (mb);

        AlphaPerXProcessor q;
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        MessageManager::getInstance()->runDispatchLoopUntil (300);   // the generator timer must NOT overwrite it
        const auto& after = q.getPattern();
        CHECK (after.bars == 8 && std::memcmp (before.steps.data(), after.steps.data(), sizeof (before.steps)) == 0, "edited pattern restored exactly");

        const auto guiraMambo = q.getPattern().steps[Guira];
        setParam (q, ParamIDs::style, Derecho);
        MessageManager::getInstance()->runDispatchLoopUntil (300);
        CHECK (std::memcmp (guiraMambo.data(), q.getPattern().steps[Guira].data(), sizeof (guiraMambo)) != 0, "changing style regenerates");

        setParam (q, ParamIDs::lock (Guira), 1.0f);
        const auto guiraBefore = q.getPattern().steps[Guira];
        q.generateNew();
        CHECK (std::memcmp (guiraBefore.data(), q.getPattern().steps[Guira].data(), sizeof (guiraBefore)) == 0, "locked lane survives GENERATE");
    }

    std::cout << "== Kits ==\n";
    {
        int lane, stroke, layer;
        CHECK (dsp::parseSampleName ("Macho Open v2 (3).WAV", lane, stroke, layer) && lane == Macho && stroke == DrumOpen && layer == 1,
               "file name parsing: 'Macho Open v2 (3).WAV'");
        CHECK (dsp::parseSampleName ("guira-long_04.wav", lane, stroke, layer) && lane == Guira && stroke == GuiraLong, "file name parsing: 'guira-long_04.wav'");
        CHECK (! dsp::parseSampleName ("kick.wav", lane, stroke, layer), "unrelated files are ignored");

        auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("perx_user_kit_test");
        dir.deleteRecursively(); dir.createDirectory();
        for (auto name : { "guira_long_1.wav", "guira_long_2.wav", "macho_open.wav", "notes.txt" })
        {
            AudioBuffer<float> b (1, 8000);
            for (int i = 0; i < 8000; ++i) b.setSample (0, i, 0.5f * std::sin (i * 0.3f) * std::exp (-i / 2000.0f));
            if (String (name).endsWith (".wav")) writeWav (b, 44100, dir.getChildFile (name));
            else dir.getChildFile (name).replaceWithText ("x");
        }
        AlphaPerXProcessor p;
        String report;
        const bool ok = p.loadUserKitFolder (dir, report);
        std::cout << "  " << report << "\n";
        CHECK (ok && p.isUserKit() && p.getKitName() == "perx_user_kit_test", "user kit loads");
        p.setPlayConfigDetails (0, 2, 48000, 512);
        p.prepareToPlay (48000, 512);
        int sounding = 0;
        for (int note : { 74, 60, 61, 65 })   // user guira long, user macho open, factory hembra open + slap
        {
            AudioBuffer<float> b (2, 512); MidiBuffer m;
            m.addEvent (MidiMessage::noteOn (10, note, (uint8) 110), 0);
            float pk = 0;
            for (int k = 0; k < 6; ++k) { p.processBlock (b, m); m.clear(); pk = jmax (pk, b.getMagnitude (0, 512)); }
            sounding += pk > 0.01f;
        }
        CHECK (sounding == 4, "user samples play and missing strokes fall back to the factory kit");
        MemoryBlock mb; p.getStateInformation (mb);
        AlphaPerXProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
        CHECK (q.isUserKit(), "user kit folder is restored with the project");
        p.useFactoryKit();
        MessageManager::getInstance()->runDispatchLoopUntil (100);
        { AudioBuffer<float> b (2, 512); MidiBuffer m; p.processBlock (b, m); }
        CHECK (! p.isUserKit(), "back to the factory kit");
        dir.deleteRecursively();
    }

    std::cout << "== GUI ==\n";
    {
        AlphaPerXProcessor p;
        p.setPlayConfigDetails (0, 2, 48000, 512);
        p.prepareToPlay (48000, 512);
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        ed->setVisible (true);
        auto& panel = static_cast<AlphaPerXEditor*> (ed.get())->getPanel();

        auto snap = [&] (const String& name)
        {
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            outDir.getChildFile (name + ".png").deleteFile();
            FileOutputStream os (outDir.getChildFile (name + ".png"));
            PNGImageFormat().writeImageToStream (img, os);
        };

        setParam (p, ParamIDs::style, Derecho);
        setParam (p, ParamIDs::bars, 3);
        p.regenerateIfSettingsChanged();
        p.playStep = 5; p.laneHit[0] = 1.0f; p.laneHit[1] = 1.0f; p.outPeakL = 0.5f; p.outPeakR = 0.4f;
        for (int k = 0; k < 4; ++k) panel.timerTick();
        snap ("ui_derecho");

        setParam (p, ParamIDs::style, Mambo);
        p.regenerateIfSettingsChanged();
        p.uiPage = 1; p.playStep = 40;
        for (int k = 0; k < 4; ++k) panel.timerTick();
        snap ("ui_mambo");

        auto timePaint = [&] (Rectangle<int> area, int reps)
        {
            Image img (Image::ARGB, ed->getWidth(), ed->getHeight(), true);
            auto t0 = Clock::now();
            for (int r = 0; r < reps; ++r)
            {
                Graphics g (img);
                g.reduceClipRegion (area);
                ed->paintEntireComponent (g, true);
            }
            return std::chrono::duration<double, std::milli> (Clock::now() - t0).count() / reps;
        };

        ed->setSize (MainPanel::W, MainPanel::H);
        std::cout << "  full paint (cold caches): " << timePaint (ed->getLocalBounds(), 1) << " ms\n";
        const double full = timePaint (ed->getLocalBounds(), 20);
        std::cout << "  full paint (warm):        " << full << " ms\n";
        const double column = timePaint ({ 560, 140, 24, 308 }, 200);
        std::cout << "  playhead column repaint:  " << column << " ms\n";
        const double meterT = timePaint ({ 1100, 20, 34, 60 }, 200);
        std::cout << "  meter repaint:            " << meterT << " ms\n";
        const double knob = timePaint ({ 24, 300, 74, 88 }, 200);
        std::cout << "  single knob repaint:      " << knob << " ms\n";

        // Timer tick while playing: playhead moves every tick, meters and LEDs change
        auto t0 = Clock::now();
        for (int k = 0; k < 600; ++k)
        {
            p.playStep = k % 64;
            p.outPeakL = 0.1f + 0.4f * (float) (k % 7) / 7.0f;
            p.laneHit[(size_t) (k % 4)] = 0.9f;
            panel.timerTick();
        }
        const double tick = std::chrono::duration<double, std::milli> (Clock::now() - t0).count() / 600.0;
        std::cout << "  timer tick:               " << tick << " ms\n";

        // Editing a step re-renders the grid cache once
        t0 = Clock::now();
        for (int k = 0; k < 50; ++k)
        {
            p.setStep (Macho, k % 32, { DrumSlap, 110, 1, 0 });
            panel.timerTick();
            timePaint ({ 532, 140, 626, 308 }, 1);
        }
        const double edit = std::chrono::duration<double, std::milli> (Clock::now() - t0).count() / 50.0;
        std::cout << "  step edit + grid re-render: " << edit << " ms\n";

        CHECK (full < 40.0, "full repaint under 40 ms (software renderer)");
        CHECK (column < 1.5 && meterT < 1.0, "playhead and meter repaints are cheap");
        CHECK (tick < 1.0, "UI timer tick under 1 ms");
        CHECK (edit < 25.0, "editing a step stays interactive");

        // Wide view, 8 bars
        setParam (p, ParamIDs::bars, 4);   // 16 bars
        p.regenerateIfSettingsChanged();
        panel.setWide (true);
        panel.setWideBars (8);
        p.uiPage = 0; p.playStep = 37;
        for (int k = 0; k < 4; ++k) panel.timerTick();
        snap ("ui_wide_8");
        const double wideFull = timePaint (ed->getLocalBounds(), 20);
        const double wideCol = timePaint ({ 300, 140, 12, 356 }, 200);
        std::cout << "  wide view full paint: " << wideFull << " ms, playhead column: " << wideCol << " ms\n";
        t0 = Clock::now();
        for (int k = 0; k < 20; ++k)
        {
            p.setStep (Hembra, k * 3, { DrumOpen, 100, 1, 0 });
            panel.timerTick();
            timePaint ({ 204, 140, 954, 356 }, 1);
        }
        const double wideEdit = std::chrono::duration<double, std::milli> (Clock::now() - t0).count() / 20.0;
        std::cout << "  wide view step edit + re-render: " << wideEdit << " ms\n";
        CHECK (wideFull < 40.0 && wideCol < 1.5 && wideEdit < 30.0, "wide view stays fast");
        panel.setWideBars (4);
        for (int k = 0; k < 4; ++k) panel.timerTick();
        snap ("ui_wide_4");
        MemoryBlock wideState; p.getStateInformation (wideState);
        AlphaPerXProcessor w2; w2.setStateInformation (wideState.getData(), (int) wideState.getSize());
        CHECK (w2.uiWide && w2.uiWideBars == 4, "wide view is saved with the project");
        panel.setWide (false);
        for (int k = 0; k < 4; ++k) panel.timerTick();
        CHECK (p.uiBarsPerPage == 2, "back to the normal view");

        ed->setSize (roundToInt (MainPanel::W * 1.5), roundToInt (MainPanel::H * 1.5));
        snap ("ui_scaled_150");
        std::cout << "  scaled 150% full paint (warm): " << timePaint (ed->getLocalBounds(), 5) << " ms\n";
        ed = nullptr;
    }

    std::cout << "== Recovery from NaN / Inf (the plug-in must not stay silent or stuck)\n";
    for (int block : { 64, 512 })
    {
        const float clean = recoveryRun (0.0f, false, block);
        for (float poison : { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity() })
        {
            const float bad = recoveryRun (poison, true, block);
            const double diffDb = 20.0 * std::log10 (jmax (1.0e-9f, bad) / jmax (1.0e-9f, clean));
            CHECK (bad > 0.0f && std::abs (diffDb) < 3.0,
                   "block " + String (block) + ", " + (std::isnan (poison) ? "NaN" : "Inf")
                   + " from a voice: peak after " + String (bad, 4) + " (clean run " + String (clean, 4) + ")");
        }
    }

    std::cout << (failures == 0 ? "ALL TESTS PASSED\n" : "SOME TESTS FAILED\n");
    return failures == 0 ? 0 : 1;
}
