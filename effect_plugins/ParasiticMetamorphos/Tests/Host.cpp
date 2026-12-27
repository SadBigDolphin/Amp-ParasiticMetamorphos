#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>
using namespace juce;
int main(int argc, char** argv)
{
    ScopedJuceInitialiser_GUI ui;
    if (argc != 3)
        return 1;
    auto file = [](String path) { return File::getCurrentWorkingDirectory().getChildFile(path); };
    VST3PluginFormat format;
    OwnedArray<PluginDescription> descriptions;
    format.findAllTypesForFile(descriptions, file(argv[1]).getFullPathName());
    if (descriptions.size() != 1 || descriptions[0]->isInstrument)
        return 2;
    auto manifest = JSON::parse(file(argv[2]));
    if (descriptions[0]->name != manifest["plugin"].toString())
        return 3;
    String error;
    auto plugin = format.createInstanceFromDescription(*descriptions[0], 48000, 256, error);
    if (!plugin)
    {
        std::cerr << error;
        return 4;
    }
    auto& params = plugin->getParameters();
    auto* list = manifest["parameters"].getArray();
    std::cout << plugin->getName() << " / " << params.size() << " parameters\n";
    if (!list || params.size() != list->size())
        return 5;
    plugin->prepareToPlay(48000, 256);
    MidiBuffer midi;
    AudioBuffer<float> buffer(2, 256);
    for (int i = 0; i < params.size(); ++i)
    {
        auto* p = params[i];
        if (!p->isAutomatable() || p->getName(100) != list->getReference(i)["name"].toString())
        {
            std::cerr << i << " " << p->getName(100);
            return 6;
        }
        float target = p->getDefaultValue() < .5f ? 1.f : 0.f;
        p->setValueNotifyingHost(target);
        buffer.clear();
        plugin->processBlock(buffer, midi);
        MemoryBlock data;
        plugin->getStateInformation(data);
        p->setValueNotifyingHost(1 - target);
        plugin->setStateInformation(data.getData(), (int)data.getSize());
        if (std::abs(p->getValue() - target) > .001f)
            return 7;
        p->setValueNotifyingHost(p->getDefaultValue());
    }
    float peak = 0;
    for (int k = 0; k < 64; ++k)
    {
        buffer.clear();
        for (int i = 0; i < 256; ++i)
            buffer.setSample(0, i, .1f * std::sin(.013f * (256 * k + i)));
        plugin->processBlock(buffer, midi);
        peak = jmax(peak, buffer.getMagnitude(0, 256));
    }
    std::cout << "VST3 peak " << peak << " latency " << plugin->getLatencySamples() << std::endl;
    plugin->releaseResources();
    return peak > .001f && std::isfinite(peak) ? 0 : 8;
}
