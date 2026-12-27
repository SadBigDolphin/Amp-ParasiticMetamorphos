#include "Processor.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace pm
{
using namespace juce;
using State = AudioProcessorValueTreeState;
static State::ParameterLayout layout()
{
    State::ParameterLayout params;
    for (auto& p : specs)
    {
        ParameterID id{p.id, 1};
        if (p.menu)
            params.add(std::make_unique<AudioParameterChoice>(id, p.name, StringArray::fromTokens(p.menu, "|", ""),
                                                              (int)p.initial));
        else if (p.boolean)
            params.add(std::make_unique<AudioParameterBool>(id, p.name, p.initial != 0));
        else
            params.add(std::make_unique<AudioParameterFloat>(
                id, p.name, NormalisableRange<float>(p.min, p.max, p.step, p.skew), p.initial,
                AudioParameterFloatAttributes().withLabel(p.unit)));
    }
    return params;
}

Processor::Processor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", AudioChannelSet::stereo(), true)
                         .withOutput("Output", AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "ParasiticMetamorphos", layout())
{
    for (int i = 0; i < count; ++i)
        raw[i] = state.getRawParameterValue(specs[i].id);
}
Processor::~Processor()
{
    worker.removeAllJobs(true, -1);
    cancelPendingUpdate();
}
bool Processor::isBusesLayoutSupported(const BusesLayout& l) const
{
    auto main = l.getMainOutputChannelSet();
    return main == l.getMainInputChannelSet() &&
           (main == AudioChannelSet::mono() || main == AudioChannelSet::stereo());
}
Bindings Processor::bindings()
{
    return {state, display, [this](File f) { loadIR(f); }, [this] { return irLabel(); }};
}
Values Processor::read() const
{
    Values v{};
    for (int i = 0; i < count; ++i)
        v[i] = raw[i]->load(std::memory_order_relaxed);
    return v;
}
void Processor::prepareToPlay(double rate, int)
{
    const ScopedLock lock(control);
    engine.prepare(rate, getTotalNumInputChannels());
    if (impulse.samples.getNumSamples())
        engine.setImpulse(impulse);
    setLatencySamples(engine.latency());
}
void Processor::processBlock(AudioBuffer<float>& b, MidiBuffer&)
{
    engine.process(b, read(), display);
}
void Processor::processBlockBypassed(AudioBuffer<float>& b, MidiBuffer&)
{
    auto v = read();
    v[pm::bypass] = 1;
    engine.process(b, v, display);
}

static bool valid(const Impulse& ir)
{
    float peak = 0;
    for (int c = 0; c < ir.samples.getNumChannels(); ++c)
        for (int i = 0; i < ir.samples.getNumSamples(); ++i)
        {
            auto x = std::abs(ir.samples.getSample(c, i));
            if (!std::isfinite(x) || x > 64)
                return false;
            peak = std::max(peak, x);
        }
    return peak > 1.e-8f;
}
static bool allowed(int channels, double rate, int64 length)
{
    return channels >= 1 && channels <= 2 && rate >= 8000 && rate <= 192000 && length > 0 && length <= 2 * rate;
}
String Processor::irLabel()
{
    const ScopedLock lock(control);
    return status.isNotEmpty() ? status : irName;
}
void Processor::loadIR(File file)
{
    const ScopedLock lock(control);
    status = "Loading...";
    ready = -1;
    worker.addJob([this, file, ticket = ++generation] {
        AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<AudioFormatReader> reader(formats.createReaderFor(file));
        Impulse next;
        bool ok = reader && allowed((int)reader->numChannels, reader->sampleRate, reader->lengthInSamples);
        if (ok)
        {
            next.rate = reader->sampleRate;
            next.samples.setSize((int)reader->numChannels, (int)reader->lengthInSamples);
            ok = reader->read(&next.samples, 0, next.samples.getNumSamples(), 0, true, true) && valid(next);
        }
        reader.reset();
        const ScopedLock guard(control);
        if (ticket != generation)
            return;
        if (!ok)
        {
            status = "Invalid IR (mono/stereo, max 2 s)";
            return;
        }
        engine.setImpulse(next);
        impulse = std::move(next);
        irName = file.getFileName();
        status.clear();
        ready = ticket;
        triggerAsyncUpdate();
    });
}
void Processor::handleAsyncUpdate()
{
    {
        const ScopedLock lock(control);
        if (ready != generation)
            return;
    }
    bindings().change(cabMode, 1);
}
void Processor::getStateInformation(MemoryBlock& out)
{
    auto tree = state.copyState();
    tree.setProperty("motion", display.motion.load(), nullptr);
    tree.setProperty("preset", display.preset.load(), nullptr);
    {
        const ScopedLock lock(control);
        if (impulse.samples.getNumSamples())
        {
            MemoryOutputStream bytes;
            auto& samples = impulse.samples;
            bytes.writeInt(samples.getNumChannels());
            bytes.writeDouble(impulse.rate);
            bytes.writeInt(samples.getNumSamples());
            for (int c = 0; c < samples.getNumChannels(); ++c)
                for (int i = 0; i < samples.getNumSamples(); ++i)
                    bytes.writeFloat(samples.getSample(c, i));
            tree.setProperty("ir", bytes.getMemoryBlock(), nullptr);
            tree.setProperty("irName", irName, nullptr);
        }
    }
    MemoryOutputStream stream(out, false);
    tree.writeToStream(stream);
}
void Processor::setStateInformation(const void* data, int size)
{
    if (!data || size <= 0)
        return;
    auto tree = ValueTree::readFromData(data, (size_t)size);
    if (!tree.hasType(state.state.getType()))
        return;
    Impulse next;
    auto bytes = tree.getProperty("ir");
    if (auto* blob = bytes.getBinaryData())
    {
        MemoryInputStream stream(*blob, false);
        int ch = stream.readInt();
        next.rate = stream.readDouble();
        int n = stream.readInt();
        if (!allowed(ch, next.rate, n) || stream.getNumBytesRemaining() != 4LL * ch * n)
            return;
        next.samples.setSize(ch, n);
        for (int c = 0; c < ch; ++c)
            for (int i = 0; i < n; ++i)
                next.samples.setSample(c, i, stream.readFloat());
        if (!valid(next))
            return;
    }
    {
        const ScopedLock lock(control);
        ++generation;
        status.clear();
        irName = tree["irName"].toString();
        if (next.samples.getNumSamples() || impulse.samples.getNumSamples())
            engine.setImpulse(next);
        impulse = std::move(next);
    }
    display.motion.store(jlimit(0, 2, (int)tree.getProperty("motion", 1)));
    display.preset.store(jlimit(0, 2, (int)tree.getProperty("preset", 0)));
    for (auto key : {"ir", "irName", "motion", "preset"})
        tree.removeProperty(key, nullptr);
    for (auto& p : specs)
    {
        auto child = tree.getChildWithProperty("id", p.id);
        if (!child.isValid())
        {
            child = ValueTree("PARAM");
            child.setProperty("id", p.id, nullptr);
            tree.addChild(child, -1, nullptr);
        }
        auto value = (float)child.getProperty("value", &p == &specs[oversamplingEnabled] ? 1.f : p.initial);
        child.setProperty("value", std::isfinite(value) ? jlimit(p.min, p.max, value) : p.initial, nullptr);
    }
    state.replaceState(tree);
    ++display.restored;
}

class Editor final : public AudioProcessorEditor
{
  public:
    explicit Editor(Processor& p) : AudioProcessorEditor(p), panel(p.bindings())
    {
        addAndMakeVisible(panel);
        setResizable(true, true);
        setResizeLimits(864, 540, 2304, 1440);
        getConstrainer()->setFixedAspectRatio(1.6);
        setSize(1152, 720);
    }
    void resized() override
    {
        panel.setTransform(AffineTransform::scale(getWidth() / 1440.f, getHeight() / 900.f));
    }

  private:
    Panel panel;
};
AudioProcessorEditor* Processor::createEditor()
{
    return new Editor(*this);
}
} // namespace pm
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new pm::Processor();
}
