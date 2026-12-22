/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "PatchFolderIO.h"
#include "WindowSize.h"
#include "ui/Parts.h"
#include "ui/Toggle.h"

using namespace rvui;
using namespace pap;
using Panel = PapageiPanel;
using Proc = PapageiProcessor;
using juce::Colour;
using Rect = juce::Rectangle<float>;
using Pt = juce::Point<float>;
using juce::Justification;
using parts::GLOW;
using parts::PRINT;

namespace
{
constexpr float PI_ = 3.14159265f, TOP = 50.0f, SWEEP = 150.0f * PI_ / 180.0f;
/* the modules: twelve of one width; the rows their controls stand in */
constexpr float X0 = 44.0f, CW = 119.33f, Y0 = 62.0f, Y1 = 674.0f, KD = 46.0f;
constexpr float ROW[5] = {167.0f, 267.5f, 369.0f, 488.0f, 599.0f};
constexpr float cx(int col) { return X0 + CW * ((float)col + 0.5f); }
double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
const Colour STEEL(0xffd6d9da), RED(0xffd8503a), YELLOW(0xffdfae3c), BLUE(0xff4a8fc4), PLUME(0xff5fae62);

juce::String text(Proc &P, int p)
{
    int16_t all[NPARAM] = {};
    for (int i : {P_MSYNC, P_O2OCT}) all[i] = (int16_t)P.value(i);
    char t[40];
    paramText(p, P.value(p), t, sizeof t, all);
    return juce::String(t).replace("+-", juce::String::fromUTF8("\xc2\xb1"));
}
juce::String nameOf(int p) { return juce::String(PARAMS[p].name).toUpperCase(); }
bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    if (!e.mods.isPopupMenu()) return false;
    if (p != nullptr) swtd::MidiLearn::showMenuFor(c, p);
    return true;
}
/* a print on the panel, fitted into its room, never over it */
thread_local std::vector<Rect> *printedAt = nullptr;                          /* (while the panel is painted: where its print is - dust keeps off it) */
void print(juce::Graphics &g, const juce::String &t, float x, float y, float size, float room = 108.0f, float alpha = 1.0f, bool bold = false)
{
    auto f = font(bold ? Face::title : Face::label, size);
    g.setColour(PRINT.withAlpha(alpha));
    g.setFont(f);
    g.drawFittedText(t, Rect(room, size * 1.5f).withCentre({x, y}).toNearestInt(), Justification::centred, 1, 0.78f);
    if (printedAt) printedAt->push_back(Rect(juce::jmin(room, textWidth(f, t)) + 2.0f, size * 1.2f).withCentre({x, y}));
}
void line(juce::Graphics &g, Pt a, Pt b, float w = 1.1f, float alpha = 0.75f)
{
    g.setColour(PRINT.withAlpha(alpha));
    g.drawLine({a, b}, w);
    if (printedAt) printedAt->push_back(Rect(a, b).expanded(1.0f));
}
void box(juce::Graphics &g, Rect r, float rad, float w)
{
    g.setColour(PRINT.withAlpha(0.72f));
    g.drawRoundedRectangle(r, rad, w);
    if (printedAt) for (auto &l : {r.withHeight(1.0f), r.withTop(r.getBottom() - 1.0f), r.withWidth(1.0f), r.withLeft(r.getRight() - 1.0f)}) printedAt->push_back(l);
}
Pt polar(Pt c, float a, float r) { return {c.x + std::sin(a) * r, c.y - std::cos(a) * r}; }
/* where a source switch's pointer stands: across the bottom, from the lower left to the lower right */
float srcAngle(float v) { return -(130.0f + v * 33.33f) * PI_ / 180.0f; }
float octAngle(float v) { return (-64.0f + v * 32.0f) * PI_ / 180.0f; }

/* ------------------------------------------------------------------------------- a knob --- */
class Knob : public juce::Component, public Panel::Live
{
public:
    enum Way { DIAL, SOURCE, OCTAVE };
    Knob(Panel &pn, juce::RangedAudioParameter *param, int index, float diameter, Colour cap, juce::uint32 s, Way w = DIAL)
        : panel(pn), q(param), idx(index), d(diameter), metal(cap), seed(s), way(w) {}
    static Rect boundsAt(float x, float y, float d) { return Rect(d * 1.6f, d * 1.6f).withCentre({x, y}); }
    bool hitTest(int x, int y) override { return Pt((float)x, (float)y).getDistanceFrom(getLocalBounds().toFloat().getCentre()) <= d * 0.56f; }
    float angle() const
    {
        const float v = q->getValue();
        return way == SOURCE ? srcAngle(v * 3.0f) : way == OCTAVE ? octAngle(v * 4.0f) : -SWEEP + 2.0f * SWEEP * v;
    }
    void paint(juce::Graphics &g) override
    {
        const float sc = juce::jlimit(1.0f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor()), a = angle();
        if (!img.isValid() || std::abs(a - shownA) > 1e-4f || std::abs(sc - shownS) > 0.01f) {
            img = parts::knob(d, metal, a - PI_ * 0.5f, seed, sc);
            shownA = a;
            shownS = sc;
        }
        g.drawImage(img, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    }
    void poll() override { const float v = q->getValue(); if (std::abs(v - polled) > 1e-5f) { polled = v; repaint(); } }
    void mouseDown(const juce::MouseEvent &e) override
    {
        right = e.mods.isPopupMenu();
        if (hostMenu(*this, e, q)) return;
        startY = e.position.y;
        startT = q->getValue();
        moved = false;
        swtd::gestureBegin(q);
        if (idx >= 0) panel.touch(idx);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (right) return;
        const float dy = startY - e.position.y;
        if (std::abs(dy) > 3.0f) moved = true;
        send(startT + dy / (way == DIAL ? 240.0f : 110.0f) * (e.mods.isShiftDown() ? 0.2f : 1.0f));
        if (idx >= 0) panel.touch(idx);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (!right) {
            /* (a switch: a click goes to the position it is on, on the knob itself one further) */
            if (!moved && way != DIAL) {
                const int n = q->getNumSteps(), v = (int)std::lround(q->getValue() * (float)(n - 1));
                send((float)((v + 1) % n) / (float)(n - 1));
            }
            swtd::gestureEnd(q);
        }
        right = false;
    }
    void mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &w) override
    {
        const int n = swtd::wheelSteps(this, w);
        if (!n) return;
        const int steps = q->getNumSteps();
        const float unit = way == DIAL && (steps > 200 || steps < 2) ? (e.mods.isShiftDown() ? 0.002f : 0.01f) : 1.0f / (float)juce::jmax(1, juce::jmin(steps, 101) - 1);
        swtd::gestureTouch(this, q);
        send(q->getValue() + (float)n * unit);
        if (idx >= 0) panel.touch(idx);
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu() || way != DIAL) return;
        swtd::gestureBegin(q);
        q->setValueNotifyingHost(q->getDefaultValue());
        swtd::gestureEnd(q);
    }
    swtd::Found tip() const { swtd::Found f; f.param = q; f.label = idx >= 0 ? juce::String(tipName(idx)) : label; return f; }
    juce::String label;

private:
    void send(float t)
    {
        const float v = q->convertTo0to1(q->convertFrom0to1(juce::jlimit(0.0f, 1.0f, t)));
        if (v != q->getValue()) q->setValueNotifyingHost(v);
    }
    Panel &panel;
    juce::RangedAudioParameter *q;
    const int idx;
    const float d;
    const Colour metal;
    const juce::uint32 seed;
    const Way way;
    juce::Image img;
    bool right = false, moved = false;
    float shownA = 99.0f, shownS = 0.0f, polled = -1.0f, startY = 0.0f, startT = 0.0f;
};

/* ----------------------------------------------------------------------------- a toggle --- */
/* up (or to the right) is on */
class Switch : public juce::Component, public Panel::Live
{
public:
    Switch(Panel &pn, juce::RangedAudioParameter *param, int index, bool across, juce::uint32 s) : panel(pn), q(param), idx(index), flat(across), seed(s) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    static Rect boundsAt(float x, float y) { return Rect(44, 52).withCentre({x, y}); }
    bool hitTest(int x, int y) override { return Pt((float)x, (float)y).getDistanceFrom(getLocalBounds().toFloat().getCentre()) <= 19.0f; }
    void paint(juce::Graphics &g) override
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        toggle::toggleMount(g, c, 9.2f, seed);
        const float w = (float)(seed % 7u) * 0.02f - 0.06f, s = on ? 1.0f : -1.0f;      /* (none leans quite like the next) */
        toggle::toggleBat(g, c, flat ? Pt(0.92f * s, w - 0.10f) : Pt(w, -0.92f * s), 17.5f, seed);
    }
    void poll() override { const bool v = q->getValue() > 0.5f; if (v != on) { on = v; repaint(); } }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, q)) return;
        swtd::gestureBegin(q);
        q->setValueNotifyingHost(q->getValue() > 0.5f ? 0.0f : 1.0f);
        swtd::gestureEnd(q);
        if (idx >= 0) panel.touch(idx);
    }
    swtd::Found tip() const { swtd::Found f; f.param = q; f.label = idx >= 0 ? juce::String(tipName(idx)) : label; return f; }
    juce::String label;

private:
    Panel &panel;
    juce::RangedAudioParameter *q;
    const int idx;
    const bool flat;
    const juce::uint32 seed;
    bool on = false;
};

/* ------------------------------------------------------------------------------- a lamp --- */
class Lamp : public juce::Component, public Panel::Live
{
public:
    explicit Lamp(std::function<float()> f) : level(std::move(f)) { setInterceptsMouseClicks(false, false); }
    static Rect boundsAt(float x, float y) { return Rect(38, 38).withCentre({x, y}); }
    void paint(juce::Graphics &g) override { parts::lamp(g, getLocalBounds().toFloat().getCentre(), 5.4f, shown); }
    void poll() override
    {
        const float v = juce::jlimit(0.0f, 1.0f, level()), to = shown + (v - shown) * (v > shown ? 0.8f : 0.4f);
        if (std::abs(to - shown) > 0.012f) { shown = to; repaint(); }
        else if (shown != v && std::abs(v - shown) < 0.05f) { shown = v; repaint(); }
    }

private:
    std::function<float()> level;
    float shown = 0.0f;
};

/* ------------------------------------------------------------- the top edge's buttons --- */
class TopKey : public juce::Component, public Panel::Live
{
public:
    TopKey(juce::String t, std::function<void()> f, std::function<bool()> l = {}) : name(std::move(t)), click(std::move(f)), lit(std::move(l)) { setRepaintsOnMouseActivity(true); }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.5f);
        g.setColour(on ? Colour(0xff2a1710) : Colour(0xff141a17));
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(on ? GLOW.withAlpha(0.85f) : juce::Colours::white.withAlpha(isMouseOver() ? 0.40f : 0.20f));
        g.drawRoundedRectangle(r, 4.0f, on ? 1.4f : 1.0f);
        g.setColour(on ? GLOW.interpolatedWith(juce::Colours::white, 0.4f) : PRINT.withAlpha(0.9f));
        g.setFont(font(Face::title, 15.0f));
        g.drawFittedText(label ? label() : name, r.reduced(6.0f, 0.0f).toNearestInt(), Justification::centred, 1, 0.75f);
    }
    void poll() override
    {
        const bool v = lit && lit();
        auto t = label ? label() : juce::String();
        if (v != on || t != shown) { on = v; shown = t; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override { if (!e.mods.isPopupMenu() && click) click(); }
    swtd::Found tip() const { swtd::Found f; f.label = tipLabel.isNotEmpty() ? tipLabel : name; return f; }
    juce::String name, tipLabel;
    std::function<void()> click;
    std::function<bool()> lit;
    std::function<juce::String()> label;

private:
    bool on = false;
    juce::String shown;
};


/* -------------------------------------------------------------------- what stands where --- */
struct K { int p, col; float y; Colour cap; const char *name; float d = KD; };
const K KNOBS[] = {
    {P_MFREQ, 0, ROW[0], BLUE, "FREQUENCY"}, {P_MPW, 0, ROW[1], BLUE, "PULSEWIDTH"},
    {P_TUNE, 1, ROW[0], RED, "TUNE"}, {P_GLIDE, 1, ROW[1], RED, "GLIDE"}, {P_OMOD, 1, ROW[2], BLUE, "MODULATION"}, {P_OATT, 1, ROW[3], STEEL, "ATTENUATOR"},
    {P_O1MIX, 2, ROW[2], RED, "WAVEFORM MIX"}, {P_O1ATT, 2, ROW[3], STEEL, "ATTENUATOR"},
    {P_O2PITCH, 3, ROW[1], RED, "PITCH"}, {P_O2MIX, 3, ROW[2], RED, "WAVEFORM MIX"},
    {P_MIX1, 4, ROW[0], YELLOW, "AUDIO OSC."}, {P_MIX2, 4, ROW[1], YELLOW, "AUDIO/SUB OSC."}, {P_MIX3, 4, ROW[2], YELLOW, "NOISE SIGNAL"},
    {P_CUT, 5, ROW[0] + 22.0f, PLUME, "CUTOFF FREQUENCY", 62.0f}, {P_RES, 5, ROW[2], PLUME, "CHARACTER"},
    {P_FENV, 6, ROW[0], PLUME, "AMOUNT OF ENV."}, {P_FMOD, 6, ROW[1], BLUE, "MODULATION"}, {P_FATT, 6, ROW[3], STEEL, "ATTENUATOR"},
    {P_ATTACK, 7, ROW[0], YELLOW, "ATTACK TIME"}, {P_DECAY, 7, ROW[2], YELLOW, "DECAY TIME"},
    {P_ADECAY, 8, ROW[0], RED, "DECAY TIME"}, {P_AVEL, 8, ROW[1], RED, "VELOCITY AMT"}, {P_VOL, 8, ROW[2], RED, "OUTPUT LEVEL"},
    {P_EMIX, 9, ROW[0], BLUE, "ECHO MIX"}, {P_ETIME, 9, ROW[1], BLUE, "TIME"}, {P_EREP, 9, ROW[2], BLUE, "REPEATS"}, {P_HMIX, 9, ROW[3], PLUME, "HALL MIX"}, {P_HSIZE, 9, ROW[4], PLUME, "SIZE"},
    {P_BEND, 10, ROW[0], STEEL, "BEND RANGE"}, {P_O2LVL, 10, ROW[3], YELLOW, "OUTPUT II LEVEL"},
};
/* (the four positions from the lower left to the lower right, as the pointer goes) */
struct S4 { int p, col; float y; const char *name; const char *pos[4]; };
const S4 SOURCES[] = {
    {P_OSRC, 1, ROW[4], "", {"M.O. PULSE", "NOISE", "ENVEL.", "AUD/SUB"}}, {P_O1SRC, 2, ROW[4], "", {"M.O. TRI", "AUD/SUB", "ENVEL.", "NOISE"}},
    {P_FSRC, 6, ROW[4], "", {"M.O. PULSE", "AUD/SUB", "AUDIO", "NOISE"}}, {P_TRIG, 7, ROW[4], "TRIGGER INPUT", {"GATE", "MOD OSC", "AUD/SUB", "OFF"}},
    {P_ACTL, 8, ROW[3], "CONTROL INPUT", {"SUSTAIN", "ENVEL.", "PULSE", "M.O. TRI"}}, {P_ASIG, 8, ROW[4], "SIGNAL INPUT", {"FILTER", "AUDIO", "AUD/SUB", "NOISE"}},
    {P_O2SRC, 10, ROW[4], "", {"AUDIO", "AUD/SUB", "NOISE", "VCA"}},
};
struct T { int p; float x, y; const char *over, *under; };
constexpr float TW = 27.0f;
const T TOGGLES[] = {
    {P_MON, cx(0) - TW, ROW[2], "ON", "OFF"}, {P_MSYNC, cx(0) + TW, ROW[2], "SYNC", "FREE"},
    {P_SYNC, cx(3) - TW, ROW[3], "SYNC", "OFF"}, {P_O2WAVE, cx(3) + TW, ROW[3], "SQUARE", "SAW"}, {P_O2ENV, cx(3) - TW, ROW[4], "ENVEL.", "OFF"}, {P_O2KEY, cx(3) + TW, ROW[4], "KEY CV", "OFF"},
    {P_RING, cx(4), ROW[3], "RING MOD", "NOISE"}, {P_FKEY, cx(6) - TW, ROW[2], "KEY CV", "OFF"}, {P_FVEL, cx(6) + TW, ROW[2], "VELO CV", "OFF"},
    {P_HOLD, cx(10) - TW, ROW[1], "HOLD", "OFF"}, {P_LEGATO, cx(10) + TW, ROW[1], "LEGATO", "OFF"},
};
const char *const MODULE[12][2] = {{"MODULATION", "OSCILLATOR"}, {"OSCILLATOR", "CONTROLLER"}, {"AUDIO", "OSCILLATOR"}, {"AUDIO/SUBAUDIO", "OSCILLATOR"}, {"AUDIO", "MIXER"}, {"VOLTAGE CONTR.", "FILTER"},
    {"FILTER", "CONTROLLER"}, {"ENVELOPE", "GENERATOR"}, {"VOLTAGE CONTR.", "AMPLIFIER"}, {"ECHO", "AND HALL"}, {"PLAYING", "AND OUTPUT II"}, {"", ""}};
} // namespace

/* ============================================================================ the panel === */
template <class T, class... A> T *Panel::add(A &&...a)
{
    auto c = std::make_unique<T>(std::forward<A>(a)...);
    T *raw = c.get();
    addAndMakeVisible(raw);
    if (auto *l = dynamic_cast<Live *>(raw)) live.push_back(l);
    parts.push_back(std::move(c));
    return raw;
}
Panel::PapageiPanel(PapageiProcessor &p) : proc(p)
{
    setOpaque(true);
    rvui::setTheme(9);
    setLookAndFeel(&look);
    build();
    for (auto *l : live) l->poll();
    startTimerHz(30);
}
Panel::~PapageiPanel()
{
    stopTimer();
    if (dialog) dialog->exitModalState(0);
    delete dialog.getComponent();
    parts.clear();
    setLookAndFeel(nullptr);
}
void Panel::redrawPanel()
{
    background = juce::Image();
    repaint();
}
void Panel::touch(int p) { if (p >= 0 && p < NPARAM) { cur = p; curAt = nowMs(); messageAt = -1e9; } }
void Panel::say(const juce::String &m) { message = m; messageAt = nowMs(); }
bool Panel::saying() const { return nowMs() - messageAt < 2200.0; }
void Panel::stepProgram(int d)
{
    const int n = proc.programCount();
    if (n > 0) proc.setCurrentProgram(((proc.getCurrentProgram() + d) % n + n) % n);
}
void Panel::programMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m;
    m.addSectionHeader("PAPAGEI");
    for (int i = 0; i < NFACTORY; i++)
        m.addItem(i + 1, "F" + juce::String(i + 1).paddedLeft('0', 2) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    m.addSectionHeader("YOUR PROGRAMS");
    swtd::presets::addGrouped(m, proc.userCategories, proc.getCurrentProgram() - NFACTORY, [this](juce::PopupMenu &t, int u) {
        const int i = NFACTORY + u;
        t.addItem(i + 1, "U" + juce::String(u + 1).paddedLeft('0', 2) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    });
    if (proc.userPrograms.empty()) m.addItem(-1, "(SAVE keeps the sound as a program of your own)", false, false);
    m.addSeparator();
    m.addItem(-2, "Save the sound...");
    juce::Component::SafePointer<Panel> self(this);
    m.setLookAndFeel(&look);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(300), [self](int r) {
        if (!self) return;
        if (r > 0) self->proc.setCurrentProgram(r - 1);
        else if (r == -2) self->writeDialog();
    });
}

void Panel::writeDialog()
{
    auto *w = new juce::AlertWindow("SAVE", "Keep the sound as a program of your own:", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel(&look);
    w->addTextEditor("name", proc.programName(), "Name");
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    pfio::addButtons(*w);
    juce::Component::SafePointer<Panel> self(this);
    dialog = w;
    pdlg::showInside(*this, w);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w](int r) {
                           if (self && pfio::handle(r, *self, PapageiProcessor::programFolder(), ".papagei", "program", [self] { if (self) { self->proc.rescanUser(); self->repaint(); } }))
                               return;
                           if (self && r == 1)
                               if (pdlg::checked(self->proc.writeProgram(w->getTextEditorContents("name")), *self) >= 0)
                                   self->say("SAVED");
                       }),
                       true);
}


void Panel::build()
{
    juce::uint32 seed = 77;
    auto put = [](juce::Component *c, Rect r) { c->setBounds(r.toNearestInt()); };
    for (auto &k : KNOBS) put(add<Knob>(*this, proc.param(k.p), k.p, k.d, k.cap, seed += 131), Knob::boundsAt(cx(k.col), k.y, k.d));
    for (auto &s : SOURCES) put(add<Knob>(*this, proc.param(s.p), s.p, KD, STEEL, seed += 131, Knob::SOURCE), Knob::boundsAt(cx(s.col), s.y, KD));
    for (int c = 2; c < 4; c++) { const int p = c == 2 ? P_O1OCT : P_O2OCT; put(add<Knob>(*this, proc.param(p), p, KD, STEEL, seed += 131, Knob::OCTAVE), Knob::boundsAt(cx(c), ROW[0], KD)); }
    for (auto &t : TOGGLES) put(add<Switch>(*this, proc.param(t.p), t.p, false, seed += 131), Switch::boundsAt(t.x, t.y));
    put(add<Switch>(*this, proc.param(P_KIND), P_KIND, true, seed += 131), Switch::boundsAt(cx(7), ROW[1]));
    /* the two that belong to the plugin, not to the sound */
    auto *v = add<Knob>(*this, proc.apvts.getParameter("vcm"), -1, KD, STEEL, seed += 131);
    v->label = "VCM";
    put(v, Knob::boundsAt(cx(10), ROW[2], KD));
    auto *f = add<Switch>(*this, proc.apvts.getParameter("finish"), -1, false, seed += 131);
    f->label = "FINISH";
    put(f, Switch::boundsAt(cx(11), ROW[4]));
    /* the lamps */
    put(add<Lamp>([this] { return proc.triLed.load(); }), Lamp::boundsAt(cx(0) - TW, ROW[3]));
    put(add<Lamp>([this] { return proc.pulseLed.load(); }), Lamp::boundsAt(cx(0) + TW, ROW[3]));
    put(add<Lamp>([this] { return proc.envLed.load(); }), Lamp::boundsAt(cx(7), ROW[3]));
    put(add<Lamp>([this] { return proc.gateLed.load() ? 1.0f : 0.0f; }), Lamp::boundsAt(cx(11), ROW[3]));

    auto top = [&](const char *t, float x, float w, std::function<void()> fn) {
        auto *b = add<TopKey>(t, std::move(fn));
        put(b, Rect(x, 10, w, 30));
        return b;
    };
    const float m = (float)W * 0.5f;
    top("<", m - 214, 32, [this] { stepProgram(-1); })->tipLabel = "PROGRAM BACK";
    auto *n = top("PROGRAM", m - 178, 320, [] {});
    n->click = [this, n] { programMenu(n->getScreenBounds()); };
    n->label = [this]() -> juce::String {
        if (saying()) return message;
        if (nowMs() - curAt < 1800.0) return nameOf(cur) + "   " + text(proc, cur);
        return proc.programName() + (proc.edited() ? " *" : "");
    };
    top(">", m + 146, 32, [this] { stepProgram(1); })->tipLabel = "PROGRAM NEXT";
    top("SAVE", m + 186, 70, [this] { writeDialog(); });
    top("PANIC", 1230, 70, [this] { proc.command(PapageiProcessor::C_PANIC); say("PANIC"); });
    auto *ph = top("PHONE", 1308, 78, [] {});
    ph->click = [this, ph] { proc.remote.showPanel(*this, ph->getBounds()); };
}

/* --------------------------------------------------------------------- what is printed --- */
/* the dial: a stroke for each number, 0 to 10 (BEND RANGE: its semitones); two-sided ones - 0 + */
static void dial(juce::Graphics &g, Pt c, float d, bool twoSided, int top = 10)
{
    const float r0 = d * 0.5f + 4.5f, r1 = r0 + 5.5f, r2 = r1 + 7.5f;
    for (int i = 0; i <= top; i++) {
        const float a = -SWEEP + 2.0f * SWEEP * (float)i / (float)top;
        const bool big = i % 2 == 0 || (twoSided && i == 5);
        line(g, polar(c, a, r0), polar(c, a, big ? r1 : r1 - 2.0f), big ? 1.3f : 0.9f, big ? 0.85f : 0.55f);
        if (!twoSided && i % 2 == 0) print(g, juce::String(i), polar(c, a, r2).x, polar(c, a, r2).y, 10.5f, 16, 0.85f);
        if (twoSided && (i == 0 || i == 5 || i == 10)) print(g, i == 0 ? juce::String::fromUTF8("\xe2\x80\x93") : i == 5 ? "0" : "+", polar(c, a, r2).x, polar(c, a, r2).y, i == 5 ? 10.5f : 13.0f, 16, 0.9f);
    }
}
/* little waves, as signs. kind: 0 triangle, 1 saw, 2 square, 3 pulse, 4 attack/decay, 5 with sustain */
static void wave(juce::Graphics &g, float x, float y, int kind)
{
    juce::Path p;
    const float w = 7.0f, h = 4.6f;
    switch (kind) {
    case 0: p.startNewSubPath(x - w, y + h); p.lineTo(x, y - h); p.lineTo(x + w, y + h); break;
    case 1: p.startNewSubPath(x - w, y + h); p.lineTo(x + w * 0.2f, y - h); p.lineTo(x + w * 0.2f, y + h); p.lineTo(x + w, y - h * 0.2f); break;
    case 2: p.startNewSubPath(x - w, y + h); p.lineTo(x - w, y - h); p.lineTo(x, y - h); p.lineTo(x, y + h); p.lineTo(x + w, y + h); p.lineTo(x + w, y - h); break;
    case 3: p.startNewSubPath(x - w, y + h); p.lineTo(x - 2.5f, y + h); p.lineTo(x - 2.5f, y - h); p.lineTo(x + 2.5f, y - h); p.lineTo(x + 2.5f, y + h); p.lineTo(x + w, y + h); break;
    case 4: p.startNewSubPath(x - w, y + h); p.lineTo(x - w * 0.4f, y - h); p.quadraticTo(x, y + h * 0.7f, x + w, y + h); break;
    default: p.startNewSubPath(x - w, y + h); p.lineTo(x - w * 0.5f, y - h); p.lineTo(x + w * 0.4f, y - h); p.lineTo(x + w, y + h); break;
    }
    g.setColour(PRINT.withAlpha(0.92f));
    g.strokePath(p, juce::PathStrokeType(1.4f, juce::PathStrokeType::mitered));
    if (printedAt) printedAt->push_back(p.getBounds().expanded(1.5f));
}
/* the bird: screen-printed in the caps' colours, sitting on a jack plug; a few flakes of ink are gone */
static void bird(juce::Graphics &g, float x, float y, float s)
{
    juce::Graphics::ScopedSaveState keep(g);
    g.addTransform(juce::AffineTransform::scale(s).translated(x, y));
    auto shape = [&](std::initializer_list<float> v, Colour c) {               /* (start, then cubics) */
        juce::Path p;
        auto i = v.begin();
        const float sx = *i++, sy = *i++;
        p.startNewSubPath(sx, sy);
        while (v.end() - i >= 6) { const float a = i[0], b = i[1], c0 = i[2], d = i[3], e = i[4], f = i[5]; p.cubicTo(a, b, c0, d, e, f); i += 6; }
        p.closeSubPath();
        g.setColour(c);
        g.fillPath(p);
    };
    const Colour r(0xffc9482f), bl(0xff3a7fb4), ye(0xffd9a636), gr(0xff58a35c), ink(0xff0b1712), cream(0xffe2dfd0);
    /* the tail: three long feathers hanging behind the perch */
    shape({-6, 34, -12, 58, -16, 80, -13, 104, -8, 84, -3, 58, 3, 38}, bl);
    shape({-1, 36, -5, 58, -6, 74, -2, 96, 2, 78, 5, 58, 8, 38}, r);
    shape({5, 34, 5, 52, 6, 66, 10, 82, 12, 64, 12, 50, 12, 34}, ye);
    /* the body and the head */
    shape({-20, 4, -24, -22, -16, -44, 4, -46, 22, -46, 28, -30, 24, -14, 20, 6, 20, 26, 8, 42, -8, 40, -18, 26, -20, 4}, r);
    /* the wing: shoulder, middle, tips */
    shape({-21, -8, -8, -18, 6, -8, 6, 8, 6, 26, -4, 44, -14, 56, -18, 38, -24, 14, -21, -8}, bl);
    shape({-20, -6, -9, -14, 4, -6, 4, 6, -3, 14, -13, 14, -20, 8, -21, 2, -21, -2, -20, -6}, ye);
    shape({-20, 3, -13, 9, -3, 9, 4, 3, 5, 10, 4, 15, 2, 19, -6, 24, -14, 23, -19, 17, -20, 12, -20, 8, -20, 3}, gr);
    /* the cheek, the beak, the eye */
    shape({2, -40, 14, -44, 24, -36, 22, -26, 18, -20, 6, -22, 2, -28, 0, -32, 0, -36, 2, -40}, cream);
    shape({17, -41, 30, -44, 40, -34, 34, -14, 32, -20, 27, -25, 19, -24, 22, -30, 20, -36, 17, -41}, Colour(0xffefe3bd));
    shape({33, -38, 41, -33, 36, -15, 32, -19, 34, -25, 35, -31, 33, -38}, ink);          /* (its dark tip) */
    shape({19, -23, 25, -25, 30, -21, 31, -15, 27, -13, 21, -15, 19, -23}, ink);
    {
        juce::Path q;                                                         /* (where the beak begins) */
        q.startNewSubPath(17.5f, -41);
        q.cubicTo(20.5f, -36, 22, -30, 19.5f, -23.5f);
        g.setColour(ink);
        g.strokePath(q, juce::PathStrokeType(1.3f));
    }
    g.setColour(ink);
    g.fillEllipse(7.5f, -37.5f, 6.4f, 6.4f);
    g.setColour(cream);
    g.fillEllipse(10.6f, -36.4f, 1.8f, 1.8f);
    /* the perch: a jack plug, its cable going off */
    g.setColour(cream);
    g.fillRoundedRectangle(-46, 40, 22, 5.0f, 2.0f);
    g.fillRect(Rect(-23, 40, 3, 5.0f));
    g.fillRect(Rect(-19, 39.2f, 14, 6.6f));
    g.fillRoundedRectangle(-4, 36.5f, 40, 12.0f, 2.5f);
    juce::Path cab;
    cab.startNewSubPath(36, 42.5f);
    cab.cubicTo(50, 42.5f, 48, 58, 46, 70);
    g.strokePath(cab, juce::PathStrokeType(3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    {   /* ink that is gone: pinholes and flakes, down to the lacquer */
        juce::Random q(0x5EED);
        for (int i = 0; i < 90; i++) {
            const float fx = -26 + q.nextFloat() * 62, fy = -46 + q.nextFloat() * 140, d = 0.4f + 1.3f * q.nextFloat() * q.nextFloat();
            g.setColour(Colour(0xff13261d).withAlpha(0.55f + 0.4f * q.nextFloat()));
            g.fillEllipse(fx, fy, d * (0.7f + 0.9f * q.nextFloat()), d);
        }
    }
    /* the feet */
    g.setColour(ink);
    for (float f : {3.0f, 8.0f, 13.0f}) g.fillRoundedRectangle(f, 34.5f, 3.2f, 8.0f, 1.6f);
}

void Panel::paintBackground(juce::Graphics &g)
{
    using namespace juce;
    g.fillAll(Colour(0xff060a08));
    auto rear = Rect(0, 0, (float)W, TOP);
    g.setGradientFill(ColourGradient(Colour(0xff080b0a), 0, 0, Colour(0xff111513), 0, TOP, false));
    g.fillRect(rear);
    const float cheek = 34.0f, lip = 40.0f;
    auto body = Rect(cheek, TOP, (float)W - 2 * cheek, (float)H - TOP - lip);
    const float px = g.getInternalContext().getPhysicalPixelScaleFactor(), sc = jlimit(1.0f, 2.0f, px);
    g.drawImage(parts::coat((int)body.getWidth(), (int)body.getHeight(), sc, Colour(0xff14281f), 170.0f, 40.0f, 640.0f, 0x9A9Au), body, RectanglePlacement::stretchToFit);
    g.setColour(Colours::white.withAlpha(0.16f));
    g.fillRect(body.withHeight(1.2f));
    /* the front, falling away from the lamp */
    auto front = Rect(cheek, body.getBottom(), body.getWidth(), lip);
    g.setGradientFill(ColourGradient(Colour(0xff172a21), 0, front.getY(), Colour(0xff08100c), 0, front.getBottom(), false));
    g.fillRect(front);
    g.setColour(Colours::white.withAlpha(0.20f));
    g.fillRect(front.withHeight(1.2f));
    /* the cheeks: brushed aluminium, a few years old */
    for (int s = 0; s < 2; s++) {
        auto c = Rect(s ? (float)W - cheek : 0.0f, TOP - 4.0f, cheek, (float)H - TOP + 4.0f);
        drawMetalCheek(g, c, s != 0, 41 + s);
        g.setColour(Colours::black.withAlpha(0.8f));
        g.fillRect(Rect(s ? c.getX() : c.getRight() - 1.6f, c.getY(), 1.6f, c.getHeight()));
    }
    std::vector<Rect> printed, keepOff;
    printedAt = &printed;

    /* ---- the modules */
    for (int c = 0; c < 12; c++) {
        const Rect r(X0 + CW * (float)c + 1.6f, Y0, CW - 3.2f, Y1 - Y0);
        box(g, r, 8.0f, 1.3f);
        if (c < 11) {
            print(g, MODULE[c][0], cx(c), Y0 + 14, 12.5f, CW - 10, 1.0f, true);
            print(g, MODULE[c][1], cx(c), Y0 + 27.5f, 12.5f, CW - 10, 1.0f, true);
            szoom::record(r.expanded(3.0f), Rect(CW - 10, 32).withCentre({cx(c), Y0 + 22}));
        }
    }
    for (auto &k : KNOBS) {
        dial(g, {cx(k.col), k.y}, k.d, PARAMS[k.p].kind == K_BIPOLAR, k.p == P_BEND ? PARAMS[P_BEND].hi : 10);
        print(g, k.name, cx(k.col), k.y - k.d * 0.5f - 27.0f, 11.5f);
    }
    dial(g, {cx(10), ROW[2]}, KD, false);
    print(g, "VCM", cx(10), ROW[2] - 50, 11.5f);
    for (int c = 2; c < 4; c++) {
        static const char *const N[2][5] = {{"0", "+1", "+2", "+3", "+4"}, {"SUB", "0", "+1", "+2", "+3"}};
        print(g, "OCTAVE RANGE", cx(c), ROW[0] - 50, 11.5f);
        for (int i = 0; i < 5; i++) {
            const float a = octAngle((float)i);
            const Pt m(cx(c), ROW[0]), t = polar(m, a, KD * 0.5f + (i == 0 && c == 3 ? 21.0f : 17.0f));
            line(g, polar(m, a, KD * 0.5f + 4.5f), polar(m, a, KD * 0.5f + 9.5f), 1.3f, 0.85f);
            print(g, N[c - 2][i], t.x, t.y, 10.5f, 24, 0.9f);
        }
    }
    for (auto &s : SOURCES) {
        const Pt m(cx(s.col), s.y);
        for (int i = 0; i < 4; i++) {
            const float a = srcAngle((float)i);
            const bool left = i < 2, outer = i == 0 || i == 3;
            line(g, polar(m, a, KD * 0.5f + 3.0f), polar(m, a, KD * 0.5f + (outer ? 8.5f : 5.8f)), 1.3f, 0.85f);
            print(g, s.pos[i], m.x + (left ? -1.0f : 1.0f) * (outer ? 31.5f : 26.0f), m.y + (outer ? 34.5f : 47.0f), 10.5f, outer ? 46 : 49, 0.95f);
        }
        if (s.name[0]) print(g, s.name, m.x, m.y - 32, 11.5f);
        else line(g, {m.x, s.y - KD * 0.5f - 5.0f}, {m.x, ROW[3] + KD * 0.5f + 6.0f});            /* (from its attenuator) */
    }
    for (auto &t : TOGGLES) {
        print(g, t.over, t.x, t.y - 31, 11.0f, 53);
        print(g, t.under, t.x, t.y + 31, 11.0f, 53, 0.8f);
    }
    /* the wave mixes and the filter's character, boxed as they belong together */
    auto ends = [&](int col, const char *a, const char *b) { print(g, a, cx(col) - 31, ROW[2] + 45, 10.5f, 50, 0.95f); print(g, b, cx(col) + 31, ROW[2] + 45, 10.5f, 50, 0.95f); };
    for (int c : {2, 3, 5}) box(g, Rect(cx(c) - 56, ROW[2] - 60, 112, 116), 6.0f, 1.0f);
    ends(2, "TRIANGLE", "SAW");
    ends(3, "SUB", "TOP");
    ends(5, "LOW-PASS", "RESON.");
    /* the mod osc's two outputs */
    box(g, Rect(cx(0) - 54, ROW[3] - 44, 108, 64), 6.0f, 1.0f);
    wave(g, cx(0) - TW, ROW[3] - 28, 0);
    wave(g, cx(0) + TW, ROW[3] - 28, 3);
    for (float s : {-1.0f, 1.0f}) line(g, {cx(0) + s * TW, ROW[3] + 20}, {cx(0) + s * TW, ROW[4] - 18});
    print(g, "TRIANGLE", cx(0) - TW, ROW[4] - 8, 10.5f, 52);
    print(g, "PULSE", cx(0) + TW, ROW[4] - 8, 10.5f, 52);
    print(g, "OUTPUTS", cx(0), ROW[4] + 8, 11.5f);
    /* the envelope's two kinds, its lamp */
    box(g, Rect(cx(7) - 56, ROW[1] - 42, 112, 66), 6.0f, 1.0f);
    print(g, "KIND OF ENVELOPE", cx(7), ROW[1] - 30, 11.0f, 104);
    wave(g, cx(7) - 38, ROW[1], 4);
    wave(g, cx(7) + 38, ROW[1], 5);
    print(g, "ENVELOPE", cx(7), ROW[3] - 28, 11.0f);
    /* where the signal goes */
    print(g, "TO THE FILTER", cx(4), ROW[4] - 8, 11.0f);
    line(g, {cx(4), ROW[3] + 42}, {cx(4), ROW[4] - 18});
    print(g, "FILTER OUTPUT", cx(5), ROW[4] - 8, 11.0f);
    line(g, {cx(5), ROW[2] + 58}, {cx(5), ROW[4] - 18});

    /* ---- the last module: the bird, the name, the lamp of the key, FINISH */
    bird(g, cx(11) + 2, 158, 1.02f);
    keepOff.push_back(Rect(CW - 6, 180).withCentre({cx(11), 180}));
    print(g, "PAPAGEI", cx(11), 292, 25.0f, CW - 8, 1.0f, true);
    print(g, "SYNTHESIZER", cx(11), 314, 12.5f, CW - 14, 0.9f);
    print(g, "ONE VOICE", cx(11), 344, 11.0f, CW - 14, 0.75f);
    print(g, "EVERYTHING", cx(11), 358, 11.0f, CW - 14, 0.75f);
    print(g, "TALKS BACK", cx(11), 372, 11.0f, CW - 14, 0.75f);
    print(g, "KEY", cx(11), ROW[3] - 28, 11.0f);
    print(g, "FINISH", cx(11), ROW[4] - 31, 11.0f);
    print(g, "OFF", cx(11), ROW[4] + 31, 11.0f, 53, 0.8f);
    /* the screws that hold the front plate */
    for (float sx : {52.0f, (float)W - 52.0f}) { drawScrew(g, {sx, 56.0f + 636.0f - 6.0f + 24.0f}, 5.0f); keepOff.push_back(Rect(16, 16).withCentre({sx, 710})); }
    {   /* the maker's sticker on the front */
        const Rect st((float)W - 226, front.getY() + 8, 130, 25);
        Graphics::ScopedSaveState s(g);
        g.addTransform(AffineTransform::rotation(-0.008f, st.getCentreX(), st.getCentreY()));
        g.setColour(Colours::black.withAlpha(0.45f));
        g.fillRoundedRectangle(st.translated(0.8f, 1.4f), 2.0f);
        g.setGradientFill(ColourGradient(Colour(0xff1b1d1c), st.getX(), st.getY(), Colour(0xff0e100f), st.getRight(), st.getBottom(), false));
        g.fillRoundedRectangle(st, 2.0f);
        g.setColour(Colours::white.withAlpha(0.22f));
        g.drawRoundedRectangle(st.reduced(0.4f), 2.0f, 0.7f);
        drawTag(g, st.reduced(8, 5), Colour(0xffd8d5c8), RectanglePlacement::centred);
        keepOff.push_back(st.expanded(4));
    }
    printedAt = nullptr;

    /* used, not broken: dust between the parts, two scratches, a palm's trace - never on a part or a print */
    std::vector<Rect> keep;
    for (auto &c : parts) keep.push_back(c->getBounds().toFloat());
    for (auto &r : keepOff) keep.push_back(r);                             /* (the bird, the sticker) */
    auto clear = [&keep](Rect r) { for (auto &k : keep) if (k.intersects(r)) return false; return true; };
    Random rn(0x7a11);
    Point<float> hairAt;
    /* (the lacquer alone there, no print and no line: nothing in the picture so far stands out) */
    const auto bare = [&](Rect r) { for (auto &t : printed) if (t.intersects(r)) return false; return true; };
    for (int i = 0; i < 520; i++) {
        const Point<float> q(body.getX() + rn.nextFloat() * body.getWidth(), body.getY() + rn.nextFloat() * body.getHeight());
        const float s = 0.5f + rn.nextFloat() * (rn.nextFloat() < 0.08f ? 1.6f : 0.8f), a = 0.05f + 0.10f * rn.nextFloat();
        if (!clear(Rect(4, 4).withCentre(q))) continue;
        g.setColour(Colour(0xffc4c6c6).withAlpha(a));
        g.fillEllipse(q.x, q.y, s, s);
    }
    /* some of it one can see: a few grains, no two alike, each with its speck of shadow (the lamp stands to the left) */
    for (int i = 0, n = 0; i < 400 && n < 46; i++) {
        const Point<float> q(body.getX() + 6 + rn.nextFloat() * (body.getWidth() - 12), body.getY() + 6 + rn.nextFloat() * (body.getHeight() - 12));
        const float s = 0.9f + 1.2f * rn.nextFloat() * rn.nextFloat(), a = 0.22f + 0.30f * rn.nextFloat(), turn = rn.nextFloat() * 6.28f, thin = 0.5f + 0.5f * rn.nextFloat();
        if (!clear(Rect(7, 7).withCentre(q)) || !bare(Rect(7, 7).withCentre(q))) continue;
        n++;
        Path p;
        for (int c = 0; c < 6; c++) {
            const float t = turn + (float)c * 1.047f, rr = s * (0.55f + 0.45f * rn.nextFloat());
            const Point<float> z(q.x + std::cos(t) * rr, q.y + std::sin(t) * rr * thin);
            if (c == 0) p.startNewSubPath(z); else p.lineTo(z);
        }
        p.closeSubPath();
        g.setColour(Colours::black.withAlpha(0.45f));
        g.fillPath(p, AffineTransform::translation(0.7f, 0.6f));
        g.setColour(Colour(0xffcfd0cc).withAlpha(a));
        g.fillPath(p);
    }
    /* and two hairs of dust, curled, lying where nothing is */
    for (int i = 0, n = 0; i < 4000 && n < 2; i++) {
        const Point<float> q(body.getX() + 30 + rn.nextFloat() * (body.getWidth() - 60), body.getY() + 20 + rn.nextFloat() * (body.getHeight() - 40));
        const float len = n ? 13.0f : 21.0f, t = rn.nextFloat() * 6.28f, bow = (rn.nextFloat() < 0.5f ? -1.0f : 1.0f) * len * 0.55f;
        const Point<float> d(std::cos(t), std::sin(t)), o(-d.y, d.x), e = q + d * len;
        const bool far = n == 0 || q.getDistanceFrom(hairAt) > 420.0f;
        if (!far || !clear(Rect(q, e).expanded(16.0f)) || !bare(Rect(q, e).expanded(13.0f))) continue;
        n++;
        hairAt = q;
        Path p;
        p.startNewSubPath(q);
        p.cubicTo(q + d * (len * 0.3f) + o * bow, q + d * (len * 0.75f) - o * (bow * 0.6f), e);
        g.setColour(Colours::black.withAlpha(0.5f));
        g.strokePath(p, PathStrokeType(0.8f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(0.9f, 1.0f));
        g.setColour(Colour(0xffc9cac6).withAlpha(0.42f));
        g.strokePath(p, PathStrokeType(0.7f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    for (int i = 0, n = 0; i < 300 && n < 7; i++) {
        const Point<float> q(body.getX() + 20 + rn.nextFloat() * (body.getWidth() - 40), body.getY() + 20 + rn.nextFloat() * (body.getHeight() - 40));
        const float len = 8.0f + rn.nextFloat() * 22.0f, a = -0.5f + rn.nextFloat() * 1.0f;
        const Point<float> e(q.x + std::cos(a) * len, q.y + std::sin(a) * len);
        if (!clear(Rect(q, e).expanded(6.0f)) || !bare(Rect(q, e).expanded(4.0f))) continue;
        n++;
        g.setColour(Colours::white.withAlpha(0.05f + 0.05f * rn.nextFloat()));
        g.drawLine(q.x, q.y, e.x, e.y, 0.6f);
    }
}


void Panel::paint(juce::Graphics &g)
{
    const float sc = g.getInternalContext().getPhysicalPixelScaleFactor(), full = sharp.full(sc);
    if (!keptTried) {                                                     /* (a window opened again: the picture the last one drew) */
        keptTried = true;
        if (keptFace->img.isValid() && std::abs(keptFace->scale - full) < 0.01f) { background = keptFace->img; backgroundScale = full; }
    }
    if (sharp.remake(background, backgroundScale, full)) {
        backgroundScale = full;
        background = juce::Image(juce::Image::RGB, juce::jmax(1, (int)std::ceil(W * full)), juce::jmax(1, (int)std::ceil(H * full)), true);
        juce::Graphics bg(background);
        bg.addTransform(juce::AffineTransform::scale(full));
        paintBackground(bg);
        keptFace->img = background;
        keptFace->scale = full;
    }
    g.drawImage(background, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, sc, backgroundScale, [this](juce::Graphics &zg, float) { paintBackground(zg); });
}
void Panel::timerCallback()
{
    for (auto *l : live) l->poll();
    if (const int i = watch.poll(proc); i >= 0 && isShowing()) {          /* (a controller or the host moved one: into the display) */
        auto *moved = proc.getParameters()[i];
        for (int p = 0; p < NPARAM; p++) if (proc.param(p) == moved) { touch(p); break; }
    }
}
std::vector<szoom::Section> Panel::zoomSections() { return szoom::collect([this](juce::Graphics &g) { paintBackground(g); }); }

/* ============================================================================== the editor === */
PapageiEditor::PapageiEditor(PapageiProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    setOpaque(true);
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, PapageiPanel::W, PapageiPanel::H);
    const double W = PapageiPanel::W, H = PapageiPanel::H;
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) area = d->userArea;
    const double fit = juce::jlimit(0.4, 2.0, juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H));
    /* the first time: at most 100 % and about 70 % of the screen; after that as it was left, never larger than the screen */
    const double first = juce::jmin(1.0, 0.70 * area.getWidth() / W, 0.70 * area.getHeight() / H);
    setResizable(true, true);
    setResizeLimits((int)(W * 0.4), (int)(H * 0.4), (int)(W * juce::jmax(0.5, fit)), (int)(H * juce::jmax(0.5, fit)));
    getConstrainer()->setFixedAspectRatio(W / H);
    const double s = juce::jlimit(0.4, fit, proc.uiScaleSet.load() ? (double)proc.uiScale.load() : winsize::last("PAPAGEI", first));
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    help.withManual(kManual, "PAPAGEI");
    help.withZoom();
    help.onChange = [this] { setZoom(); };
    setZoom();
    addAndMakeVisible(help);
    placeHelp();
    swtd::fitToScreen(*this);
    tips.setFinder([](juce::Component &c, juce::Point<int>) -> swtd::Found {
        if (auto *k = dynamic_cast<Knob *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Switch *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<TopKey *>(&c)) return k->tip();
        return {};
    });
    if (welcome::pending("PAPAGEI")) {
        welcome::Card::Info wi;
        wi.plugin = "PAPAGEI";
        wi.title = "PAPAGEI";
        wi.glow = GLOW;
        for (int i = 1; i < NFACTORY && i <= 3; i++) {
            juce::String n(FACTORY[i].name);
            wi.signature.add(n.startsWith("SIG ") ? n.substring(4) : n);
        }
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<PapageiEditor>(this)] { if (sp != nullptr) sp->welcomeCard.reset(); };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}
PapageiEditor::~PapageiEditor()
{
    if (sized && getWidth() > 0) {
        proc.uiScale = scaleNow();
        proc.uiScaleSet = true;
        winsize::remember("PAPAGEI", (double)scaleNow());
    }
}
void PapageiEditor::setZoom() { zoom.setSections(swtd::HelpSettings::zoom() ? panel.zoomSections() : std::vector<szoom::Section>()); }
void PapageiEditor::paint(juce::Graphics &g) { g.fillAll(juce::Colour(0xff060a08)); }
void PapageiEditor::placeHelp() { help.place(1433.5f / PapageiPanel::W, 25.0f / PapageiPanel::H, 30.0f / PapageiPanel::W); }
void PapageiEditor::resized()
{
    if (welcomeCard != nullptr) welcomeCard->setBounds(getLocalBounds());
    placeHelp();
    zoom.resized();
    if (!sized) return;
    proc.uiScale = scaleNow();
    proc.uiScaleSet = true;
    winsize::remember("PAPAGEI", (double)scaleNow());
}
