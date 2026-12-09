#include "PluginProcessor.h"
#include "gui/PluginEditor.h"

using namespace juce;
using namespace PerX;

AlphaPerXProcessor::AlphaPerXProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AlphaPerX", createParameterLayout())
{
    auto r = [this] (const String& id) { auto* p = apvts.getRawParameterValue (id); jassert (p != nullptr); return p; };
    raw.swing = r (ParamIDs::swing);           raw.humanize = r (ParamIDs::humanize);
    raw.hostSync = r (ParamIDs::hostSync);     raw.midiOut = r (ParamIDs::midiOut);
    raw.tempo = r (ParamIDs::tempo);           raw.room = r (ParamIDs::room);       raw.output = r (ParamIDs::output);
    raw.guiraModel = r (ParamIDs::guiraModel); raw.guiraTune = r (ParamIDs::guiraTune);
    raw.guiraDecay = r (ParamIDs::guiraDecay); raw.guiraTone = r (ParamIDs::guiraTone);
    raw.bongoModel = r (ParamIDs::bongoModel); raw.bongoTune = r (ParamIDs::bongoTune);
    raw.bongoDecay = r (ParamIDs::bongoDecay); raw.bongoTone = r (ParamIDs::bongoTone);
    raw.bellModel = r (ParamIDs::bellModel);   raw.bellTune = r (ParamIDs::bellTune);
    raw.bellDecay = r (ParamIDs::bellDecay);   raw.bellTone = r (ParamIDs::bellTone);
    for (int l = 0; l < numLanes; ++l)
    {
        levelP[(size_t) l] = r (ParamIDs::level (l));
        panP[(size_t) l]   = r (ParamIDs::pan (l));
        muteP[(size_t) l]  = r (ParamIDs::mute (l));
        soloP[(size_t) l]  = r (ParamIDs::solo (l));
    }
    for (auto& h : laneHit) h.store (0.0f);

    factoryKit = loadFactoryKit();
    requestedKit.store (factoryKit.get());
    audioKit = factoryKit.get();

    // A pleasant first pattern
    pattern.laneSeed = { 0x5eed0001u, 0x5eed0002u, 0x5eed0003u, 0x5eed0004u };
    generate (pattern, currentSettings(), 0xfu);
    exchange.initialise (pattern);
    midiOutBuffer.ensureSize (4096);

    startTimerHz (15);
}

AlphaPerXProcessor::~AlphaPerXProcessor() { stopTimer(); }

bool AlphaPerXProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == AudioChannelSet::stereo() || out == AudioChannelSet::mono();
}

//==============================================================================
GenSettings AlphaPerXProcessor::currentSettings() const
{
    GenSettings g;
    g.style = roundToInt (apvts.getRawParameterValue (ParamIDs::style)->load());
    g.bars = barsForIndex (roundToInt (apvts.getRawParameterValue (ParamIDs::bars)->load()));
    g.fillEvery = fillForIndex (roundToInt (apvts.getRawParameterValue (ParamIDs::fills)->load()));
    g.variation = apvts.getRawParameterValue (ParamIDs::variation)->load();
    g.density = apvts.getRawParameterValue (ParamIDs::density)->load();
    return g;
}

bool AlphaPerXProcessor::isLaneLocked (int lane) const
{
    return apvts.getRawParameterValue (ParamIDs::lock (lane))->load() > 0.5f;
}

void AlphaPerXProcessor::publish()
{
    exchange.publish (pattern);
    patternVersion.fetch_add (1);
}

void AlphaPerXProcessor::regenerateIfSettingsChanged()
{
    const auto gs = currentSettings();
    if (gs.hash() == pattern.settingsHash)
        return;

    uint32_t mask = 0;
    for (int l = 0; l < numLanes; ++l)
        if (! isLaneLocked (l)) mask |= 1u << l;
    generate (pattern, gs, mask);
    publish();
}

void AlphaPerXProcessor::generateNew()
{
    auto& rng = Random::getSystemRandom();
    uint32_t mask = 0;
    for (int l = 0; l < numLanes; ++l)
        if (! isLaneLocked (l))
        {
            mask |= 1u << l;
            pattern.laneSeed[(size_t) l] = (uint32_t) rng.nextInt() | 1u;
        }
    generate (pattern, currentSettings(), mask);
    publish();
}

void AlphaPerXProcessor::regenerateLane (int lane)
{
    if (lane < 0 || lane >= numLanes) return;
    pattern.laneSeed[(size_t) lane] = (uint32_t) Random::getSystemRandom().nextInt() | 1u;
    generate (pattern, currentSettings(), 1u << lane);
    publish();
}

void AlphaPerXProcessor::setStep (int lane, int step, Step s)
{
    if (lane < 0 || lane >= numLanes || step < 0 || step >= pattern.numSteps()) return;
    pattern.steps[(size_t) lane][(size_t) step] = s;
    publish();
}

void AlphaPerXProcessor::clearLane (int lane)
{
    if (lane < 0 || lane >= numLanes) return;
    pattern.clearLane (lane);
    publish();
}

//==============================================================================
void AlphaPerXProcessor::installKit (std::unique_ptr<dsp::Kit> kit)
{
    const auto now = Time::getMillisecondCounterHiRes();
    for (auto& k : userKits) if (k.retiredAt == 0.0) k.retiredAt = now;
    const dsp::Kit* raw = kit != nullptr ? kit.get() : factoryKit.get();
    if (kit != nullptr) userKits.push_back ({ std::move (kit), 0.0 });
    requestedKit.store (raw);
    if (! isPrepared) audioKit = raw;   // no audio running yet
}

void AlphaPerXProcessor::freeUnusedKits()
{
    const auto now = Time::getMillisecondCounterHiRes();
    const auto* inUse = audioKitInUse.load();
    const auto* req = requestedKit.load();
    userKits.erase (std::remove_if (userKits.begin(), userKits.end(), [&] (const StoredKit& k)
    {
        return k.retiredAt > 0.0 && now - k.retiredAt > 1500.0 && k.kit.get() != inUse && k.kit.get() != req;
    }), userKits.end());
}

bool AlphaPerXProcessor::loadUserKitFolder (const File& folder, String& report)
{
    auto kit = loadUserKit (folder, *factoryKit, report);
    if (kit == nullptr) return false;
    userKitPath = folder.getFullPathName();
    installKit (std::move (kit));
    patternVersion.fetch_add (1);
    return true;
}

void AlphaPerXProcessor::useFactoryKit()
{
    userKitPath = {};
    installKit (nullptr);
}

String AlphaPerXProcessor::getKitName() const
{
    const auto* k = requestedKit.load();
    return k != nullptr ? k->name : String ("Factory");
}

bool AlphaPerXProcessor::isUserKit() const
{
    const auto* k = requestedKit.load();
    return k != nullptr && k->isUser;
}

void AlphaPerXProcessor::stopAllVoices() noexcept
{
    for (auto& v : guira) v.active = false;
    for (auto& v : macho) v.active = false;
    for (auto& v : hembra) v.active = false;
    for (auto& v : bell) v.active = false;
}

int AlphaPerXProcessor::getPatternNumber() const noexcept
{
    uint32_t h = 0;
    for (auto s : pattern.laneSeed) h = hash32 (h ^ s);
    return (int) (h % 10000u);
}

//==============================================================================
void AlphaPerXProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    currentSampleRate.store (sampleRate);
    for (auto& v : guira)  v.prepare ((float) sr);
    for (auto& v : macho)  v.prepare ((float) sr);
    for (auto& v : hembra) v.prepare ((float) sr);
    for (auto& v : bell)   v.prepare ((float) sr);
    isPrepared = true;

    reverb.setSampleRate (sr);
    reverb.reset();
    lastRoom = -1.0f;
    numEvents = 0;
    numPending = 0;
    prevGainL.fill (0.0f); prevGainR.fill (0.0f);
    wasPlaying = false;
}

//==============================================================================
void AlphaPerXProcessor::addEvent (const Event& e) noexcept
{
    if (numEvents >= maxEvents) return;
    // insertion keeps events sorted by offset (stable)
    int i = numEvents++;
    while (i > 0 && events[(size_t) i - 1].offset > e.offset) { events[(size_t) i] = events[(size_t) i - 1]; --i; }
    events[(size_t) i] = e;
}

void AlphaPerXProcessor::triggerVoice (int lane, int stroke, float vel, float lengthSec) noexcept
{
    if (audioKit == nullptr || lane < 0 || lane >= numLanes || stroke < 1 || stroke > 4) return;

    auto pickVoice = [] (auto& pool) -> dsp::SampleVoice&
    {
        int best = 0, oldest = -1;
        for (int i = 0; i < (int) pool.size(); ++i)
        {
            if (! pool[(size_t) i].active) return pool[(size_t) i];
            if (pool[(size_t) i].age > oldest) { oldest = pool[(size_t) i].age; best = i; }
        }
        return pool[(size_t) best];
    };

    const dsp::SoundParams& sp = lane == Guira ? guiraSp : lane == Campana ? bellSp : bongoSp;
    const dsp::Character ch = lane == Guira ? dsp::guiraCharacter (sp.model)
                            : lane == Campana ? dsp::bellCharacter (sp.model)
                                              : dsp::bongoCharacter (sp.model);
    vel = jlimit (0.01f, 1.0f, vel);
    const int layer = vel < 0.45f ? 0 : vel < 0.8f ? 1 : 2;
    const auto* rrs = audioKit->find (lane, stroke, layer, ch.bellBank);
    if (rrs == nullptr || rrs->empty()) return;
    auto& counter = roundRobin[(size_t) lane][(size_t) stroke];
    const auto& sample = (*rrs)[(size_t) (counter++ % (uint32_t) rrs->size())];

    // Relative stroke levels (samples are peak-normalised; velocity sets the dynamics)
    static const float strokeGain[numLanes][5] = {
        { 0, 0.58f, 0.55f, 0, 0 },          // guira short / long
        { 0, 0.62f, 0.50f, 0.60f, 0.24f },  // macho open / muted / slap / tip
        { 0, 0.66f, 0.52f, 0.62f, 0.26f },  // hembra
        { 0, 0.55f, 0.42f, 0, 0 },          // campana mouth / neck
    };
    const float gain = strokeGain[lane][stroke] * std::pow (vel, 1.35f);
    const float pitch = std::pow (2.0f, sp.tuneSemis / 12.0f);
    const float decay = jlimit (0.05f, 1.0f, sp.decay * ch.decay);
    const float tone = jlimit (-1.0f, 1.0f, sp.tone + ch.tone);

    switch (lane)
    {
        case Guira:
        {
            for (auto& v : guira) v.choke (0.006f);            // a new stroke stops the previous scrape
            const float gate = stroke == GuiraLong ? jmax (0.06f, lengthSec * (0.55f + 0.45f * sp.decay)) : -1.0f;
            pickVoice (guira).trigger (sample, gain, pitch, stroke == GuiraShort ? decay : 1.0f, gate, tone);
            break;
        }
        case Macho:
        case Hembra:
        {
            auto& pool = lane == Macho ? macho : hembra;
            const float chokeTime = stroke == DrumOpen || stroke == DrumSlap ? 0.03f : 0.08f;  // the hand damps the skin
            for (auto& v : pool) v.choke (chokeTime);
            pickVoice (pool).trigger (sample, gain, pitch, decay, -1.0f, tone);
            break;
        }
        case Campana:
        {
            for (auto& v : bell) v.choke (stroke == BellNeck ? 0.02f : 0.06f);
            pickVoice (bell).trigger (sample, gain, pitch, decay, -1.0f, tone);
            break;
        }
        default: break;
    }
    laneHit[(size_t) lane].store (vel);
}

void AlphaPerXProcessor::renderVoices (AudioBuffer<float>& buffer, int start, int end) noexcept
{
    const int numCh = buffer.getNumChannels();
    const int total = buffer.getNumSamples();
    while (start < end)
    {
        const int n = jmin (chunk, end - start);
        for (auto& b : laneBuf) std::fill (b.begin(), b.begin() + n, 0.0f);

        for (auto& v : guira)  if (v.active) v.render (laneBuf[Guira].data(), n);
        for (auto& v : macho)  if (v.active) v.render (laneBuf[Macho].data(), n);
        for (auto& v : hembra) if (v.active) v.render (laneBuf[Hembra].data(), n);
        for (auto& v : bell)   if (v.active) v.render (laneBuf[Campana].data(), n);

        float* L = buffer.getWritePointer (0);
        float* R = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
        for (int l = 0; l < numLanes; ++l)
        {
            const float* src = laneBuf[(size_t) l].data();
            // gain ramps across the whole host block (no zipper noise on automation)
            const float gl0 = prevGainL[(size_t) l], gr0 = prevGainR[(size_t) l];
            const float dl = (gainL[(size_t) l] - gl0) / (float) jmax (1, total);
            const float dr = (gainR[(size_t) l] - gr0) / (float) jmax (1, total);
            for (int i = 0; i < n; ++i)
            {
                const float pos = (float) (start + i);
                const float s = src[i];
                if (R != nullptr) { L[start + i] += s * (gl0 + dl * pos); R[start + i] += s * (gr0 + dr * pos); }
                else L[start + i] += s * 0.5f * ((gl0 + dl * pos) + (gr0 + dr * pos));
            }
        }
        start += n;
    }
}

void AlphaPerXProcessor::scheduleSequencer (const Pattern& p, double ppqStart, double bpm, int numSamples) noexcept
{
    const int numSteps = p.numSteps();
    if (numSteps <= 0) return;

    const double ppqPerSample = bpm / 60.0 / sr;
    const double ppqEnd = ppqStart + numSamples * ppqPerSample;
    const double loopLen = (double) p.bars * 4.0;
    const double margin = 0.15;   // offsets are only positive (swing + late humanize)
    const float swing = raw.swing->load(), human = raw.humanize->load();

    const auto kFirst = (int64) std::floor ((ppqStart - margin) / loopLen);
    const auto kLast  = (int64) std::floor ((ppqEnd + margin) / loopLen);
    for (int64 k = kFirst; k <= kLast; ++k)
    {
        const double base = (double) k * loopLen;
        const int sFrom = jmax (0, (int) std::floor ((ppqStart - base - margin) * 4.0));
        const int sTo = jmin (numSteps - 1, (int) std::ceil ((ppqEnd - base + margin) * 4.0));
        for (int s = sFrom; s <= sTo; ++s)
            for (int l = 0; l < numLanes; ++l)
            {
                const auto& st = p.steps[(size_t) l][(size_t) s];
                if (st.stroke == 0) continue;
                const double t = base + s * 0.25 + stepTimeOffsetPpq (s, l, (uint32_t) k, swing, human, bpm);
                if (t < ppqStart || t >= ppqEnd) continue;
                const int offset = jlimit (0, numSamples - 1, (int) ((t - ppqStart) / ppqPerSample));
                const int vel = humanizedVelocity (st.vel, s, l, (uint32_t) k, human);
                const double lenPpq = jmax (1, (int) st.len) * 0.25;
                addEvent ({ offset, l, st.stroke, (float) vel / 127.0f, jmax (16, (int) (lenPpq * 0.92 / ppqPerSample)), true });
            }
    }

    auto stepNow = (int64) std::floor (ppqStart * 4.0);
    stepNow %= numSteps;
    if (stepNow < 0) stepNow += numSteps;
    playStep.store ((int) stepNow);
}

//==============================================================================
void AlphaPerXProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (n <= 0) { midi.clear(); return; }

    const Pattern& pat = exchange.acquire();

    // Kit change: the old kit's samples may be freed afterwards, so its voices stop now
    if (const auto* k = requestedKit.load(); k != audioKit)
    {
        stopAllVoices();
        audioKit = k;
    }
    audioKitInUse.store (audioKit);
    numEvents = 0;
    midiOutBuffer.clear();
    const bool sendMidi = raw.midiOut->load() > 0.5f;

    // Sound parameters (read once per block)
    guiraSp = { roundToInt (raw.guiraModel->load()), raw.guiraTune->load(), raw.guiraDecay->load(), raw.guiraTone->load() };
    bongoSp = { roundToInt (raw.bongoModel->load()), raw.bongoTune->load(), raw.bongoDecay->load(), raw.bongoTone->load() };
    bellSp  = { roundToInt (raw.bellModel->load()),  raw.bellTune->load(),  raw.bellDecay->load(),  raw.bellTone->load() };

    // Mixer gains with mute / solo
    bool anySolo = false;
    for (int l = 0; l < numLanes; ++l) anySolo |= soloP[(size_t) l]->load() > 0.5f;
    for (int l = 0; l < numLanes; ++l)
    {
        const bool audible = muteP[(size_t) l]->load() < 0.5f && (! anySolo || soloP[(size_t) l]->load() > 0.5f);
        const float lv = levelP[(size_t) l]->load();
        const float g = audible && lv > -59.9f ? Decibels::decibelsToGain (lv) : 0.0f;
        const float pan = panP[(size_t) l]->load();
        const float a = (pan + 1.0f) * MathConstants<float>::pi * 0.25f;
        gainL[(size_t) l] = g * std::cos (a) * 1.4142f;
        gainR[(size_t) l] = g * std::sin (a) * 1.4142f;
    }

    // Incoming MIDI plays the sounds (so dragged MIDI can be played back through Alpha PerX)
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        int lane, stroke;
        if (m.isNoteOn() && laneStrokeForNote (m.getNoteNumber(), lane, stroke))
            addEvent ({ jlimit (0, n - 1, meta.samplePosition), lane, stroke, m.getFloatVelocity(), 0, false });
    }

    // Transport
    bool hostPlaying = false, hostTempo = false;
    double hostPpq = 0.0, bpm = (double) raw.tempo->load();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) { bpm = *b; hostTempo = true; }
            if (auto q = pos->getPpqPosition()) { hostPpq = *q; hostPlaying = pos->getIsPlaying(); }
        }
    bpm = jlimit (20.0, 400.0, bpm);
    hostIsPlaying.store (hostPlaying);
    hostHasTempo.store (hostTempo);
    currentBpm.store (bpm);

    const bool followHost = raw.hostSync->load() > 0.5f;
    const bool preview = previewPlaying.load();
    bool playing = false;
    double ppqStart = 0.0;

    if (hostPlaying && followHost)
    {
        playing = true;
        ppqStart = hostPpq;
    }
    else if (preview)
    {
        if (! wasPreviewing) internalPpq = 0.0;
        playing = true;
        ppqStart = internalPpq;
        internalPpq += n * bpm / 60.0 / sr;
    }
    wasPreviewing = preview && ! (hostPlaying && followHost);

    if (playing)
        scheduleSequencer (pat, ppqStart, bpm, n);
    else
        playStep.store (-1);

    // Stopped: release every MIDI note we started
    if (wasPlaying && ! playing && sendMidi)
    {
        for (int i = 0; i < numPending; ++i)
            midiOutBuffer.addEvent (MidiMessage::noteOff (10, pendingOffs[(size_t) i].note), 0);
        numPending = 0;
    }
    wasPlaying = playing;

    // MIDI output: pending note-offs from previous blocks
    if (sendMidi)
    {
        int w = 0;
        for (int i = 0; i < numPending; ++i)
        {
            auto po = pendingOffs[(size_t) i];
            if (po.samplesLeft < n) midiOutBuffer.addEvent (MidiMessage::noteOff (10, po.note), jmax (0, po.samplesLeft));
            else { po.samplesLeft -= n; pendingOffs[(size_t) w++] = po; }
        }
        numPending = w;
    }
    else numPending = 0;

    // Render, splitting the block at every hit (sample-accurate timing)
    int pos = 0;
    for (int e = 0; e < numEvents; ++e)
    {
        const auto& ev = events[(size_t) e];
        if (ev.offset > pos) { renderVoices (buffer, pos, ev.offset); pos = ev.offset; }

        float lengthSec = (float) ev.lenSamples / (float) sr;
        if (! ev.fromSequencer && ev.lane == Guira) lengthSec = ev.stroke == GuiraLong ? (float) (30.0 / bpm) : 0.05f;
        triggerVoice (ev.lane, ev.stroke, ev.vel, lengthSec);

        if (sendMidi && ev.fromSequencer)
        {
            const int note = midiNoteFor (ev.lane, ev.stroke);
            midiOutBuffer.addEvent (MidiMessage::noteOn (10, note, jlimit (0.01f, 1.0f, ev.vel)), ev.offset);
            const int offAt = ev.offset + ev.lenSamples;
            if (offAt < n) midiOutBuffer.addEvent (MidiMessage::noteOff (10, note), offAt);
            else if (numPending < maxPending) pendingOffs[(size_t) numPending++] = { note, offAt - n };
        }
    }
    if (pos < n) renderVoices (buffer, pos, n);
    prevGainL = gainL; prevGainR = gainR;

    midi.swapWith (midiOutBuffer);

    // Master: room, output gain, soft clip, meters
    const int numCh = buffer.getNumChannels();
    const float room = raw.room->load();
    if (room > 0.001f && numCh > 1)
    {
        if (std::abs (room - lastRoom) > 0.001f)
        {
            Reverb::Parameters rp;
            rp.roomSize = 0.30f + 0.25f * room;
            rp.damping = 0.45f;
            rp.width = 0.9f;
            rp.wetLevel = 0.4f * room;
            rp.dryLevel = 1.0f;
            rp.freezeMode = 0.0f;
            reverb.setParameters (rp);
            lastRoom = room;
        }
        reverb.processStereo (buffer.getWritePointer (0), buffer.getWritePointer (1), n);
    }

    const float outGain = 0.45f * Decibels::decibelsToGain (raw.output->load());   // about -7 dB headroom trim
    float pk[2] = { 0.0f, 0.0f };
    for (int c = 0; c < jmin (2, numCh); ++c)
    {
        float* d = buffer.getWritePointer (c);
        for (int i = 0; i < n; ++i)
        {
            float x = d[i] * outGain;
            const float ax = std::abs (x);
            if (ax > 0.85f) // soft knee limiter keeps hot hits under 0 dBFS
                x = std::copysign (0.85f + 0.15f * std::tanh ((ax - 0.85f) / 0.15f), x);
            d[i] = x;
            pk[c] = jmax (pk[c], std::abs (x));
        }
    }
    if (numCh == 1) pk[1] = pk[0];
    auto storeMax = [] (std::atomic<float>& a, float v) { float cur = a.load(); while (v > cur && ! a.compare_exchange_weak (cur, v)) {} };
    storeMax (outPeakL, pk[0]);
    storeMax (outPeakR, pk[1]);
}

//==============================================================================
void AlphaPerXProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.removeChild (state.getChildWithName ("PATTERN"), nullptr);

    ValueTree pt ("PATTERN");
    pt.setProperty ("bars", pattern.bars, nullptr);
    pt.setProperty ("hash", (int64) pattern.settingsHash, nullptr);
    for (int l = 0; l < numLanes; ++l)
    {
        pt.setProperty ("seed" + String (l), (int64) pattern.laneSeed[(size_t) l], nullptr);
        MemoryBlock mb (pattern.steps[(size_t) l].data(), sizeof (Step) * (size_t) maxSteps);
        pt.setProperty ("lane" + String (l), mb.toBase64Encoding(), nullptr);
    }
    state.appendChild (pt, nullptr);
    state.setProperty ("uiScale", uiScale, nullptr);
    state.setProperty ("uiPage", uiPage, nullptr);
    state.setProperty ("userKit", userKitPath, nullptr);
    state.setProperty ("version", ALPHA_VERSION_STRING, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void AlphaPerXProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto state = ValueTree::fromXml (*xml);
    const auto pt = state.getChildWithName ("PATTERN");
    uiScale = (float) state.getProperty ("uiScale", 1.0f);
    uiPage = (int) state.getProperty ("uiPage", 0);
    const String kitPath = state.getProperty ("userKit", "").toString();
    if (kitPath != userKitPath)
    {
        String report;
        if (kitPath.isEmpty() || ! loadUserKitFolder (File (kitPath), report))
            useFactoryKit();
    }
    state.removeProperty ("userKit", nullptr);
    state.removeChild (pt, nullptr);
    apvts.replaceState (state);

    bool restored = false;
    if (pt.isValid())
    {
        Pattern p;
        p.bars = jlimit (1, maxBars, (int) pt.getProperty ("bars", 4));
        p.settingsHash = (uint32_t) (int64) pt.getProperty ("hash", 0);
        restored = true;
        for (int l = 0; l < numLanes; ++l)
        {
            p.laneSeed[(size_t) l] = (uint32_t) (int64) pt.getProperty ("seed" + String (l), (int64) (l + 1));
            MemoryBlock mb;
            if (mb.fromBase64Encoding (pt.getProperty ("lane" + String (l)).toString())
                && mb.getSize() == sizeof (Step) * (size_t) maxSteps)
                std::memcpy (p.steps[(size_t) l].data(), mb.getData(), mb.getSize());
            else
                restored = false;
        }
        if (restored) pattern = p;
    }
    if (! restored)
        generate (pattern, currentSettings(), 0xfu);

    // Never overwrite a restored pattern: adopt the restored settings as "already generated".
    if (restored) pattern.settingsHash = currentSettings().hash();
    publish();
}

//==============================================================================
AudioProcessorEditor* AlphaPerXProcessor::createEditor() { return new AlphaPerXEditor (*this); }

#ifndef ALPHA_TEST_BUILD
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AlphaPerXProcessor(); }
#endif
