// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 KARDIAbase
#include "PluginEditor.h"

namespace
{
    juce::String jp (const char* utf8) { return juce::String::fromUTF8 (utf8); }

    const juce::Colour background { 0xff121212 };
    const juce::Colour panel      { 0xff1c1b1a };
    const juce::Colour line       { 0xff34312e };
    const juce::Colour text       { 0xffd8d2c8 };
    const juce::Colour dim        { 0xff9a938a };
    const juce::Colour lamp       { 0xffe8a040 };

    juce::Font uiFont (float height, bool bold = false)
    {
        return juce::Font (juce::FontOptions ("Yu Gothic UI", height, bold ? juce::Font::bold : juce::Font::plain));
    }
}

//==============================================================================
StentorLook::StentorLook()
{
    setDefaultSansSerifTypefaceName ("Yu Gothic UI");
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, dim);
    setColour (juce::TextEditor::backgroundColourId, background);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::highlightColourId, lamp.withAlpha (0.4f));
    setColour (juce::TextEditor::focusedOutlineColourId, lamp);
}

void StentorLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                  float startAngle, float endAngle, juce::Slider& slider)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
    const float radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto centre = area.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    juce::Path track, value;
    track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
    value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, angle, true);
    const juce::PathStrokeType stroke (3.0f);
    g.setColour (line);
    g.strokePath (track, stroke);
    g.setColour (lamp);
    g.strokePath (value, stroke);

    const float body = radius - 5.0f;
    g.setColour (slider.isMouseOverOrDragging() ? line.brighter (0.15f) : line);
    g.fillEllipse (juce::Rectangle<float> (body * 2.0f, body * 2.0f).withCentre (centre));
    g.setColour (text);
    g.drawLine ({ centre.getPointOnCircumference (body * 0.45f, angle),
                  centre.getPointOnCircumference (body - 2.0f, angle) }, 2.0f);
}

void StentorLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto area = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (b.getToggleState() ? lamp : (over || down ? line : panel));
    g.fillRoundedRectangle (area, 2.0f);
    g.setColour (b.getToggleState() ? lamp : line);
    g.drawRoundedRectangle (area, 2.0f, 1.0f);
}

void StentorLook::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setColour (b.getToggleState() ? background : text);
    g.setFont (uiFont (14.0f, b.getToggleState()));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}

//==============================================================================
void StentorScope::paint (juce::Graphics& g)
{
    g.fillAll (panel);

    const float w = (float) getWidth(), h = (float) getHeight();
    const float mid = h * 0.5f, half = h * 0.5f - 5.0f;
    constexpr int size = StentorProcessor::scopeSize;
    const float columnWidth = w / (float) size;

    g.setColour (line);
    g.fillRect (0.0f, mid - half, w, 1.0f);
    g.fillRect (0.0f, mid + half, w, 1.0f);

    // 左が古く、右が新しい
    const int start = processor.scopePos.load();
    float clippedSum = 0.0f;
    int sounding = 0;
    for (int i = 0; i < size; ++i)
    {
        const auto& c = processor.scope[(size_t) ((start + i) % size)];
        const float low = c.low, high = c.high, clipped = c.clipped;
        if (high - low > 0.001f && i >= size * 2 / 3)      // 割合は最近の約 1 秒ぶん
        {
            clippedSum += clipped;
            ++sounding;
        }
        const float top = mid - high * half;
        g.setColour (dim.withAlpha (0.55f).interpolatedWith (lamp, juce::jmin (1.0f, clipped * 1.5f)));
        g.fillRect ((float) i * columnWidth, top, columnWidth + 0.5f, juce::jmax (1.0f, (high - low) * half));
    }

    // 文字が波形に埋もれないよう、下に暗い板を敷く
    const float stack = processor.params.getRawParameterValue ("stack")->load();
    const auto big = juce::Rectangle<int> (6, 8, 124, 58);
    g.setColour (background.withAlpha (0.82f));
    g.fillRoundedRectangle (big.toFloat(), 2.0f);
    g.setColour (text);
    g.setFont (uiFont (40.0f, true));
    g.drawText (jp ("×") + juce::String (juce::roundToInt (stack)), big.withHeight (40), juce::Justification::centred);
    g.setColour (dim);
    g.setFont (uiFont (13.0f));
    g.drawText ("+" + juce::String (juce::Decibels::gainToDecibels (stack), 1) + " dB",
                big.withTop (big.getY() + 38), juce::Justification::centred);

    const int percent = sounding > 0 ? juce::roundToInt (100.0f * clippedSum / (float) sounding) : 0;
    const auto rate = juce::Rectangle<int> (getWidth() - 84, 8, 78, 22);
    g.setColour (background.withAlpha (0.82f));
    g.fillRoundedRectangle (rate.toFloat(), 2.0f);
    g.setColour (percent > 0 ? lamp : dim);
    g.setFont (uiFont (14.0f, true));
    g.drawText (jp ("割れ ") + juce::String (percent) + "%", rate, juce::Justification::centred);
}

//==============================================================================
StentorEditor::StentorEditor (StentorProcessor& p)
    : AudioProcessorEditor (p), processor (p), scope (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (scope);

    for (size_t i = 0; i < presetButtons.size(); ++i)
    {
        auto& b = presetButtons[i];
        b.setButtonText (jp (StentorProcessor::presets[i].name));
        b.onClick = [this, i] { processor.applyPreset (StentorProcessor::presets[i]); };
        addAndMakeVisible (b);
    }

    setupKnob (stack, "stack");
    setupKnob (spread, "spread");
    setupKnob (bass, "bass");
    setupKnob (treble, "treble");
    setupKnob (crush, "crush");
    setupKnob (mix, "mix");
    setupKnob (output, "output");

    autoButton.setButtonText (jp ("小音も割る"));
    autoButton.setClickingTogglesState (true);
    addAndMakeVisible (autoButton);
    autoAttachment = std::make_unique<juce::ButtonParameterAttachment> (*processor.params.getParameter ("autolevel"), autoButton);

    sendLookAndFeelChange();   // 数値の欄にも、この画面の見た目を行き渡らせる
    setSize (560, 284);
    timerCallback();
    startTimerHz (30);
}

StentorEditor::~StentorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void StentorEditor::setupKnob (Knob& k, const char* paramId)
{
    auto* param = processor.params.getParameter (paramId);
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 18);
    k.slider.setTextValueSuffix (param->getLabel().isEmpty() ? juce::String() : " " + param->getLabel());
    k.attachment = std::make_unique<juce::SliderParameterAttachment> (*param, k.slider);
    k.slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    k.label.setText (param->getName (32), juce::dontSendNotification);
    k.label.setFont (uiFont (13.0f));
    k.label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
}

void StentorEditor::timerCallback()
{
    scope.repaint();
    for (size_t i = 0; i < presetButtons.size(); ++i)
        presetButtons[i].setToggleState (processor.matchesPreset (StentorProcessor::presets[i]), juce::dontSendNotification);
}

void StentorEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
}

void StentorEditor::resized()
{
    auto area = getLocalBounds().reduced (6);
    scope.setBounds (area.removeFromTop (112));
    area.removeFromTop (4);

    auto layoutRow = [] (juce::Rectangle<int> row, std::initializer_list<juce::Component*> items)
    {
        int left = (int) items.size();
        for (auto* c : items)
        {
            c->setBounds (row.removeFromLeft ((row.getWidth() - 4 * (left - 1)) / left));
            row.removeFromLeft (4);
            --left;
        }
    };
    layoutRow (area.removeFromTop (26), { &presetButtons[0], &presetButtons[1], &presetButtons[2], &presetButtons[3] });
    area.removeFromTop (4);
    layoutRow (area.removeFromBottom (26), { &autoButton });
    area.removeFromBottom (4);

    for (auto* k : { &stack, &spread, &bass, &treble, &crush, &mix, &output })
    {
        auto cell = area.removeFromLeft (548 / 7);
        k->label.setBounds (cell.removeFromTop (18));
        k->slider.setBounds (cell);
    }
}
