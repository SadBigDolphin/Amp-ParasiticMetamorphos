#pragma once
#include "Parameters.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace pm
{
struct Bindings
{
    juce::AudioProcessorValueTreeState& state;
    Display& display;
    std::function<void(juce::File)> load;
    std::function<juce::String()> irLabel;
    Values values() const;
    void change(Key, float);
};
class Panel final : public juce::Component, private juce::Timer
{
  public:
    explicit Panel(Bindings);
    ~Panel() override;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void selectPage(int);

  private:
    struct View;
    std::unique_ptr<View> view;
    void timerCallback() override;
};
} // namespace pm
