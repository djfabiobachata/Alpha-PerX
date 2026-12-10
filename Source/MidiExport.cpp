#include "MidiExport.h"

namespace PerX
{
juce::MidiFile buildMidiFile (const Pattern& p, const ExportOptions& o)
{
    constexpr int ppq = 960;
    juce::MidiMessageSequence seq;

    juce::String trackName = "Alpha PerX " + styleNames()[juce::jlimit (0, 2, o.style)];
    for (int l = 0; l < numLanes; ++l)
        if (o.laneMask == (1u << l)) trackName = laneName (l) + " - " + trackName;
    auto name = juce::MidiMessage::textMetaEvent (3, trackName);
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

juce::String suggestedFileName (const Pattern& p, const ExportOptions& o, const juce::String& extension)
{
    juce::String lanes;
    if ((o.laneMask & allLanes) == allLanes) lanes = "All";
    else
        for (int l = 0; l < numLanes; ++l)
            if (o.laneMask & (1u << l))
                lanes << (lanes.isEmpty() ? "" : "-") << laneName (l).removeCharacters (" ");
    return "Alpha PerX " + styleNames()[juce::jlimit (0, 2, o.style)] + " " + juce::String (p.bars)
           + (p.bars == 1 ? " bar " : " bars ") + lanes + " " + juce::String (juce::roundToInt (o.bpm)) + "bpm" + extension;
}

juce::File dragFolder()
{
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Alpha PerX");
    dir.createDirectory();
    return dir;
}

bool writeWavFile (const juce::AudioBuffer<float>& b, double sampleRate, const juce::File& file)
{
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (file.createOutputStream().release());
    if (os == nullptr) return false;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sampleRate, (unsigned int) b.getNumChannels(), 24, {}, 0));
    if (w == nullptr) return false;
    os.release();   // the writer owns the stream now
    return w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

juce::File writeTempMidiFile (const Pattern& p, const ExportOptions& o)
{
    auto file = dragFolder().getChildFile (suggestedFileName (p, o));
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
