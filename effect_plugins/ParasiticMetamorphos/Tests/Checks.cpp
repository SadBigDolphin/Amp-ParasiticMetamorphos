#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/Processor.h"
#include <iostream>
#include <chrono>

namespace
{
using namespace juce;
using namespace pm;
using Buffer = AudioBuffer<float>;
void check(bool ok, String msg)
{
    if (!ok)
        throw std::runtime_error(msg.toStdString());
}
void manifest(Processor& p, File file)
{
    auto json = JSON::parse(file);
    auto* list = json["parameters"].getArray();
    check(list && list->size() == p.getParameters().size() && list->size() == pm::count, "Count");
    check(json["plugin"].toString() == p.getName() && json["version"].toString() == JucePlugin_VersionString,
          "Identity");
    StringArray names;
    for (int i = 0; i < list->size(); ++i)
    {
        auto q = list->getReference(i);
        auto* param = p.state.getParameter(q["id"].toString());
        auto name = q["name"].toString();
        check(param && param == p.getParameters()[i] && param->getName(128) == name && !names.contains(name, true),
              name);
        names.add(name);
        auto& range = param->getNormalisableRange();
        check(std::abs(param->convertFrom0to1(param->getDefaultValue()) - (float)q["default"]) < .002f,
              name + " default");
        if (auto* f = dynamic_cast<AudioParameterFloat*>(param))
        {
            check(q["type"].toString() == "float" && range.start == (float)q["min"] &&
                      range.end == (float)q["max"] && range.interval == (float)q["step"] &&
                      range.skew == (float)q["skew"] && f->getLabel() == q["unit"].toString(),
                  name + " range");
        }
        else if (auto* c = dynamic_cast<AudioParameterChoice*>(param))
        {
            check(q["type"].toString() == "choice" && c->choices.size() == q["choices"].size(), name + " menu");
            for (int j = 0; j < c->choices.size(); ++j)
                check(c->choices[j] == q["choices"][j].toString() &&
                          std::abs(param->convertTo0to1((float)j) - float(j) / (c->choices.size() - 1)) < 1.e-5f,
                      name + " choice");
        }
        else
            check(q["type"].toString() == "bool" && param->isBoolean(), name + " switch");
        for (float x : {0.f, .25f, .5f, .75f, 1.f})
        {
            auto physical = param->convertFrom0to1(x);
            check(std::abs(param->convertFrom0to1(param->convertTo0to1(physical)) - physical) < .002f,
                  name + " conversion");
        }
    }
    std::cout << names.size() << " parameters matched\n";
}
void saveWav(File file, const Buffer& buffer)
{
    std::unique_ptr<OutputStream> stream = file.createOutputStream();
    check(stream != nullptr, "WAV output");
    stream->setPosition(0);
    WavAudioFormat wav;
    auto writer = wav.createWriterFor(stream, AudioFormatWriterOptions()
                                                  .withSampleRate(48000)
                                                  .withNumChannels(buffer.getNumChannels())
                                                  .withBitsPerSample(24));
    check(writer && writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples()), "WAV write");
}
void picture(Component& c, File path, float scale = 1)
{
    auto image = c.createComponentSnapshot(c.getLocalBounds(), true, scale);
    FileOutputStream out(path);
    out.setPosition(0);
    out.truncate();
    check(PNGImageFormat().writeImageToStream(image, out), "Image");
}
void interfaceChecks(Processor& p, File dir)
{
    p.display.motion = 2;
    auto b = p.bindings();
    Panel panel(b);
    for (int page = 0; page < 5; ++page)
    {
        panel.selectPage(page);
        picture(panel, dir.getChildFile("page" + String(page) + ".png"));
    }
    auto original = b.values();
    check(std::abs(growth(original) - 64.5f) < .001f, "Default shape");
    for (int ch = 0; ch < 3; ++ch)
        for (int n = 0; n <= 5; ++n)
        {
            b.change(channel, float(ch));
            for (auto id : {gain, flesh, viscosity, guts, teeth})
                b.change(id, n * 2.f);
            check(stage(growth(b.values())) == jmin(n, 4), "Morph boundary " + String(n));
            if (n == 5)
                continue;
            Panel reopened(b);
            picture(reopened, dir.getChildFile("shape" + String(ch) + "-" + String(n) + ".png"), .6f);
        }
    for (int i = 0; i < pm::count; ++i)
        b.change((Key)i, original[i]);
    std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
    editor->setSize(864, 540);
    picture(*editor, dir.getChildFile("small.png"));
    editor->setSize(1440, 900);
    picture(*editor, dir.getChildFile("full.png"));
}
Buffer run(Processor& p)
{
    p.reset();
    Buffer audio(2, 4096);
    audio.clear();
    for (int i = 0; i < 700; ++i)
        audio.setSample(0, i, .07f * std::sin(.019f * i));
    MidiBuffer midi;
    p.processBlock(audio, midi);
    check(audio.getMagnitude(1, 0, 4096) == 0 && audio.getMagnitude(0, 0, 4096) > .001f, "Silent or crosstalk");
    return audio;
}
float distance(const Buffer& a, const Buffer& b)
{
    float error = 0;
    for (int i = 0; i < a.getNumSamples(); ++i)
        error = jmax(error, std::abs(a.getSample(0, i) - b.getSample(0, i)));
    return error;
}
void restore(Processor& a, File dir)
{
    a.prepareToPlay(48000, 256);
    auto base = run(a);
    for (int mode = 0; mode <= 2; ++mode)
    {
        a.display.motion = mode;
        std::unique_ptr<AudioProcessorEditor> editor(a.createEditor());
        check(distance(base, run(a)) == 0, "Visual changed audio");
    }
    auto file = dir.getNonexistentChildFile("probe", ".wav");
    Buffer ir(1, 512);
    ir.clear();
    ir.setSample(0, 73, .9f);
    ir.setSample(0, 170, -.6f);
    saveWav(file, ir);
    a.loadIR(file);
    for (int i = 0; i < 500 && a.irLabel() != file.getFileName(); ++i)
        Thread::sleep(10);
    check(a.irLabel() == file.getFileName(), "IR load");
    a.bindings().change(cabMode, 1);
    a.bindings().change(gain, 7.4f);
    auto wet = run(a);
    std::cout << "IR diff " << distance(base, wet) << " early " << wet.getMagnitude(0, 0, 73) << " peak "
              << wet.getMagnitude(0, 4096) << std::endl;
    check(distance(base, wet) > .05f && wet.getMagnitude(0, 0, 73) < .000001f, "IR timing");
    MemoryBlock data;
    a.getStateInformation(data);
    check(file.deleteFile(), "Probe deletion");
    Processor b;
    b.setStateInformation(data.getData(), (int)data.getSize());
    b.prepareToPlay(48000, 64);
    auto av = a.bindings().values(), bv = b.bindings().values();
    for (int i = 0; i < pm::count; ++i)
        check(std::abs(av[i] - bv[i]) < .002f,
              String(specs[i].name) + " recall " + String(av[i]) + " / " + String(bv[i]));
    check(a.irLabel() == b.irLabel(), "IR name " + a.irLabel() + " / " + b.irLabel());
    check(distance(wet, run(b)) < .00001f, "Embedded IR");
    a.bindings().change(gain, 0);
    a.bindings().change(channel, 2);
    a.reset();
    check(distance(wet, run(b)) < .00001f, "Independence");
    auto legacy = b.state.copyState();
    legacy.removeChild(legacy.getChildWithProperty("id", "oversamplingEnabled"), nullptr);
    legacy.removeChild(legacy.getChildWithProperty("id", "gain"), nullptr);
    MemoryBlock old;
    {
        MemoryOutputStream output(old, false);
        legacy.writeToStream(output);
    }
    b.setStateInformation(old.getData(), (int)old.getSize());
    check(b.bindings().values()[oversamplingEnabled] == 1, "Legacy oversampling");
    check(std::abs(b.bindings().values()[gain] - 6) < .001f && b.irLabel().isEmpty(), "Missing defaults");
    std::cout << "IR recall, isolation, visual independence and missing defaults OK\n";
}
void routingChecks()
{
    Display d;
    Engine e;
    e.prepare(48000, 1);
    auto test = [&](Values v) {
        e.reset();
        Buffer block(1, 4096);
        for (int i = 0; i < 4096; ++i)
            block.setSample(0, i, .075f * std::sin(.015f * i) + .018f * std::sin(.31f * i));
        e.process(block, v, d);
        return block;
    };
    auto base = test(defaults());
    auto os = defaults();
    os[quality] = 1;
    check(distance(base, test(os)) == 0, "Off ignores factor");
    os[oversamplingEnabled] = 1;
    auto high = test(os);
    os[quality] = 0;
    check(distance(high, test(os)) > 1.e-5f, "4x and 8x differ");
    for (int i = 0; i < pm::count; ++i)
    {
        if (i == quality || i == cabMode || (i >= threshold && i <= release))
            continue;
        auto settings = defaults();
        settings[i] = settings[i] == specs[i].max ? specs[i].min : specs[i].max;
        check(distance(base, test(settings)) > 1.e-5f, String("No effect: ") + specs[i].name);
    }
    auto v = defaults();
    v[cabMode] = 1;
    check(distance(base, test(v)) < .00001f, "No IR fallback");
    Impulse ir;
    ir.rate = 48000;
    ir.samples.setSize(1, 2048);
    for (int repeat = 0; repeat < 6; ++repeat)
    {
        ir.samples.clear();
        ir.samples.setSample(0, 100 + repeat * 20, 1);
        e.setImpulse(ir);
        Buffer block(1, 64);
        block.clear();
        e.process(block, v, d);
    }
    auto last = test(v);
    check(last.getMagnitude(0, 0, 200) < 1.e-6f && last.getMagnitude(0, 4096) > .001f, "Most recent IR wins");
    v[micB] = 3;
    v[blend] = 100;
    v[cabType] = 3;
    check(distance(last, test(v)) < 1.e-5f, "Mic controls leaked into IR");
    v[cabMode] = 2;
    auto direct = test(v);
    e.setImpulse({});
    check(distance(direct, test(v)) < 1.e-5f, "External cabinet bypass");
    // With a low pick below threshold, the gate must stay shut. Compare
    // attack, hold and release on the same isolated note.
    auto gated = [&](Key parameter, float value) {
        auto cfg = defaults();
        cfg[gateOn] = 1;
        cfg[threshold] = -35;
        cfg[hold] = 0;
        cfg[release] = 5;
        cfg[parameter] = value;
        Buffer signal(1, 8192);
        signal.clear();
        for (int i = 0; i < 8192; ++i)
            signal.setSample(0, i, (i < 800 ? .09f : .002f) * std::sin(.065f * i));
        e.reset();
        e.process(signal, cfg, d);
        return signal;
    };
    auto normal = gated(attack, .5f);
    check(gated(threshold, -15).getMagnitude(0, 8192) == 0, "Gate threshold");
    check(normal.getRMSLevel(0, 0, 500) > gated(attack, 20).getRMSLevel(0, 0, 500), "Gate attack");
    for (auto k : {hold, release})
        check(gated(k, 200).getRMSLevel(0, 5000, 3000) > normal.getRMSLevel(0, 5000, 3000), "Gate timing");
    std::cout << "Control responses, gate, rapid IR changes and routing OK\n";
}
void matrix()
{
    Display d;
    for (int rate : {44100, 48000, 96000})
        for (int n : {64, 256, 1024})
        {
            Engine e;
            e.prepare(rate, 2);
            Buffer audio(2, n);
            auto v = defaults();
            v[pm::bypass] = 1;
            audio.clear();
            audio.setSample(0, 0, 1);
            e.process(audio, v, d);
            check(audio.getMagnitude(0, 0, e.latency()) == 0 && audio.getSample(0, e.latency()) == 1,
                  "Bypass latency");
            e.reset();
            v[pm::bypass] = 0;
            audio.clear();
            e.process(audio, v, d);
            check(audio.getMagnitude(0, n) == 0, "Silence");
            float peak = 0, largest = 0, last = 0;
            for (int k = 0; k < 64; ++k)
            {
                v[channel] = float((k / 4) % 3);
                v[quality] = float((k / 5) % 2);
                v[oversamplingEnabled] = float((k / 13) % 2);
                v[pm::bypass] = float((k / 8) % 2);
                v[power] = float(k % 3);
                v[rectifier] = float(k % 2);
                v[cabType] = float((k / 4) % 4);
                v[cabMode] = float((k / 6) % 3);
                v[gateOn] = v[dynamicTight] = float((k / 3) % 2);
                for (int i = 0; i < n; ++i)
                    audio.setSample(0, i, 1.5f * std::sin((k * n + i) * .013f));
                e.process(audio, v, d);
                check(audio.getMagnitude(1, 0, n) == 0, "Leak");
                for (int i = 0; i < n; ++i)
                {
                    float x = audio.getSample(0, i);
                    check(std::isfinite(x) && std::abs(x) < 4, "Invalid sample");
                    peak = jmax(peak, std::abs(x));
                    largest = jmax(largest, std::abs(x - last));
                    last = x;
                }
            }
            std::cout << rate << " Hz / " << n << " frames, peak " << peak << " max step " << largest
                      << " latency " << e.latency();
            for (int q : {0, 1})
            {
                e.reset();
                v = defaults();
                v[oversamplingEnabled] = 1;
                v[quality] = float(q);
                auto start = std::chrono::steady_clock::now();
                auto frames = (rate / 2 / n + 1) * n;
                for (int k = 0; k < frames; k += n)
                {
                    for (int i = 0; i < n; ++i)
                        audio.setSample(0, i, .18f * std::sin(.01f * (k + i)));
                    audio.copyFrom(1, 0, audio, 0, 0, n);
                    e.process(audio, v, d);
                }
                double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
                std::cout << " " << (q ? 8 : 4) << "x " << 100 * elapsed * rate / frames << "%";
            }
            std::cout << std::endl;
        }
}

// Deterministic pluck-like test signals, not recorded guitar DI.
void probes(File dir)
{
    Buffer source(1, 48000 * 6);
    source.clear();
    Random noise(173);
    for (int i = 0; i < source.getNumSamples(); ++i)
    {
        int section = i / 96000;
        int n = i % 96000;
        int period = section == 0 ? 6000 : section == 1 ? 24000 : 3600;
        if (section == 0 && n < 24000)
            period = 24000;
        float t = (n % period) / 48000.f;
        if (section == 0 && t > .093f)
            continue;
        int frets[]{0, 1, 0, 6, 7, 0, 1, 13};
        float freq = 55 * std::exp2((section == 0 ? 0 : frets[(n / period) % 8]) / 12.f);
        float x = 0;
        for (int h = 1; h <= 14; ++h)
            x += std::sin(6.2831853f * freq * h * t) * std::exp(-t * h * (section == 0 ? 6 : 1.6f)) / h;
        x = x * std::exp(-(section == 0 ? 22 : 3) * t) + .9f * (noise.nextFloat() - .5f) * std::exp(-1200 * t);
        source.setSample(0, i, .115f * x);
    }
    saveWav(dir.getChildFile("probe-input.wav"), source);
    Engine e;
    e.prepare(48000, 1);
    Display d;
    float reference = 0;
    for (int i = 0; i < 4; ++i)
    {
        auto v = defaults();
        if (i == 3)
            v[dynamicTight] = 1;
        else
            v[channel] = float(i);
        e.reset();
        Buffer out(source);
        e.process(out, v, d);
        auto rms = out.getRMSLevel(0, 0, out.getNumSamples());
        if (!i)
            reference = rms;
        check(rms > .001f, "Probe silence");
        auto gainCorrection = reference / rms;
        out.applyGain(gainCorrection);
        check(out.getMagnitude(0, out.getNumSamples()) < 1, "Probe clipping");
        String name = StringArray{"PARASITE", "ANOMALY", "EXCISION", "PARASITE-dynamic"}[i];
        std::cout << name << " RMS correction " << Decibels::gainToDecibels(gainCorrection) << " dB\n";
        saveWav(dir.getChildFile(name + ".wav"), out);
    }
}
} // namespace
int main(int argc, char** argv)
try
{
    ScopedJuceInitialiser_GUI gui;
    check(argc == 3, "Expected manifest and output directory");
    auto cwd = File::getCurrentWorkingDirectory();
    auto dir = cwd.getChildFile(argv[2]);
    check(dir.createDirectory().wasOk(), "Output directory");
    pm::Processor p;
    manifest(p, cwd.getChildFile(argv[1]));
    interfaceChecks(p, dir);
    restore(p, dir);
    routingChecks();
    matrix();
    probes(dir);
    std::cout << "All checks passed" << std::endl;
    return 0;
}
catch (const std::exception& e)
{
    std::cerr << e.what() << std::endl;
    return 1;
}
