#include "MidiExport.h"

namespace PerX
{
juce::MidiFile buildMidiFile (const Pattern& p, const ExportOptions& o)
{
    constexpr int ppq = 960;
    juce::MidiMessageSequence seq;

    auto name = juce::MidiMessage::textMetaEvent (3, "Alpha PerX " + styleNames()[juce::jlimit (0, 2, o.style)]);
    seq.addEvent (name, 0.0);
    seq.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / juce::jmax (20.0, o.bpm))), 0.0);
    seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0.0);

    const int numSteps = p.numSteps();
    for (int l = 0; l < numLanes; ++l)
    {
        if ((o.laneMask & (1u << l)) == 0) continue;
        for (int s = 0; s < numSteps; ++s)
        {
            const auto& st = p.steps[(size_t) l][(size_t) s];
            if (st.stroke == 0) continue;
            const double t = s * 0.25 + stepTimeOffsetPpq (s, l, 0, o.swing, o.humanize, o.bpm);
            const double start = juce::jmax (0.0, t) * ppq;
            const double len = juce::jmax (1, (int) st.len) * 0.25 * ppq * 0.92;
            const int note = midiNoteFor (l, st.stroke);
            const int vel = humanizedVelocity (st.vel, s, l, 0, o.humanize);
            seq.addEvent (juce::MidiMessage::noteOn (10, note, (juce::uint8) vel), start);
            seq.addEvent (juce::MidiMessage::noteOff (10, note), start + len);
        }
    }
    seq.addEvent (juce::MidiMessage::endOfTrack(), (double) numSteps * 0.25 * ppq);
    seq.sort();
    seq.updateMatchedPairs();

    juce::MidiFile f;
    f.setTicksPerQuarterNote (ppq);
    f.addTrack (seq);
    return f;
}

juce::String suggestedFileName (const Pattern& p, const ExportOptions& o)
{
    juce::String lanes;
    if (o.laneMask == 0xfu) lanes = "All";
    else
        for (int l = 0; l < numLanes; ++l)
            if (o.laneMask & (1u << l))
                lanes << (lanes.isEmpty() ? "" : "-") << laneName (l).removeCharacters (" ");
    return "Alpha PerX " + styleNames()[juce::jlimit (0, 2, o.style)] + " " + juce::String (p.bars)
           + (p.bars == 1 ? " bar " : " bars ") + lanes + " " + juce::String (juce::roundToInt (o.bpm)) + "bpm.mid";
}

juce::File writeTempMidiFile (const Pattern& p, const ExportOptions& o)
{
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Alpha PerX");
    dir.createDirectory();
    auto file = dir.getChildFile (suggestedFileName (p, o));
    file.deleteFile();
    auto mf = buildMidiFile (p, o);
    if (auto os = file.createOutputStream())
    {
        mf.writeTo (*os, 1);
        os->flush();
    }
    return file;
}
}
