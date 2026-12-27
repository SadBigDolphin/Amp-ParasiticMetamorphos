#include "Engine.h"

namespace pm
{
namespace
{
using Buffer = juce::AudioBuffer<float>;
using Block = juce::dsp::AudioBlock<float>;
constexpr int chunk = 256;
constexpr float pi = juce::MathConstants<float>::pi;
float mix(float a, float b, float t)
{
    return a + (b - a) * t;
}
float weight(float x, int i)
{
    return std::max(0.f, 1.f - std::abs(x - i));
}
float db(float x)
{
    return std::exp2(x / 6.0206f);
}
float sat(float x)
{
    x = std::clamp(x, -3.f, 3.f);
    return x * (27 + x * x) / (27 + 9 * x * x);
}
struct Pole
{
    float z = 0;
    float follow(float x, float a) { return z += a * (x - z); }
    float low(float x, float k) { return follow(x, k / (1 + k)); }
    float high(float x, float k) { return x - low(x, k); }
};

// Topology-preserving state variable filter. Damping is inverse Q.
struct Filter
{
    float a = 0, b = 0, lo = 0, band = 0, hi = 0;
    void run(float x, float hz, float rate, float damp = 1.4142f)
    {
        auto g = std::tan(pi * std::min(.45f, hz / rate));
        hi = (x - (g + damp) * a - b) / (1 + g * (g + damp));
        band = g * hi + a;
        a = 2 * band - a;
        lo = g * band + b;
        b = 2 * lo - b;
    }
};

struct Detector
{
    Pole fast, slow, gate;
    float peak = 0, transient = 0;
    int remaining = 0;
    float tick(float x, float rate, const Values& v)
    {
        const float u = 1000 / rate;
        fast.low(x, u / (x > fast.z ? .45f : 9.f));
        slow.low(x, u / 48);
        transient = std::clamp((fast.z - slow.z) * 9.f, 0.f, 1.f);
        peak = std::max(x, peak * (1 - u / 9));
        if (peak >= db(v[threshold]))
            remaining = 1 + int(v[hold] / u);
        bool open = remaining > 0;
        if (open)
            --remaining;
        return mix(1, gate.low(open ? 1.f : 0.f, u / v[open ? attack : release]), v[gateOn]);
    }
};

struct Stage
{
    Pole boostBass, boostTreble, tightHP, lowMid, inter, pick, dc, bias, roll, bassEQ, topEQ, midHP, midLP, sag,
        air;
    float tick(float x, const Values& v, float k, float hit)
    {
        const float dark = weight(v[channel], 1), precise = weight(v[channel], 2);
        const float sharp = weight(v[boostType], 2), classic = weight(v[boostType], 0);
        float pedal = boostBass.high(x, k * (175 - 96 * classic + 65 * sharp));
        pedal += (pedal - boostTreble.low(pedal, k * 1650)) * (.15f * (v[tone] - 5) + .4f * sharp);
        pedal *= 1.5f + v[drive] * 1.4f;
        pedal = mix(sat(pedal), std::clamp(pedal * 1.45f, -.78f, .78f), sharp);
        x = mix(x, pedal * (.28f + .19f * v[level]) * (1 - .18f * classic), v[boostOn]);

        float body =
            tightHP.high(x, k * (32 + v[tight] * 13 + precise * 56 - dark * 23 + v[dynamicTight] * hit * 110));
        body += v[flesh] * .115f * lowMid.low(body, k * 360);
        body += pick.high(body, k * 2200) * v[teeth] * (.04f + .08f * hit);
        const float driveGain = (.65f + .078f * v[gain] * v[gain]) * (1 + .18f * dark - .14f * precise);
        float initial = sat(body * driveGain);
        float offset = .115f + .22f * bias.low(std::abs(initial),
                                               k * (27 - 1.95f * v[viscosity]) * (1 - .5f * dark + .4f * precise));
        float asym = sat(2.9f * inter.high(initial, k * (95 - 41 * dark + 34 * precise)) + offset) - sat(offset);
        float clipped = sat(roll.low(asym, k * (4900 + 270 * v[teeth])) * (1.6f + .19f * v[teeth]));
        float y = dc.high(clipped, k * 27);
        float low = bassEQ.low(y, k * 215);
        float high = topEQ.high(y, k * 1900);
        float mid = midLP.low(midHP.high(y, k * 360), k * 1220);
        y += low * .112f * (v[bass] - 5) + mid * .153f * (v[middle] - 5) - .21f * mid +
             high * .109f * (v[treble] - 5);
        y += air.high(y, k * 3250) * .12f * (v[presence] - 5);
        float headroom = .72f + .22f * v[power];
        float supply = sag.low(std::abs(y), k * (11 - 8 * v[rectifier]) * (1 + .4f * precise - .3f * dark));
        float powerDrive = (.07f + .26f * v[master]) / (headroom + supply * (.16f + .49f * v[rectifier]));
        return sat(y * powerDrive) * std::sqrt(headroom) * .27f;
    }
};
struct Delay
{
    std::array<float, 512> history{};
    unsigned index = 0;
    float push(float x, int n)
    {
        history[index & 511] = x;
        return history[(index++ - n) & 511];
    }
};
struct Path
{
    using OS = juce::dsp::Oversampling<float>;
    explicit Path(int exponent) : os(2, exponent, OS::filterHalfBandPolyphaseIIR, true, true) {}
    OS os;
    Buffer result;
    Stage stages[2];
    Delay compensation[2];
    int latency = 0;
    bool sleeping = false;
    void prepare()
    {
        os.initProcessing(chunk);
        latency = juce::roundToInt(os.getLatencyInSamples());
        result.setSize(2, chunk);
    }
    void reset()
    {
        os.reset();
        for (auto& s : stages)
            s = {};
        for (auto& d : compensation)
            d = {};
    }
    void run(Block in, float rate, int delay, const Values* curves, const float* hits, bool active)
    {
        if (!active)
        {
            sleeping = true;
            result.clear();
            return;
        }
        if (sleeping)
        {
            reset();
            sleeping = false;
        }
        auto up = os.processSamplesUp(in);
        const auto factor = os.getOversamplingFactor();
        const float k = 2 * pi / (rate * factor);
        for (size_t c = 0; c < up.getNumChannels(); ++c)
        {
            float* data = up.getChannelPointer(c);
            for (size_t i = 0; i < up.getNumSamples(); ++i)
                data[i] = stages[c].tick(data[i], curves[i / factor], k, hits[i / factor]);
        }
        auto out = Block(result).getSubsetChannelBlock(0, in.getNumChannels()).getSubBlock(0, in.getNumSamples());
        os.processSamplesDown(out);
        for (size_t c = 0; c < out.getNumChannels(); ++c)
            for (size_t i = 0; i < out.getNumSamples(); ++i)
            {
                auto& x = out.getChannelPointer(c)[i];
                x = compensation[c].push(x, delay - latency);
            }
    }
};

struct Microphone
{
    Filter colour, trebleLP;
    Pole proximity;
    float run(float x, float model, float radius, float distance, float rate)
    {
        const float d57 = weight(model, 0), d421 = weight(model, 1), ribbon = weight(model, 2);
        colour.run(x, 3100 + 1150 * d57 - 1250 * d421 - 900 * ribbon, rate, .71f);
        x += colour.band * (.18f + .34f * d57 + .12f * d421 - .31f * ribbon) * (1 - .065f * radius);
        x += proximity.low(x, 2 * pi * 295 / rate) * (.18f + .34f * ribbon + .22f * d421 - .05f * distance);
        trebleLP.run(x, 8400 - 2700 * ribbon - 910 * d421 - 290 * radius - 145 * distance, rate);
        return trebleLP.lo;
    }
};
struct Speaker
{
    Filter resonance, growl, cone, box, bite, breakup, roll, eqHP, eqLP;
    Pole low, buildup, dc;
    Microphone a, b;
    float amplify(float x, float rate, const Values& v, float hit)
    {
        const auto slow = weight(v[channel], 1), fast = weight(v[channel], 2);
        auto envelope = buildup.low(std::abs(low.low(x, 2 * pi * 175 / rate)), 25 / rate);
        resonance.run(x, 111 - 13 * slow + 16 * fast, rate,
                      .23f + .095f * v[damping] - .08f * slow + .16f * fast +
                          v[dynamicTight] * (2.3f * envelope + .18f * hit));
        growl.run(x, 288 - 42 * slow + 31 * fast, rate, .65f);
        return dc.high(x + resonance.band * .077f * v[depth] + growl.band * .057f * (v[guts] - 4),
                       2 * pi * 23 / rate);
    }
    float cabinet(float x, float rate, const Values& v)
    {
        const float darker = weight(v[cabType], 1), hybrid = weight(v[cabType], 2),
                    compact = weight(v[cabType], 3);
        cone.run(x, 78 - 12 * hybrid + 24 * compact, rate, .88f + .32f * compact);
        box.run(cone.hi, 152 + 64 * darker - 34 * hybrid, rate, .62f);
        x = cone.hi + box.band * (.21f + .19f * darker + .24f * hybrid - .13f * compact);
        bite.run(x, 750 + 190 * compact, rate, .84f);
        x -= .42f * bite.band;
        breakup.run(x, 2400 + 520 * compact - 340 * darker, rate, .56f);
        roll.run(x + .34f * breakup.band, 5050 - 980 * darker + 250 * hybrid + 480 * compact, rate, 1.6f);
        return mix(a.run(roll.lo, v[micA], v[positionA], v[distanceA], rate),
                   b.run(roll.lo, v[micB], v[positionB], v[distanceB], rate), .01f * v[blend]);
    }
    float post(float x, float rate, const Values& v)
    {
        eqHP.run(x, v[lowCut], rate);
        eqLP.run(eqHP.hi, v[highCut], rate);
        return mix(x, eqLP.lo, v[eqOn]) * db(v[outputTrim]);
    }
};

// The producer constructs a complete convolution off the audio thread. The
// consumer owns current and previous, and returns obsolete objects for deletion.
struct Kernel
{
    Kernel* nextRetired = nullptr;
    std::unique_ptr<juce::dsp::Convolution> conv;
    explicit Kernel(const Impulse& impulse, double rate, int channels)
    {
        if (!impulse.samples.getNumSamples())
            return;
        using C = juce::dsp::Convolution;
        conv = std::make_unique<C>(C::NonUniform{512});
        conv->loadImpulseResponse(Buffer(impulse.samples), impulse.rate, C::Stereo::yes, C::Trim::no,
                                  C::Normalise::yes);
        conv->prepare({rate, chunk, (juce::uint32)channels});
    }
    void run(Block in, Block out, Block fallback)
    {
        if (conv)
            conv->process(juce::dsp::ProcessContextNonReplacing<float>(in, out));
        else
            out.copyFrom(fallback);
    }
};
struct CabinetIR
{
    Kernel *current = nullptr, *previous = nullptr;
    std::atomic<Kernel*> pending{}, retired{};
    Buffer old{2, chunk};
    float fade = 1;
    ~CabinetIR()
    {
        delete current;
        delete previous;
        delete pending.load();
        collect();
    }
    void collect()
    {
        auto* item = retired.exchange(nullptr);
        while (item)
        {
            auto* next = item->nextRetired;
            delete item;
            item = next;
        }
    }
    void publish(Kernel* next)
    {
        delete pending.exchange(next);
        collect();
    }
    void retirePrevious()
    {
        if (!previous)
            return;
        previous->nextRetired = retired.load();
        while (!retired.compare_exchange_weak(previous->nextRetired, previous))
        {
        }
        previous = nullptr;
    }
    void apply(Block in, Block out, Block fallback, float rate, bool first)
    {
        if (!previous)
            if (auto* next = pending.exchange(nullptr))
            {
                previous = current;
                current = next;
                fade = first ? 1.f : 0.f;
            }
        if (current)
            current->run(in, out, fallback);
        else
            out.copyFrom(fallback);
        if (fade < 1)
        {
            auto other =
                Block(old).getSubsetChannelBlock(0, in.getNumChannels()).getSubBlock(0, in.getNumSamples());
            if (previous)
                previous->run(in, other, fallback);
            else
                other.copyFrom(fallback);
            for (size_t i = 0; i < in.getNumSamples(); ++i)
            {
                fade = std::min(1.f, fade + 50 / rate);
                for (size_t c = 0; c < in.getNumChannels(); ++c)
                {
                    float& x = out.getChannelPointer(c)[i];
                    x = mix(other.getChannelPointer(c)[i], x, fade);
                }
            }
        }
        if (fade >= 1)
            retirePrevious();
    }
};
} // namespace

struct Engine::Impl
{
    Path native{0}, standard{2}, ultra{3};
    float rate = 0;
    int channels = 0, delay = 0;
    bool first = true;
    std::array<juce::LinearSmoothedValue<float>, count> ramps;
    juce::LinearSmoothedValue<float> userMix, externalMix;
    float userWeight[chunk]{}, externalWeight[chunk]{};
    Values curves[chunk];
    float hits[chunk]{}, gains[chunk]{};
    Buffer input{2, chunk}, dry{2, chunk}, head{2, chunk}, cab{2, chunk}, custom{2, chunk};
    Detector detect;
    Delay align[2];
    Speaker speaker[2];
    std::unique_ptr<CabinetIR> ir;
    void clear()
    {
        first = true;
        native.reset();
        standard.reset();
        ultra.reset();
        detect = {};
        for (auto& a : align)
            a = {};
        for (auto& s : speaker)
            s = {};
        if (ir)
        {
            ir->fade = 1;
            ir->retirePrevious();
            if (ir->current && ir->current->conv)
                ir->current->conv->reset();
        }
    }
    void render(Buffer& b, const Values& target, Display& display)
    {
        juce::ScopedNoDenormals guard;
        for (int j = 0; j < count; ++j)
        {
            if (first)
                ramps[j].setCurrentAndTargetValue(target[j]);
            else
                ramps[j].setTargetValue(target[j]);
        }
        // Independent weights prevent passing through USER IR when switching
        // directly between the internal cabinet and an external cabinet.
        auto route = [&](auto& control, int mode) {
            float value = target[cabMode] == mode ? 1.f : 0.f;
            if (first)
                control.setCurrentAndTargetValue(value);
            else
                control.setTargetValue(value);
        };
        route(userMix, 1);
        route(externalMix, 2);
        float inPeak = 0, outPeak = 0, maxHit = 0;
        for (int start = 0; start < b.getNumSamples(); start += chunk)
        {
            int n = std::min(chunk, b.getNumSamples() - start);
            auto block = [=, this](Buffer& buf) {
                return Block(buf).getSubsetChannelBlock(0, channels).getSubBlock(0, n);
            };
            for (int i = 0; i < n; ++i)
            {
                auto& v = curves[i];
                for (int j = 0; j < count; ++j)
                    v[j] = ramps[j].getNextValue();
                userWeight[i] = userMix.getNextValue();
                externalWeight[i] = externalMix.getNextValue();
                float loud = 0;
                for (int c = 0; c < channels; ++c)
                {
                    float x = b.getSample(c, start + i);
                    if (!std::isfinite(x))
                        x = 0;
                    dry.setSample(c, i, align[c].push(x, delay));
                    x = std::clamp(x * db(v[inputTrim]), -32.f, 32.f);
                    input.setSample(c, i, x);
                    loud = std::max(loud, std::abs(x));
                }
                gains[i] = detect.tick(loud, rate, v);
                hits[i] = detect.transient;
                maxHit = std::max(maxHit, hits[i]);
                inPeak = std::max(inPeak, loud);
            }
            const bool on = curves[0][oversamplingEnabled] > 0 || curves[n - 1][oversamplingEnabled] > 0;
            const bool off = curves[0][oversamplingEnabled] < 1 || curves[n - 1][oversamplingEnabled] < 1;
            native.run(block(input), rate, delay, curves, hits, off);
            standard.run(block(input), rate, delay, curves, hits,
                         on && (curves[0][quality] < 1 || curves[n - 1][quality] < 1));
            ultra.run(block(input), rate, delay, curves, hits,
                      on && (curves[0][quality] > 0 || curves[n - 1][quality] > 0));
            for (int c = 0; c < channels; ++c)
                for (int i = 0; i < n; ++i)
                {
                    const auto& v = curves[i];
                    auto x = mix(standard.result.getSample(c, i), ultra.result.getSample(c, i), v[quality]);
                    if (off) x = mix(native.result.getSample(c, i), x, v[oversamplingEnabled]);
                    x = speaker[c].amplify(x, rate, v, hits[i]) * gains[i];
                    head.setSample(c, i, x);
                    cab.setSample(c, i, speaker[c].cabinet(x, rate, v));
                }
            ir->apply(block(head), block(custom), block(cab), rate, first);
            for (int c = 0; c < channels; ++c)
                for (int i = 0; i < n; ++i)
                {
                    const auto& v = curves[i];
                    auto x = cab.getSample(c, i) * (1 - userWeight[i] - externalWeight[i]) +
                             custom.getSample(c, i) * userWeight[i] + head.getSample(c, i) * externalWeight[i];
                    x = speaker[c].post(x, rate, v);
                    float y = v[bypass] >= 1 ? dry.getSample(c, i) : mix(x, dry.getSample(c, i), v[bypass]);
                    b.setSample(c, start + i, y);
                    outPeak = std::max(outPeak, std::abs(y));
                }
            first = false;
        }
        auto decay = std::exp(-14.f * b.getNumSamples() / rate);
        auto peak = [decay](std::atomic<float>& p, float x) { p.store(std::max(x, p.load() * decay)); };
        peak(display.input, inPeak);
        peak(display.output, outPeak);
        peak(display.hit, maxHit);
        display.sustain.store(detect.slow.z);
        display.opening.store(detect.gate.z);
    }
};

Engine::Engine() : impl(std::make_unique<Impl>()) {}
Engine::~Engine() = default;
int Engine::latency() const
{
    return impl->delay;
}
void Engine::prepare(double rate, int channels)
{
    auto& m = *impl;
    m.rate = (float)rate;
    m.channels = channels;
    m.native.prepare();
    m.standard.prepare();
    m.ultra.prepare();
    m.delay = std::max(m.standard.latency, m.ultra.latency);
    m.ir = std::make_unique<CabinetIR>();
    m.userMix.reset(rate, .018);
    m.externalMix.reset(rate, .018);
    for (auto& ramp : m.ramps)
        ramp.reset(rate, .018);
    m.clear();
}
void Engine::process(Buffer& b, const Values& v, Display& display)
{
    if (impl->ir && b.getNumChannels() == impl->channels && b.getNumSamples() > 0)
        impl->render(b, v, display);
}
void Engine::reset()
{
    impl->clear();
}
void Engine::setImpulse(const Impulse& impulse)
{
    if (impl->ir)
        impl->ir->publish(new Kernel(impulse, impl->rate, impl->channels));
}
} // namespace pm
