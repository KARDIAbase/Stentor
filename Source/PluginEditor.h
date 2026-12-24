// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 KARDIAbase
#pragma once

#include "PluginProcessor.h"

// つまみ・ボタンの見た目（黒い機材に、灯りの色を1つ）
class StentorLook final : public juce::LookAndFeel_V4
{
public:
    StentorLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
};

// 割った直後の波形。割れている所ほど灯りの色になる
class StentorScope final : public juce::Component
{
public:
    explicit StentorScope (StentorProcessor& p) : processor (p) {}
    void paint (juce::Graphics&) override;

private:
    StentorProcessor& processor;
};

class StentorEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit StentorEditor (StentorProcessor&);
    ~StentorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
    };
    void setupKnob (Knob&, const char* paramId);

    StentorProcessor& processor;
    StentorLook look;
    StentorScope scope;
    std::array<juce::TextButton, 4> presetButtons;
    Knob stack, spread, bass, treble, crush, mix, output;
    juce::TextButton autoButton;
    std::unique_ptr<juce::ButtonParameterAttachment> autoAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StentorEditor)
};
