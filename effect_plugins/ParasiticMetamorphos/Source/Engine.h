#pragma once
#include "Parameters.h"
#include <juce_dsp/juce_dsp.h>

namespace pm
{
struct Impulse
{
    juce::AudioBuffer<float> samples;
    double rate = 0;
};

class Engine
{
  public:
    Engine();
    ~Engine();
    void prepare(double sampleRate, int channels);
    void reset();
    void process(juce::AudioBuffer<float>&, const Values&, Display&);
    int latency() const;
    static constexpr double tailSeconds() { return 2.5; }
    // Control thread only. Serialise with prepare, never with process.
    void setImpulse(const Impulse&);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace pm
