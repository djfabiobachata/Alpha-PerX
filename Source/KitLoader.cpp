#include "KitLoader.h"
#include "AlphaAssets.h"

namespace PerX
{
using namespace dsp;

std::unique_ptr<Kit> loadFactoryKit()
{
    auto kit = std::make_unique<Kit>();
    kit->name = "Factory";
    juce::WavAudioFormat wav;
    for (int i = 0; i < AlphaAssets::namedResourceListSize; ++i)
    {
        const juce::String file (AlphaAssets::originalFilenames[i]);
        if (! file.endsWithIgnoreCase (".wav")) continue;
        int lane, stroke, layer, bellBank;
        if (! parseSampleName (file, lane, stroke, layer, bellBank)) continue;
        int size = 0;
        const char* data = AlphaAssets::getNamedResource (AlphaAssets::namedResourceList[i], size);
        if (data == nullptr || size <= 0) continue;
        auto stream = std::make_unique<juce::MemoryInputStream> (data, (size_t) size, false);
        std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (stream.release(), true));
        Sample s;
        if (reader != nullptr && readSample (*reader, s))
        {
            kit->bank (lane, stroke, layer, bellBank).push_back (std::move (s));
            ++kit->numFiles;
        }
    }
    return kit;
}

std::unique_ptr<Kit> loadUserKit (const juce::File& folder, const Kit& factory, juce::String& report)
{
    if (! folder.isDirectory()) { report = "Folder not found"; return nullptr; }
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();

    auto kit = std::make_unique<Kit>();
    kit->name = folder.getFileName();
    kit->isUser = true;
    int skipped = 0;
    for (const auto& entry : juce::RangedDirectoryIterator (folder, true, "*.wav;*.aif;*.aiff;*.flac", juce::File::findFiles))
    {
        if (kit->numFiles >= 256) break;
        const auto f = entry.getFile();
        int lane, stroke, layer, bellBank;
        if (! parseSampleName (f.getFileName(), lane, stroke, layer, bellBank)) { ++skipped; continue; }
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (f));
        Sample s;
        if (reader != nullptr && readSample (*reader, s))
        {
            kit->bank (lane, stroke, layer, bellBank).push_back (std::move (s));
            ++kit->numFiles;
        }
        else ++skipped;
    }
    if (kit->numFiles == 0)
    {
        report = "No usable files in \"" + folder.getFileName() + "\" (see the README for the file names)";
        return nullptr;
    }

    // Strokes missing from the folder keep the factory sounds
    int kept = 0;
    for (int l = 0; l < numLanes; ++l)
        for (int s = 1; s <= 4; ++s)
            for (int bank = 0; bank < (l == Campana ? 2 : 1); ++bank)
                if (kit->strokeEmpty (l, s, bank) && ! factory.strokeEmpty (l, s, bank))
                {
                    for (int layer = 0; layer < Kit::numLayers; ++layer)
                        kit->bank (l, s, layer, bank) = const_cast<Kit&> (factory).bank (l, s, layer, bank);
                    ++kept;
                }
    report = "Kit \"" + kit->name + "\": " + juce::String (kit->numFiles) + " files loaded"
             + (skipped > 0 ? ", " + juce::String (skipped) + " skipped" : juce::String())
             + (kept > 0 ? ", missing strokes use the factory sounds" : juce::String());
    return kit;
}
}
