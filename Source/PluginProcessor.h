#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "Pattern.h"
#include "dsp/Sampler.h"
#include "KitLoader.h"
#include "Engine.h"

// Lock-free single-writer / single-reader triple buffer for the pattern.
// The message thread writes, the audio thread picks up the newest complete copy.
class PatternExchange
{
public:
    void initialise (const PerX::Pattern& p)
    {
        for (auto& b : buffers) b = p;
        middle.store (1); writeIdx = 0; readIdx = 2;
    }
    void publish (const PerX::Pattern& p) noexcept   // message thread
    {
        buffers[(size_t) writeIdx] = p;
        writeIdx = middle.exchange (writeIdx | dirtyBit) & indexMask;
    }
    const PerX::Pattern& acquire() noexcept           // audio thread
    {
        if (middle.load (std::memory_order_acquire) & dirtyBit)
            readIdx = middle.exchange (readIdx) & indexMask;
        return buffers[(size_t) readIdx];
    }

private:
    static constexpr int dirtyBit = 4, indexMask = 3;
    std::array<PerX::Pattern, 3> buffers;
    std::atomic<int> middle { 1 };
    int writeIdx = 0, readIdx = 2;
};

//==============================================================================
class AlphaPerXProcessor : public juce::AudioProcessor,
                           private juce::Timer
{
public:
    AlphaPerXProcessor();
    ~AlphaPerXProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Alpha PerX"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    //==========================================================================
    // Pattern API (message thread only)
    const PerX::Pattern& getPattern() const noexcept { return pattern; }
    PerX::GenSettings currentSettings() const;
    void generateNew();                       // new seeds for every unlocked lane
    void regenerateLane (int lane);           // new seed for one lane
    void setStep (int lane, int step, PerX::Step s);
    void clearLane (int lane);
    void regenerateIfSettingsChanged();       // also called by the internal timer
    int getPatternNumber() const noexcept;
    bool isLaneLocked (int lane) const;
    std::atomic<int> patternVersion { 0 };

    // Transport / UI feedback (any thread)
    std::atomic<bool> previewPlaying { false };   // PLAY button (standalone, or audition while the host is stopped)
    std::atomic<int> playStep { -1 };             // absolute step in the pattern, -1 when stopped
    std::atomic<bool> hostIsPlaying { false };
    std::atomic<bool> hostHasTempo { false };
    std::atomic<double> currentBpm { 128.0 };
    std::atomic<float> outPeakL { 0.0f }, outPeakR { 0.0f };
    std::array<std::atomic<float>, PerX::numLanes> laneHit {};
    std::atomic<double> currentSampleRate { 48000.0 };

    // Sound kits (message thread)
    bool loadUserKitFolder (const juce::File& folder, juce::String& report);
    void useFactoryKit();
    juce::String getKitName() const;
    bool isUserKit() const;
    juce::String userKitPath;

    // Offline rendering (message thread): the pattern as a seamless loop, with each lane's
    // sound settings, level and pan (no room, no limiter). laneMask selects the lanes.
    juce::AudioBuffer<float> renderLoop (uint32_t laneMask, double sampleRate, double bpm) const;
    juce::File writeStem (uint32_t laneMask, const juce::File& folder) const;   // returns the written file
    juce::File writeMidi (uint32_t laneMask, const juce::File& folder) const;

    // Editor state saved with the project
    float uiScale = 1.0f;
    int uiPage = 0;              // page of the sequencer view
    int uiBarsPerPage = 2;       // 2 in the normal view, 4 or 8 in the wide view
    bool uiWide = false;
    int uiWideBars = 4;

   #if ALPHA_TEST_BUILD
    void debugPoisonNext (float value) noexcept { debugPoisonValue = value; debugPoisonNextBlock = true; }
    int getRecoveries() const noexcept { return recoveries; }
   #endif

private:
    void timerCallback() override { regenerateIfSettingsChanged(); freeUnusedKits(); }
    void installKit (std::unique_ptr<PerX::dsp::Kit>);
    void freeUnusedKits();
    void stopAllVoices() noexcept;
    void publish();

    struct Event { int offset; int lane; int stroke; float vel; int lenSamples; bool fromSequencer; };
    void addEvent (const Event&) noexcept;
    void triggerVoice (int lane, int stroke, float vel, float lengthSec) noexcept;
    void renderVoices (juce::AudioBuffer<float>&, int start, int end) noexcept;
    void scheduleSequencer (const PerX::Pattern&, double ppqStart, double bpm, int numSamples) noexcept;

    PerX::Pattern pattern;          // master copy, message thread
    PatternExchange exchange;

    // Cached raw parameter pointers (no string lookups on the audio thread)
    struct Raw
    {
        std::atomic<float> *swing, *humanize, *hostSync, *midiOut, *tempo, *room, *output,
                           *guiraModel, *guiraTune, *guiraDecay, *guiraTone,
                           *bongoModel, *bongoTune, *bongoDecay, *bongoTone;
    } raw {};
    std::array<std::atomic<float>*, PerX::numLanes> levelP {}, panP {}, muteP {}, soloP {};

    // Kits: the factory kit lives as long as the processor; user kits are freed only
    // after the audio thread has stopped using them (and a grace period has passed).
    std::unique_ptr<PerX::dsp::Kit> factoryKit;
    struct StoredKit { std::unique_ptr<PerX::dsp::Kit> kit; double retiredAt = 0.0; };
    std::vector<StoredKit> userKits;
    std::atomic<const PerX::dsp::Kit*> requestedKit { nullptr }, audioKitInUse { nullptr };
    const PerX::dsp::Kit* audioKit = nullptr;

    // Voices
    PerX::VoiceEngine engine;

    static constexpr int chunk = 256;
    std::array<std::array<float, chunk>, PerX::numLanes> laneBuf {};
    std::array<float, PerX::numLanes> gainL {}, gainR {}, prevGainL {}, prevGainR {};

    static constexpr int maxEvents = 512;
    std::array<Event, maxEvents> events {};
    int numEvents = 0;

    struct PendingOff { int note; int samplesLeft; };
    static constexpr int maxPending = 128;
    std::array<PendingOff, maxPending> pendingOffs {};
    int numPending = 0;
    juce::MidiBuffer midiOutBuffer;

    juce::Reverb reverb;
    int recoveries = 0;   // self-healing after a NaN / Inf (diagnostics, tests)
   #if ALPHA_TEST_BUILD
    bool debugPoisonNextBlock = false;
    float debugPoisonValue = 0.0f;
   #endif
    float lastRoom = -1.0f;
    double sr = 48000.0;
    double internalPpq = 0.0;
    bool isPrepared = false;
    bool wasPreviewing = false, wasPlaying = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AlphaPerXProcessor)
};
