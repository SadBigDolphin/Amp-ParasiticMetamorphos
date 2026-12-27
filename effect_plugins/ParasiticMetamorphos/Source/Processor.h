#pragma once
#include "Panel.h"
#include "Engine.h"

namespace pm
{
class Processor final : public juce::AudioProcessor, private juce::AsyncUpdater
{
  public:
    Processor();
    ~Processor() override;
    juce::AudioProcessorValueTreeState state;
    Display display;
    Bindings bindings();
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter("bypass"); }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return Engine::tailSeconds(); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    void loadIR(juce::File);
    juce::String irLabel();

  private:
    void handleAsyncUpdate() override;
    Engine engine;
    Values read() const;
    std::array<std::atomic<float>*, count> raw{};
    juce::CriticalSection control;
    Impulse impulse;
    juce::String irName, status;
    int generation = 0, ready = -1;
    juce::ThreadPool worker{1};
};
} // namespace pm
