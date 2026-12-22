/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
/* PAPAGEI as a plugin (VST3, AU on the Mac, LV2, CLAP) and a standalone app: the engine (dsp/Engine.h), its parameters for
 * the host (automation, saved with the project), the factory programs and the player's own, MIDI in (notes, velocity,
 * aftertouch, pitch bend, mod wheel, CC 74, sustain), the host's tempo and position. PANIC reaches the
 * engine through a small queue. */
#pragma once
#include <memory>
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "Engine.h"
#include "SwtdMidiLearn.h"
#include "Presets.h"
#include "SwtdRemote.h"

class PapageiProcessor : public juce::AudioProcessor, public swtd::MidiLearnHost
{
public:
    std::shared_ptr<void> uiKeep;   /* (the editor's drawn parts, see createEditor) */
private:
public:
    swtd::MidiLearn midiLearn;                   /* the plugin's own MIDI learn (saved with the project) */
    swtd::MidiLearn &getMidiLearn() override { return midiLearn; }
    PapageiProcessor();
    ~PapageiProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "PAPAGEI"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    static constexpr int HOST_PROGRAMS = 1024;
    int getNumPrograms() override { return wrapperType == wrapperType_VST3 ? juce::jmax(HOST_PROGRAMS, programCount()) : programCount(); }
    int programCount() const { return pap::NFACTORY + (int)userPrograms.size(); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter *param(int p) const { return params[p]; }
    int value(int p) const;
    void setValue(int p, int v);

    enum Cmd { C_PANIC };
    void command(Cmd c, int v = 0);

    /* what the engine shows (the panel's lights) */
    std::atomic<float> envLed{0.0f}, ampLed{0.0f}, triLed{0.0f}, pulseLed{0.0f}, meter{0.0f};
    std::atomic<bool> gateLed{false};
    std::atomic<int> noteNow{-1};
    juce::MidiKeyboardState keyboardState;
    juce::MidiMessageCollector uiMidi;
    std::atomic<float> uiScale{0.85f};
    std::atomic<bool> uiScaleSet{false};

    juce::String programName() const;
    void setProgramName(const juce::String &);

    std::vector<pap::Program> userPrograms;
    std::vector<juce::String> userCategories;
    std::vector<juce::File> userFiles;
    static juce::File programFolder();
    void loadUserPrograms();
    void rescanUser()
    {
        auto cur = getProgramName(program);
        loadUserPrograms();
        if (getProgramName(program) != cur)
            for (int i = programCount(); --i >= 0;)
                if (getProgramName(i) == cur) {
                    program = i;
                    break;
                }
        updateHostDisplay(ChangeDetails().withProgramChanged(true));
    }
    int writeProgram(const juce::String &name);
    pap::Program currentProgram() const;
    bool compare = false;
    void setCompare(bool on);
    bool edited() const;
    void loadSound(const pap::Program &p);

private:
    pap::Engine engine;
    juce::RangedAudioParameter *params[pap::NPARAM] = {};
    int16_t sent[pap::NPARAM] = {};
    int program = 0;
    

    mutable juce::SpinLock progLock;
    pap::Program pending, live;
    std::atomic<bool> pendingSet{false};
    pap::Program editKept;

    struct Command {
        int c, v;
    };
    juce::AbstractFifo fifo{1024};
    std::array<Command, 1024> cmds;

    void handleMidi(const juce::MidiMessage &m);
    void applyProgram(const pap::Program &p, bool toHost);
    const pap::Program &storedProgram() const;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static void programToXml(const pap::Program &p, juce::XmlElement &x);
    static bool programFromXml(const juce::XmlElement &x, pap::Program &p);

public:
    swtd::remote::Remote remote{"PAPAGEI", juce::Colour(0xffff7038), this};

private:
    void setupRemote();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PapageiProcessor)
};
