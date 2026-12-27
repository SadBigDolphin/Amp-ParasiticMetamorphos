#include "Panel.h"
#include <PMArt.h>

namespace pm
{
using namespace juce;

Values Bindings::values() const
{
    Values v{};
    for (int i = 0; i < count; ++i)
        v[i] = state.getRawParameterValue(specs[i].id)->load();
    return v;
}
void Bindings::change(Key key, float value)
{
    auto* p = state.getParameter(specs[key].id);
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1(value));
    p->endChangeGesture();
}

namespace
{
using Rect = Rectangle<int>;
const Colour ivory(0xffe4e3d7), muted(0xffa9aa9f), acid(0xffb5f52d);
const Colour colours[]{acid, Colour(0xfffa513c), Colour(0xff54dcf6)};
const StringArray names{"01   Parasitic Metamorphosis", "02   Anaerobic Slam", "03   Surgical Tremolo"};
Values presetValues(int index)
{
    auto v = defaults();
    v[channel] = (float)index;
    if (index == 1)
    {
        v[gain] = 7;
        v[flesh] = 9;
        v[viscosity] = 8;
        v[tight] = 5;
        v[depth] = 8;
        v[damping] = 5;
        v[rectifier] = 1;
        v[cabType] = 1;
        v[micB] = 2;
    }
    if (index == 2)
    {
        v[gain] = 5.4f;
        v[flesh] = 5;
        v[viscosity] = 3;
        v[teeth] = 8;
        v[tight] = 9;
        v[depth] = 5;
        v[damping] = 9;
        v[cabType] = 3;
        v[dynamicTight] = 1;
        v[gateOn] = 1;
    }
    return v;
}
void text(Graphics& g, Rect r, String s, float height, Colour c = ivory, bool mono = false)
{
    g.setColour(c);
    g.setFont(Font(FontOptions(mono ? "Consolas" : "Arial", height, Font::bold)));
    g.drawFittedText(s, r, Justification::centred, 1, .7f);
}
void glow(Graphics& g, float x, float y, float r, Colour colour)
{
    g.setGradientFill(ColourGradient(colour, x, y, colour.withAlpha(0.f), x + r, y, true));
    g.fillEllipse(x - r, y - r, r * 2, r * 2);
}
void lamp(Graphics& g, int x, int y, Colour c)
{
    glow(g, (float)x, (float)y, 19, c.withAlpha(.6f));
    g.setColour(c);
    g.fillEllipse((float)x - 5, y - 5.f, 10, 10);
    glow(g, x - 1.f, y - 2.f, 4, Colours::white);
}
void pointer(Graphics& g, int x, int y, float size, float normal)
{
    Graphics::ScopedSaveState save(g);
    g.addTransform(AffineTransform::scale(size)
                       .rotated((normal - .5f) * 1.5f * MathConstants<float>::pi)
                       .translated((float)x, (float)y));
    g.setColour(Colours::black);
    g.fillRoundedRectangle(-3.5f, -45, 7, 28, 1);
    g.setColour(ivory);
    g.fillRoundedRectangle(-2, -45, 4, 26, 1);
}
String formatValue(Key id, float value)
{
    const auto& p = specs[id];
    if (p.menu)
        return StringArray::fromTokens(p.menu, "|", "")[(int)value];
    if (p.boolean)
        return value > .5f ? "ON" : "OFF";
    return String(value, p.step < 1 ? 1 : 0) + (String(p.unit).isEmpty() ? String() : " " + String(p.unit));
}
struct Control
{
    Key id;
    Rect area;
    int x = 0, y = 0;
    float scale = 0;
    int item = -1;
    String label;
};
Image asset(const char* bytes, int length)
{
    return ImageCache::getFromMemory(bytes, length);
}
#define PM_IMAGE(name) asset(PMArt::name##_png, PMArt::name##_pngSize)
struct Art
{
    Image frame = PM_IMAGE(frame), amp = PM_IMAGE(amp), dial = PM_IMAGE(dial);
    Image powerSwitch = PM_IMAGE(power), rect = PM_IMAGE(rectifier);
    Image base[5]{PM_IMAGE(grilleI), PM_IMAGE(grilleII), PM_IMAGE(grilleIII), PM_IMAGE(grilleIV),
                  PM_IMAGE(grilleV)};
    Image variants[3][5];

    // Only colour the saturated organic tissue. Keep lettering, screws, bone
    // highlights and all shared ImageCache entries untouched.
    const Image& image(int ch, int s)
    {
        auto& dst = variants[ch][s];
        if (dst.isValid())
            return dst;
        dst = base[s].rescaled(1354, 407, Graphics::highResamplingQuality);
        if (ch == 0)
            return dst;
        Image::BitmapData pixels(dst, Image::BitmapData::readWrite);
        for (int y = 0; y < pixels.height; ++y)
            for (int x = 0; x < pixels.width; ++x)
            {
                auto px = pixels.getPixelColour(x, y);
                float saturation = px.getSaturation();
                if (saturation < .15f)
                    continue;
                float hue = ch == 1 ? .005f : .528f;
                auto tinted = Colour::fromHSV(hue, saturation * (ch == 1 ? .91f : .76f), px.getBrightness(), 1.f);
                pixels.setPixelColour(x, y, px.interpolatedWith(tinted, jmin(1.f, (saturation - .15f) * 2.1f)));
            }
        return dst;
    }
};
#undef PM_IMAGE
} // namespace

struct Panel::View
{
    explicit View(Bindings b) : bind(std::move(b)), v(bind.values()), shape(growth(v)) { layout(); }
    Bindings bind;
    Values v;
    Art art;
    float shape, phase = 0, impact = 0;
    int previousStage = stage(shape);
    float fade = 1;
    int page = 2, fps = 0;
    unsigned restored = 0;
    String ir;
    std::vector<Control> controls;
    std::unique_ptr<FileChooser> chooser;
    RangedAudioParameter* drag = nullptr;
    float start = 0;
    ~View() { finish(); }
    void finish()
    {
        if (drag)
            drag->endChangeGesture();
        drag = nullptr;
    }
    void layout()
    {
        controls.clear();
        controls.push_back({inputTrim, {264, 6, 205, 50}, 441, 31, .366f});
        controls.push_back({outputTrim, {970, 6, 207, 50}, 1149, 31, .366f});
        controls.push_back({bypass, {1223, 14, 129, 35}});
        auto dial = [&](Key id, int x, int y, String label, float scale = 1.f) {
            controls.push_back({id, {x - 74, y - int(71 * scale), 148, int(175 * scale)}, x, y, scale, -1, label});
        };
        auto button = [&](Key id, int x, int y, int w, String label) {
            controls.push_back({id, {x, y, w, 52}, 0, 0, 0, -1, label});
        };
        if (page == 2)
        {
            for (int i = 0; i < 13; ++i)
                dial((Key)i, i < 7 ? 348 + 160 * i : 147 + 160 * (i - 7), i < 7 ? 537 : 735, {},
                     i < 7 ? 1.f : .762f);
            for (int i = 0; i < 3; ++i)
            {
                controls.push_back({channel, {74, 498 + i * 46, 159, 38}, 0, 0, 0, i});
                controls.push_back({power, {1291, 704 + 29 * i, 90, 29}, 0, 0, 0, i});
            }
            for (int i = 0; i < 2; ++i)
                controls.push_back({rectifier, {1125, 706 + 42 * i, 90, 42}, 0, 0, 0, i});
            controls.push_back({rectifier, {1050, 702, 74, 95}});
            controls.push_back({power, {1216, 702, 74, 95}});
        }
        if (page == 0)
        {
            button(gateOn, 104, 566, 204, "GATE");
            dial(threshold, 478, 539, "THRESHOLD");
            dial(attack, 734, 539, "ATTACK");
            dial(hold, 990, 539, "HOLD");
            dial(release, 1246, 539, "RELEASE");
        }
        if (page == 1)
        {
            button(boostOn, 102, 554, 280, "INOCULATOR");
            button(boostType, 102, 726, 280, "MODE");
            dial(drive, 558, 539, "DRIVE");
            dial(tone, 858, 539, "TONE");
            dial(level, 1158, 539, "LEVEL");
            button(dynamicTight, 723, 726, 270, "DYNAMIC TIGHT");
        }
        if (page == 3)
        {
            button(cabMode, 90, 512, 290, "MODE");
            button(cabType, 90, 597, 290, "MODEL");
            button(micA, 451, 520, 180, "MIC A");
            button(micB, 451, 701, 180, "MIC B");
            dial(positionA, 756, 537, "POSITION", .82f);
            dial(distanceA, 970, 537, "DISTANCE", .82f);
            dial(positionB, 756, 721, "POSITION", .82f);
            dial(distanceB, 970, 721, "DISTANCE", .82f);
            dial(blend, 1212, 617, "A    /    B");
        }
        if (page == 4)
        {
            button(eqOn, 107, 570, 227, "POST EQ");
            dial(lowCut, 538, 539, "LOW CUT");
            dial(highCut, 881, 539, "HIGH CUT");
        }
    }
    Control* find(Point<int> pt)
    {
        for (auto& c : controls)
            if (c.area.contains(pt))
                return &c;
        return nullptr;
    }
    void apply(int index)
    {
        auto preset = presetValues(index);
        for (int i = 0; i < count; ++i)
            if (i != oversamplingEnabled && i != quality && std::abs(v[i] - preset[i]) > .0001f)
                bind.change((Key)i, preset[i]);
        bind.display.preset = index;
        v = bind.values();
    }

    void grille(Graphics& g, Colour accent)
    {
        Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(44, 63, 1352, 387);
        float breath = std::sin(phase),
              energy = bind.display.motion == 2 ? 0.f : jlimit(0.f, 1.f, bind.display.sustain.load() * 6);
        auto drawStage = [&](int s) {
            const auto& img = art.image((int)v[channel], s);
            auto paintArt = [&] { g.drawImageAt(img, 43, 53); };
            paintArt();
            if (s < 2)
            {
                glow(g, 720, 256, 82, accent.withAlpha(.095f + energy * .31f + breath * .045f));
                return;
            }
            if (s >= 3)
                // Rotate the claws around the four mechanical joints, keeping the type fixed.
                for (float side : {-1.f, 1.f})
                    for (float row : {-1.f, 1.f})
                    {
                        const float amount =
                            side * row * (.005f * breath + .035f * impact + .002f * (v[gain] - 6));
                        const float jointX = 720 + side * 375, jointY = 256 + row * 138;
                        Graphics::ScopedSaveState leg(g);
                        Path mask;
                        mask.startNewSubPath(jointX, jointY - row * 28);
                        mask.lineTo(720 + side * 633, 256 + row * 69);
                        mask.lineTo(720 + side * 644, 256 + row * 120);
                        mask.lineTo(jointX + side * 30, 256 + row * 188);
                        mask.closeSubPath();
                        g.reduceClipRegion(mask);
                        g.addTransform(AffineTransform::rotation(amount, jointX, jointY));
                        paintArt();
                    }
            {
                Graphics::ScopedSaveState mouth(g);
                Path mask;
                mask.addEllipse(558, 108, 324, 296);
                g.reduceClipRegion(mask);
                const float scale =
                    1 + breath * .005f - impact * .038f + energy * .017f + .006f * (v[guts] - 6.5f);
                g.addTransform(AffineTransform::scale(scale, scale, 720, 256));
                paintArt();
            }
            for (float x : {477.f, 961.f})
                for (float y : {135.f, 375.f})
                {
                    if (s == 2 && x > 720 && y > 256)
                        continue;
                    glow(g, x, y, 73, accent.withAlpha(.06f + .35f * energy + .04f * breath + .10f * impact));
                }
            glow(g, 720, 256, 128, accent.withAlpha(v[viscosity] * .006f + impact * .09f));
            if (s == 4)
            {
                g.setColour(Colour(0xff060403));
                const auto radius = 39.f + (7 - v[teeth]) * 1.75f - impact * 6;
                g.fillEllipse(720 - radius, 256 - radius * .91f, radius * 2, radius * 1.82f);
            }
            for (float x : {594.f, 846.f})
                glow(g, x, 255, 86, (v[channel] == 2 ? accent : Colour(0xff741915)).withAlpha(v[flesh] * .015f));
        };
        const int s = stage(shape);
        if (fade < 1)
        {
            drawStage(previousStage);
            g.beginTransparencyLayer(fade * fade * (3 - 2 * fade));
            drawStage(s);
            g.endTransparencyLayer();
        }
        else
            drawStage(s);
        if (v[channel] > 0)
        {
            glow(g, 720, 256, 380, accent.withAlpha(.05f));
            g.setColour(accent.withAlpha(.25f));
            g.drawRect(46, 65, 1348, 382, 2);
        }
    }
    void paint(Graphics& g)
    {
        auto& display = bind.display;
        int preset = display.preset.load();
        auto accent = colours[(int)v[channel]];
        g.fillAll(Colours::black);
        if (g.clipRegionIntersects({44, 63, 1352, 387}))
            grille(g, accent);
        g.drawImageAt(art.frame, 0, 0);
        bool dirty = false;
        auto saved = presetValues(preset);
        for (int i = 0; i < count; ++i)
            dirty |= i != oversamplingEnabled && i != quality && std::abs(saved[i] - v[i]) > .001f;
        text(g, {542, 11, 325, 41}, names[preset] + (dirty ? " *" : ""), 19);
        auto meter = [&](int x, float sample) {
            float dB = Decibels::gainToDecibels(sample, -60.f);
            for (int i = 0; i < 23; ++i)
                if (dB > -60 + 60.f * i / 23)
                {
                    g.setColour(i == 22 && sample >= 1 ? Colours::red : accent);
                    g.fillRect(x + 3 + i * 6, 36, 4, 6);
                }
        };
        meter(269, display.input);
        meter(977, display.output);
        if (v[bypass] > .5f)
            lamp(g, 1247, 31, Colours::orange);
        g.setColour(accent);
        g.fillRect(page * 288, 828, 288, 3);
        if (page == 2)
        {
            g.drawImageAt(art.amp, 0, 450);
            lamp(g, 97, 517 + 46 * (int)v[channel], accent);
            g.drawImage(art.rect, 1050, 681, 150, 140, 0, 140 * (int)v[rectifier], 150, 140);
            g.drawImage(art.powerSwitch, 1216, 681, 150, 140, 0, 140 * (int)v[power], 150, 140);
        }
        else
        {
            const char* titles[]{"NOISE GATE", "INOCULATOR", "", "CABINET", "POST EQ"};
            if (page != 3)
                text(g, {65, 468, 335, 33}, titles[page], 24);
            if (page == 0)
            {
                text(g, {109, 700, 214, 30}, "GATE OPENING", 15, muted);
                g.setColour(Colours::black);
                g.fillRect(347, 706, 961, 16);
                g.setColour(accent);
                g.fillRect(350, 709, int(955 * display.opening.load()), 10);
                text(g, {339, 741, 960, 38}, "DRY INPUT DETECTION     /     POST POWER AMP ATTENUATION", 15,
                     muted);
            }
            if (page == 1)
                text(g, {531, 686, 650, 28}, "PREAMP LOW FREQUENCY RESPONSE", 15, muted);
            if (page == 3)
            {
                g.setColour(Colour(0xff373835));
                g.fillRoundedRectangle(90, 690, 290, 48, 5);
                text(g, {90, 690, 290, 48}, "LOAD IR...", 18);
                text(g, {78, 748, 318, 30}, ir.isEmpty() ? "No IR loaded" : ir, 16, muted);
                if (v[cabMode] > 0)
                    text(g, {1060, 745, 310, 44},
                         v[cabMode] > 1 ? "CABINET BYPASSED"
                         : ir.isEmpty() ? "BUILT-IN FALLBACK"
                                        : "USER IR ACTIVE",
                         15, accent);
            }
            if (page == 4)
            {
                Rect graph(160, 690, 1120, 85);
                g.setColour(Colour(0xff0d0e0c));
                g.fillRoundedRectangle(graph.toFloat(), 4);
                Path response;
                for (int x = 0; x < 1120; ++x)
                {
                    float hz = 20 * std::pow(1000.f, x / 1119.f);
                    float loss = 10 * std::log10((1 + std::pow(v[lowCut] / hz, 4.f)) *
                                                 (1 + std::pow(hz / v[highCut], 4.f)));
                    float y = 703 + jmin(67.f, loss * 1.6f) * v[eqOn];
                    if (!x)
                        response.startNewSubPath(160, y);
                    else
                        response.lineTo(160.f + x, y);
                }
                g.setColour(accent);
                g.strokePath(response, PathStrokeType(2));
                text(g, {151, 777, 82, 25}, "20 Hz", 15, muted);
                text(g, {1190, 777, 100, 25}, "20 kHz", 15, muted);
                text(g, {1054, 536, 255, 65}, "12 dB / OCT", 20, muted);
            }
        }
        for (auto& c : controls)
        {
            auto id = c.id;
            auto value = v[id];
            if (c.scale > 0)
            {
                bool trim = id == inputTrim || id == outputTrim;
                bool mod = c.scale < .9f;
                if (page != 2 && !trim)
                {
                    int w = roundToInt(148 * c.scale);
                    g.drawImage(art.dial, c.x - w / 2, c.y - w / 2, w, w, 0, 0, 148, 148);
                }
                pointer(g, c.x, c.y, c.scale, bind.state.getParameter(specs[id].id)->convertTo0to1(value));
                if (trim)
                    text(g, {c.x - 111, 9, 84, 21}, formatValue(id, value), 17, ivory, true);
                else
                {
                    text(g, {c.x - 67, c.y + (mod ? 38 : 51), 134, 23}, formatValue(id, value), mod ? 17.f : 20.f,
                         ivory, true);
                    if (c.label.isNotEmpty())
                        text(g, {c.x - 74, c.y + (mod ? 62 : 79), 148, 25}, c.label, 17);
                }
            }
            else if (c.label.isNotEmpty())
            {
                bool on = specs[id].boolean && value > .5f;
                auto rect = c.area.toFloat();
                g.setGradientFill(ColourGradient(Colour(0xff363734), rect.getTopLeft(), Colour(0xff131411),
                                                 rect.getBottomLeft(), false));
                g.fillRoundedRectangle(rect, 5);
                g.setColour(on ? accent : Colour(0xff686961));
                g.drawRoundedRectangle(rect, 5, 1);
                if (specs[id].boolean)
                {
                    if (on)
                        lamp(g, c.area.getX() + 23, c.area.getCentreY(), accent);
                    text(g, c.area, c.label + "    " + formatValue(id, value), 17);
                }
                else
                {
                    text(g, c.area.translated(0, -41), c.label, 15, muted);
                    text(g, c.area, formatValue(id, value) + "   >", 18);
                }
            }
        }
    }
};

Panel::Panel(Bindings b) : view(std::make_unique<View>(std::move(b)))
{
    setOpaque(true);
    setSize(1440, 900);
    timerCallback();
}
Panel::~Panel()
{
    stopTimer();
}
void Panel::selectPage(int page)
{
    view->page = jlimit(0, 4, page);
    view->layout();
    repaint();
}
void Panel::timerCallback()
{
    auto& a = *view;
    auto mode = a.bind.display.motion.load();
    int fps = mode == 0 ? 60 : mode == 1 ? 30 : 15;
    if (fps != a.fps)
    {
        a.fps = fps;
        startTimerHz(fps);
    }
    auto next = a.bind.values();
    float target = growth(next);
    bool changed =
        next != a.v || (mode == 2 && (a.shape != target || a.impact != 0 || a.phase != 0 || a.fade < 1));
    a.v = next;
    auto restored = a.bind.display.restored.load();
    if (mode == 2 || a.restored != restored)
    {
        changed |= a.restored != restored;
        a.restored = restored;
        a.shape = target;
        a.phase = a.impact = 0;
        a.fade = 1;
    }
    else
    {
        a.phase = std::fmod(a.phase + 1.65f / fps, MathConstants<float>::twoPi);
        int old = stage(a.shape);
        a.shape += jlimit(-50.f / fps, 50.f / fps, target - a.shape);
        if (old != stage(a.shape))
        {
            a.previousStage = old;
            a.fade = 0;
        }
        a.fade = jmin(1.f, a.fade + 2.7f / fps);
        a.impact += (a.bind.display.hit.load() - a.impact) * jmin(1.f, 15.f / fps);
    }
    if (a.page == 3)
    {
        auto label = a.bind.irLabel();
        changed |= a.ir != label;
        a.ir = label;
    }
    if (changed || a.page == 0)
        repaint();
    else
    {
        repaint(0, 0, 1440, 63);
        if (mode != 2)
            repaint(43, 63, 1354, 387);
    }
}
void Panel::paint(Graphics& g)
{
    view->paint(g);
}

void Panel::mouseDown(const MouseEvent& event)
{
    auto& a = *view;
    a.finish();
    auto pt = event.getPosition();
    if (pt.y >= 828)
    {
        selectPage(pt.x / 288);
        return;
    }
    Component::SafePointer<Panel> safe(this);
    PopupMenu menu;
    if (pt.y < 63 && pt.x >= 1360)
    {
        menu.addSectionHeader("Oversampling");
        const bool enabled = a.v[oversamplingEnabled] > .5f;
        menu.addItem(6, "Off", true, !enabled);
        for (int i = 0; i < 2; ++i)
            menu.addItem(1 + i, i ? "8x" : "4x", true, enabled && a.v[quality] == i);
        menu.addSectionHeader("Animation");
        for (int i = 0; i < 3; ++i)
            menu.addItem(3 + i, StringArray{"Full", "Eco", "Static"}[i], true, a.bind.display.motion == i);
        menu.addSectionHeader(String("Growth   ") + String(growth(a.v), 1) + "%");
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(
                               {event.getScreenX(), event.getScreenY(), 1, 1}),
                           [safe](int choice) {
                               if (!safe || !choice)
                                   return;
                               if (choice == 6)
                                   safe->view->bind.change(oversamplingEnabled, 0);
                               else if (choice < 3)
                               {
                                   safe->view->bind.change(quality, float(choice - 1));
                                   safe->view->bind.change(oversamplingEnabled, 1);
                               }
                               else
                                   safe->view->bind.display.motion = choice - 3;
                               safe->timerCallback();
                               safe->repaint();
                           });
        return;
    }
    if (Rect(495, 11, 450, 41).contains(pt))
    {
        int preset = a.bind.display.preset;
        if (pt.x < 540 || pt.x > 900)
            a.apply((preset + (pt.x < 540 ? 2 : 1)) % 3);
        else
        {
            for (int i = 0; i < 3; ++i)
                menu.addItem(i + 1, names[i], true, i == preset);
            menu.showMenuAsync(
                PopupMenu::Options().withTargetScreenArea({event.getScreenX(), event.getScreenY(), 1, 1}),
                [safe](int i) {
                    if (safe && i)
                    {
                        safe->view->apply(i - 1);
                        safe->repaint();
                    }
                });
        }
        repaint();
        return;
    }
    if (a.page == 3 && Rect(90, 690, 290, 48).contains(pt))
    {
        a.chooser = std::make_unique<FileChooser>("Load cabinet impulse (max 2 seconds)", File(),
                                                  "*.wav;*.aif;*.aiff;*.flac");
        a.chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                               [safe](const FileChooser& fc) {
                                   if (safe && fc.getResult() != File())
                                       safe->view->bind.load(fc.getResult());
                               });
        return;
    }
    auto* c = a.find(pt);
    if (!c)
        return;
    auto id = c->id;
    const auto& p = specs[id];
    if (c->scale > 0)
    {
        a.drag = a.bind.state.getParameter(p.id);
        a.start = a.drag->getValue();
        a.drag->beginChangeGesture();
    }
    else if (c->item >= 0)
        a.bind.change(id, (float)c->item);
    else if (p.menu && !c->label.isEmpty())
    {
        auto options = StringArray::fromTokens(p.menu, "|", "");
        for (int i = 0; i < options.size(); ++i)
            menu.addItem(i + 1, options[i], true, i == a.v[id]);
        menu.showMenuAsync(PopupMenu::Options().withTargetScreenArea(localAreaToGlobal(c->area)),
                           [safe, id](int item) {
                               if (safe && item)
                                   safe->view->bind.change(id, float(item - 1));
                           });
    }
    else
        a.bind.change(id, a.v[id] >= p.max ? 0.f : a.v[id] + 1.f);
}
void Panel::mouseDrag(const MouseEvent& event)
{
    auto& a = *view;
    if (a.drag)
    {
        float delta = (event.getDistanceFromDragStartX() - event.getDistanceFromDragStartY()) /
                      (event.mods.isShiftDown() ? 1600.f : 200.f);
        a.drag->setValueNotifyingHost(jlimit(0.f, 1.f, a.start + delta));
    }
}
void Panel::mouseUp(const MouseEvent&)
{
    view->finish();
}
void Panel::mouseDoubleClick(const MouseEvent& e)
{
    view->finish();
    if (auto* c = view->find(e.getPosition()); c && c->scale > 0)
        view->bind.change(c->id, specs[c->id].initial);
}
void Panel::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel)
{
    if (auto* c = view->find(e.getPosition()); c && c->scale > 0 && wheel.deltaY != 0)
    {
        auto* p = view->bind.state.getParameter(specs[c->id].id);
        auto change = std::max(.01f, specs[c->id].step / (specs[c->id].max - specs[c->id].min));
        view->bind.change(
            c->id, p->convertFrom0to1(jlimit(0.f, 1.f, p->getValue() + std::copysign(change, wheel.deltaY))));
    }
}
} // namespace pm
