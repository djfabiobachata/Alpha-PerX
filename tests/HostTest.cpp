// Loads the built VST3 binary like a DAW would: scan, instantiate, process, save/restore state, open editor.
#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>
using namespace juce;

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    if (argc < 2) { std::cout << "usage: HostTest <plugin.vst3>\n"; return 2; }
    VST3PluginFormat fmt;
    OwnedArray<PluginDescription> types;
    fmt.findAllTypesForFile (types, argv[1]);
    if (types.isEmpty()) { std::cout << "FAIL: no plugin found\n"; return 1; }
    auto& d = *types[0];
    std::cout << "found: " << d.name << " by " << d.manufacturerName << " category " << d.category << " v" << d.version << "\n";
    String err;
    auto inst = fmt.createInstanceFromDescription (d, 48000, 512, err);
    if (! inst) { std::cout << "FAIL: " << err << "\n"; return 1; }
    std::cout << "params: " << inst->getParameters().size() << ", latency before prepare: " << inst->getLatencySamples() << "\n";
    for (auto* p : inst->getParameters()) std::cout << "   " << p->getName (40) << " = " << p->getCurrentValueAsText() << "\n";
    inst->setPlayConfigDetails (2, 2, 48000, 512);
    inst->prepareToPlay (48000, 512);
    std::cout << "latency: " << inst->getLatencySamples() << "\n";
    AudioBuffer<float> buf (2, 512); MidiBuffer midi; bool ok = true;
    for (int b = 0; b < 200; ++b)
    {
        buf.clear(); midi.clear();
        if (b % 10 == 0) midi.addEvent (MidiMessage::noteOn (10, 60 + (b / 10) % 8, (uint8) 100), 17);
        inst->processBlock (buf, midi);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) ok = ok && std::isfinite (buf.getSample (c, i));
    }
    std::cout << (ok ? "process ok\n" : "FAIL: non-finite\n");
    MemoryBlock mb; inst->getStateInformation (mb); inst->setStateInformation (mb.getData(), (int) mb.getSize());
    std::cout << "state bytes: " << mb.getSize() << "\n";
    if (auto* ed = inst->createEditorIfNeeded())
    {
        std::cout << "editor " << ed->getWidth() << "x" << ed->getHeight() << " resizable " << (int) ed->isResizable() << "\n";
        ed->setSize (944, 616);
        MessageManager::getInstance()->runDispatchLoopUntil (300);
        std::cout << "editor resized to " << ed->getWidth() << "x" << ed->getHeight() << "\n";
        delete ed;
    }
    inst->releaseResources();
    inst = nullptr;
    std::cout << (ok ? "HOST TEST PASSED\n" : "HOST TEST FAILED\n");
    return ok ? 0 : 1;
}
