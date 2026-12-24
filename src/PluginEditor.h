/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
/* The editor: the twelve modules side by side, 1520 x 730, scaled to the window. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include "PluginProcessor.h"
#include "ui/Look.h"
#include "ui/Render.h"
#include "SectionZoom.h"
#include "SwtdWelcome.h"
#include "../common/SwtdPicture.h"

namespace swtdkeep { struct Face { juce::Image img; float scale = 0; }; }   /* the panel's picture, shared by the windows of this plugin */

class PapageiPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1520, H = 730;
    explicit PapageiPanel(PapageiProcessor &);
    ~PapageiPanel() override;
    void paint(juce::Graphics &) override;
    PapageiProcessor &proc;
    szoom::Sharp sharp;
    std::vector<szoom::Section> zoomSections();
    struct Live {
        virtual ~Live() = default;
        virtual void poll() = 0;
    };
    int cur = pap::P_CUT;                       /* the parameter in the display (the last one touched) */
    double curAt = -1e9;
    juce::String message;
    double messageAt = -1e9;
    void touch(int p);
    void say(const juce::String &m);
    bool saying() const;
    void programMenu(juce::Rectangle<int> screen);
    void writeDialog();
    void stepProgram(int d);
    void redrawPanel();

private:
    void timerCallback() override;
    void build();
    void paintBackground(juce::Graphics &);
    rvui::Look look;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Live *> live;
    juce::Image background;
    float backgroundScale = 0.0f;
    bool keptTried = false;
    juce::SharedResourcePointer<swtdkeep::Face> keptFace;
    swtd::ParamWatch watch;
    juce::Component::SafePointer<juce::AlertWindow> dialog;

public:
    template <class T, class... A> T *add(A &&...a);
};

class PapageiEditor : public juce::AudioProcessorEditor
{
public:
    explicit PapageiEditor(PapageiProcessor &);
    ~PapageiEditor() override;
    void resized() override;
    void paint(juce::Graphics &) override;
    bool sized = false;
    PapageiPanel &getPanel() { return panel; }

private:
    void placeHelp();
    void setZoom();
    PapageiProcessor &proc;
    juce::SharedResourcePointer<rvui::UiResources> resources;
    PapageiPanel panel;
    szoom::Driver zoom{*this, panel, (float)PapageiPanel::W, (float)PapageiPanel::H, rvui::col::legend, rvui::col::legend, &panel.sharp};
    swtd::Tips tips{this, "papagei", kTips};
    swtd::ValueEntry values{this, tips};
    swtd::HelpButton help{"papagei"};
    std::unique_ptr<welcome::Card> welcomeCard;
    float scaleNow() const { return (float)getWidth() / (float)PapageiPanel::W; }
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PapageiEditor)
};
