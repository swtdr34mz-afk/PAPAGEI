/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
/* The editor without a window. PapageiShot out.png [scale] [program]: its picture (PAPAGEI_PLAY: a key
 * held). PAPAGEI_STANDARDTEST=1: the measurable part of the plugin standard on the real plugin (run with a
 * fresh HOME; exit 1 on a failure). */
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "SwtdWelcome.h"
#include "WindowSize.h"
#include "ui/Parts.h"
#include <cstdlib>
using namespace pap;

static int bad = 0;
static void ok(bool good, const juce::String &what) { std::printf("%s  %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); if (!good) bad++; }
static float run(PapageiProcessor &p, int blocks, juce::MidiBuffer first = {})
{
    juce::AudioBuffer<float> b(2, 512);
    float pk = 0;
    for (int i = 0; i < blocks; i++) { juce::MidiBuffer m; if (i == 0) m = first; p.processBlock(b, m); pk = juce::jmax(pk, b.getMagnitude(0, 512)); }
    return pk;
}
static std::unique_ptr<PapageiProcessor> make()
{
    auto p = std::make_unique<PapageiProcessor>();
    p->setPlayConfigDetails(0, 2, 48000.0, 512);
    p->prepareToPlay(48000.0, 512);
    run(*p, 4);
    return p;
}
static juce::MidiBuffer note(int n, bool on) { juce::MidiBuffer m; m.addEvent(on ? juce::MidiMessage::noteOn(1, n, (juce::uint8)100) : juce::MidiMessage::noteOff(1, n), 0); return m; }
static juce::MouseEvent mouse(juce::Component &c, juce::Point<float> at, juce::Point<float> from, int buttons, bool moved)
{
    const auto t = juce::Time::getCurrentTime();
    return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys(buttons), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, t, from, t, 1, moved);
}
static void collect(juce::Component &c, std::vector<juce::Component *> &out)
{
    for (auto *k : c.getChildren()) { if (dynamic_cast<PapageiPanel::Live *>(k) != nullptr) out.push_back(k); collect(*k, out); }
}

static int standardTest()
{
    auto p = make();
    {
        juce::StringArray d;
        for (int i = 0; i < NPARAM; i++) if (p->value(i) != PARAMS[i].def || FACTORY[0].p[i] != PARAMS[i].def) d.add(PARAMS[i].id);
        ok(d.isEmpty(), "just opened = every default = INIT PATCH " + d.joinIntoString(" "));
        ok(!p->edited(), "just opened: not marked as edited");
        for (int i = 0; i < NFACTORY; i++) { p->setCurrentProgram(i); run(*p, 3); ok(run(*p, 60) < 1e-6f && !p->edited(), juce::String("silent when chosen: ") + FACTORY[i].name); }
        p->setCurrentProgram(0);
    }
    {
        run(*p, 400);
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        run(*p, 2000);
        const double pc = (juce::Time::getMillisecondCounterHiRes() - t0) / (2000.0 * 512.0 / 48.0) * 100.0;
        ok(pc < 3.0, "nothing played: " + juce::String(pc, 2) + " % of a core");
        ok(run(*p, 40, note(48, true)) > 0.05f, "a note sounds");
        run(*p, 1, note(48, false));
        run(*p, 900);
        ok(run(*p, 40) < 1e-4f, "and ends");
    }
    {   /* everything comes back with the project, and as a program of one's own */
        juce::Random r(7);
        for (int i = 0; i < NPARAM; i++) p->setValue(i, PARAMS[i].lo + r.nextInt(PARAMS[i].hi - PARAMS[i].lo + 1));
        run(*p, 3);
        juce::MemoryBlock mb;
        p->getStateInformation(mb);
        auto q = make();
        q->setStateInformation(mb.getData(), (int)mb.getSize());
        run(*q, 4);
        const Program a = p->currentProgram(), b = q->currentProgram();
        ok(std::memcmp(a.p, b.p, sizeof a.p) == 0, "every control comes back with the project");
        ok(p->writeProgram("Standard Test") >= 0, "a program is written");
        const Program w = p->currentProgram();
        p->setCurrentProgram(0);
        for (int i = 0; i < p->programCount(); i++) if (p->getProgramName(i) == "Standard Test") p->setCurrentProgram(i);
        const Program v = p->currentProgram();
        ok(std::memcmp(w.p, v.p, sizeof w.p) == 0, "and read back the same");
    }
    {   /* the window */
        const double W = PapageiPanel::W, H = PapageiPanel::H;
        auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
        if (auto *s = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) area = s->userArea;
        auto open = [](PapageiProcessor &x) { return std::unique_ptr<juce::AudioProcessorEditor>(x.createEditor()); };
        winsize::file("PAPAGEI").deleteFile();
        auto f = make();
        auto ed = open(*f);
        ok(ed->getWidth() <= W + 1 && ed->getHeight() <= area.getHeight() * 0.72 && ed->getWidth() <= area.getWidth() * 0.72, "first window " + juce::String(ed->getWidth()) + " x " + juce::String(ed->getHeight()));
        const int w2 = (int)(W * 0.5);
        ed->setSize(w2, (int)std::lround(H * 0.5));
        ed.reset();
        ed = open(*f);
        ok(std::abs(ed->getWidth() - w2) <= 2, "size kept after closing");
        ed.reset();
        auto n = make();
        ed = open(*n);
        ok(std::abs(ed->getWidth() - w2) <= 2, "size kept for a new instance");
        ed.reset();
        n->uiScale = 3.9f;
        n->uiScaleSet = true;
        ed = open(*n);
        ok(ed->getWidth() <= area.getWidth() && ed->getHeight() <= area.getHeight(), "a huge kept size fits the screen");
    }
    /* the hands, in each view: a right click moves nothing, a drag moves its knob, one gesture from press to release */
    welcome::seen("PAPAGEI");
    for (int view = 0; view < 1; view++) {
        auto q = make();
        std::unique_ptr<juce::AudioProcessorEditor> ed(q->createEditor());
        struct Count : juce::AudioProcessorParameter::Listener {
            int begun = 0, ended = 0;
            void parameterValueChanged(int, float) override {}
            void parameterGestureChanged(int, bool b) override { ++(b ? begun : ended); }
        } count;
        for (auto *x : q->getParameters()) x->addListener(&count);
        std::vector<juce::Component *> all, vis;
        collect(*ed, all);
        for (auto *c : all) if (c->isVisible()) vis.push_back(c);
        auto values = [&] { std::vector<float> v; for (auto *x : q->getParameters()) v.push_back(x->getValue()); return v; };
        const auto before = values();
        if (std::getenv("PAPAGEI_NOMENU") == nullptr)
            for (auto *c : vis) {
                const auto mid = c->getLocalBounds().getCentre().toFloat();
                c->mouseDown(mouse(*c, mid, mid, juce::ModifierKeys::rightButtonModifier, false));
                c->mouseDrag(mouse(*c, mid.translated(0, -60), mid, juce::ModifierKeys::rightButtonModifier, true));
                c->mouseUp(mouse(*c, mid.translated(0, -60), mid, juce::ModifierKeys::rightButtonModifier, true));
                juce::PopupMenu::dismissAllActiveMenus();
            }
        ok(values() == before, "view " + juce::String(view) + ": " + juce::String((int)vis.size()) + " parts, a right click moves nothing");
        int knobs = 0, moved = 0;
        for (auto *c : vis) {
            if (!juce::String(typeid(*c).name()).contains("Knob")) continue;
            knobs++;
            const auto a = values();
            const auto mid = c->getLocalBounds().getCentre().toFloat();
            for (int dir : {-60, 60}) {
                c->mouseDown(mouse(*c, mid, mid, juce::ModifierKeys::leftButtonModifier, false));
                c->mouseDrag(mouse(*c, mid.translated(0, (float)dir), mid, juce::ModifierKeys::leftButtonModifier, true));
                c->mouseUp(mouse(*c, mid.translated(0, (float)dir), mid, juce::ModifierKeys::leftButtonModifier, true));
                if (values() != a) break;
            }
            if (values() != a) moved++;
        }
        ok(moved == knobs, "view " + juce::String(view) + ": " + juce::String(moved) + " of " + juce::String(knobs) + " knobs turn");
        ok(count.begun == count.ended && count.begun > 0, "view " + juce::String(view) + ": " + juce::String(count.begun) + " gestures begun, " + juce::String(count.ended) + " ended");
        for (auto *x : q->getParameters()) x->removeListener(&count);
        ed.reset();
    }
    {   /* no part lies on another; every part inside the panel */
        auto q = make();
        for (int view = 0; view < 1; view++) {
                std::unique_ptr<juce::AudioProcessorEditor> ed(q->createEditor());
            std::vector<juce::Component *> all, vis;
            collect(*ed, all);
            for (auto *c : all) if (c->isVisible()) vis.push_back(c);
            auto core = [](juce::Component *c) {
                auto r = c->getBounds();
                const juce::String t(typeid(*c).name());
                return t.contains("Knob") ? r.reduced((int)(r.getWidth() * 0.16f)) : t.contains("Lamp") ? r.reduced(9) : t.contains("Head") ? r.reduced(4) : t.contains("Switch") ? r.reduced(5, 4) : r;
            };
            juce::StringArray hits;
            for (size_t i = 0; i < vis.size(); i++) {
                if (!juce::Rectangle<int>(0, 0, PapageiPanel::W, PapageiPanel::H).contains(core(vis[i]))) hits.add("outside " + core(vis[i]).toString());
                for (size_t k = i + 1; k < vis.size(); k++) if (core(vis[i]).intersects(core(vis[k]))) hits.add(core(vis[i]).toString() + " / " + core(vis[k]).toString());
            }
            ok(hits.isEmpty(), "view " + juce::String(view) + ": no part on another " + hits.joinIntoString("; "));
        }
    }
    {   /* opened and closed again and again, the audio running on */
        auto q = make();
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 12; i++) { std::unique_ptr<juce::AudioProcessorEditor> ed(q->createEditor()); run(*q, 3, note(48 + i, i % 2 == 0)); }
        ok(true, "twelve windows opened and closed: " + juce::String((juce::Time::getMillisecondCounterHiRes() - t0) / 12.0, 0) + " ms each");
    }
    {   /* the light wanders through its colours: held, then drifting, round and round, and cheap to paint */
        int still = 0; float jump = 0.0f; bool grey = false;
        for (int i = 0; i < 540; i++) {
            const auto c = parts::glowAt(i / 30.0), d = parts::glowAt((i + 1) / 30.0);
            still += c == d;
            jump = juce::jmax(jump, std::abs(c.getFloatRed() - d.getFloatRed()), std::abs(c.getFloatGreen() - d.getFloatGreen()), std::abs(c.getFloatBlue() - d.getFloatBlue()));
            grey = grey || c.getSaturation() < 0.45f;
        }
        ok(parts::glowAt(0.0) == parts::glowAt(parts::GLOW_ROUND) && still > 400 && jump < 0.15f && !grey, "the light's colours: held " + juce::String(still) + "/540, largest step " + juce::String(jump, 3));
        auto q = make();
        std::unique_ptr<juce::AudioProcessorEditor> ed(q->createEditor());
        ed->setSize(PapageiPanel::W, PapageiPanel::H);
        std::vector<juce::Component *> all;
        collect(*ed, all);
        for (auto *c : all) if (c->getWidth() > 90 && c->getHeight() > 340 && c->getWidth() < 200) {
            const auto r = ed->getLocalArea(c, c->getLocalBounds());
            ed->createComponentSnapshot(r, true, 1.0f);
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < 20; i++) ed->createComponentSnapshot(r, true, 1.0f);
            const double ms = (juce::Time::getMillisecondCounterHiRes() - t0) / 20.0;
            ok(ms < 25.0, "painting the bird: " + juce::String(ms, 1) + " ms");
            std::printf("bird %.1f ms, held %d/540, step %.3f\n", ms, still, jump);
        }
    }
    std::printf(bad ? "%d FAILED\n" : "the plugin standard: all passed\n", bad);
    return bad ? 1 : 0;
}

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (std::getenv("PAPAGEI_STANDARDTEST")) return standardTest();
    const juce::String out = argc > 1 ? argv[1] : "shot.png";
    const float scale = argc > 2 ? (float)std::atof(argv[2]) : 1.0f;
    auto p = make();
    p->setCurrentProgram(argc > 3 ? std::atoi(argv[3]) : 0);
    welcome::seen("PAPAGEI");
    if (std::getenv("PAPAGEI_PLAY")) run(*p, 30, note(48, true));
    if (auto *c = std::getenv("PAPAGEI_GLOW")) parts::GLOW = juce::Colour::fromString(c);
    p->uiScale = 0.7f;
    p->uiScaleSet = true;
    std::unique_ptr<juce::AudioProcessorEditor> ed(p->createEditor());
    ed->setSize(PapageiPanel::W, PapageiPanel::H);
    std::vector<juce::Component *> all;
    collect(*ed, all);
    for (auto *c : all) for (int q = 0; q < 12; q++) dynamic_cast<PapageiPanel::Live *>(c)->poll();
    if (auto *n = std::getenv("PAPAGEI_FILM")) {                            /* one round of the light, n pictures: out-000.png ... */
        const int N = std::atoi(n);
        for (int i = 0; i < N; i++) {
            parts::GLOW = parts::glowAt(parts::GLOW_ROUND * i / N);
            for (auto *c : all) dynamic_cast<PapageiPanel::Live *>(c)->poll();
            auto im = ed->createComponentSnapshot(ed->getLocalBounds(), true, scale);
            juce::File fi = juce::File::getCurrentWorkingDirectory().getChildFile(out + "-" + juce::String(i).paddedLeft('0', 3) + ".png");
            fi.deleteFile();
            juce::FileOutputStream o(fi);
            juce::PNGImageFormat().writeImageToStream(im, o);
        }
        return 0;
    }
    auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, scale);
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
    f.deleteFile();
    juce::FileOutputStream os(f);
    juce::PNGImageFormat().writeImageToStream(img, os);
    std::printf("wrote %s (%d x %d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
    return 0;
}
