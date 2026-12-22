/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
/* PAPAGEI's engine: a monophonic voice wired like a small modular.
 *
 *   MOD OSC     triangle and pulse at once, 0.05 to 250 Hz or synced; the pulse's width
 *   AUDIO OSC   triangle to saw; AUDIO/SUB OSC square or saw with a square sub an octave under it, an octave switch whose
 *               first position (SUB) makes it a slow modulator, hard sync to the audio oscillator
 *   MIXER       the two and noise - or their ring modulation (at twice the rate)
 *   VCF         a transistor ladder, its equation solved at up to four times the rate (Circuit.h); it sings at the top
 *   ENVELOPE    attack / decay, or held while the key is; fired by the key, the mod osc or the sub oscillator
 *   VCA         its own decay after the key; opened by that, the envelope or the mod osc; fed by the filter or any source
 *   sources     every attenuator runs at the audio rate
 *   OUTPUT II   a second way out, past the filter, driven, with the key; ECHO, HALL
 *
 * All calls from the audio thread. */
#pragma once
#include "Dsp.h"
#include "Params.h"

namespace pap
{
class Engine
{
public:
    Engine();
    ~Engine();
    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;
    void prepare(double sampleRate);
    void setProgram(const Program &p);
    const Program &program() const { return prog; }
    void setParam(int p, int v);
    void setVcm(float amount);
    void setFinish(bool on) { finishOn = on; }
    /* MIDI (every channel plays the one voice) */
    void noteOn(int ch, int note, float vel);
    void noteOff(int ch, int note);
    void bend(int ch, float v);                  /* -1..1 */
    void modWheel(int ch, float v);              /* 0..1: vibrato from the mod osc */
    void pressure(int ch, float v);              /* 0..1: opens the filter */
    void cutoffCC(int ch, float v);              /* CC 74, 0..1: the cutoff around its knob */
    void sustain(int ch, bool on);
    void allOff();
    void panic();
    void host(bool playing, double ppq, double bpm);
    void render(float *L, float *R, int n);
    /* for the panel's lights */
    float envLed() const { return envShow; }
    float ampLed() const { return ampShow; }
    float triLed() const { return triShow; }
    float pulseLed() const { return pulseShow; }
    bool gateLed() const { return gateShow; }
    int lineNote() const;                         /* the note sounding now (-1 none) */
    struct Impl;

private:
    Program prog;
    float sr = 44100.0f;
    bool finishOn = true;
    float envShow = 0, ampShow = 0, triShow = 0, pulseShow = 0;
    bool gateShow = false;
    Impl *d = nullptr;
};
} // namespace pap
