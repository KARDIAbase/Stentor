// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 KARDIAbase
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

// 同じ音を N 個重ねて割るエフェクト。流れ：小音の持ち上げ → 重ねる → 低音・高音 → 切る → 粗さ → Mix → 出力。
class StentorProcessor final : public juce::AudioProcessor
{
public:
    StentorProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return maxSpreadMs * 0.001; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState params;

    // --- プリセット（Mix と出力は変えない。音量が急に変わらないように）---
    struct Preset { const char* name; float stack, spread, bass, treble, crush; };
    static const std::array<Preset, 4> presets;
    void applyPreset (const Preset&);
    bool matchesPreset (const Preset&) const;

    // --- 画面の波形用。音のスレッドが書き、画面のスレッドが読む ---
    static constexpr int scopeSize = 256;
    struct ScopeColumn { std::atomic<float> low { 0.0f }, high { 0.0f }, clipped { 0.0f }; };
    std::array<ScopeColumn, scopeSize> scope;
    std::atomic<int> scopePos { 0 };            // 次に書く列（＝いちばん古い列）

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    struct Taps { float spread = 0.0f; std::array<int, 16> delay {}; };
    Taps makeTaps (float spreadMs) const;
    void updateToneFilters (float bassDb, float trebleDb);
    static float autoGain (float peak);
    void processChunk (juce::AudioBuffer<float>&);

    static constexpr int maxChannels = 2;
    static constexpr int maxTaps = 16;          // ずらしのときに並べる「重ね」の本数
    static constexpr float maxSpreadMs = 20.0f;

    // パラメータ（ID は保存データに残るので変えない）
    std::atomic<float>* stackParam  = nullptr;
    std::atomic<float>* spreadParam = nullptr;
    std::atomic<float>* bassParam   = nullptr;
    std::atomic<float>* trebleParam = nullptr;
    std::atomic<float>* autoLevelParam = nullptr;
    std::atomic<float>* crushParam  = nullptr;
    std::atomic<float>* mixParam    = nullptr;
    std::atomic<float>* outputParam = nullptr;

    double currentSampleRate = 44100.0;

    // 入力をためておく輪（ずらしに使う）
    std::array<std::vector<float>, maxChannels> history;
    int historySize = 0;
    int writePos = 0;

    juce::AudioBuffer<float> dryBuffer;
    std::array<juce::dsp::IIR::Filter<float>, maxChannels> bassFilters, trebleFilters;
    float lastBassDb = -1.0f, lastTrebleDb = -1.0f;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> stackSmoothed;
    juce::SmoothedValue<float> autoSmoothed, crushSmoothed, mixSmoothed, outputSmoothed;
    float envelope = 0.0f, envelopeRelease = 0.0f;   // 入力のピークを追いかける値（小音も割る）

    // ずらしの並び。変わったら currentTaps から nextTaps へ切り替える
    Taps currentTaps, nextTaps;
    float tapFade = 1.0f, tapFadeStep = 0.001f;

    // 粗さ：今つづけている値と、次に取り直すまでの進み
    std::array<float, maxChannels> crushHeld {};
    float crushPhase = 0.0f;

    // 波形の1列ぶんを集める途中の値
    int scopeColumnLength = 512, scopeCount = 0, scopeClipped = 0;
    float scopeLow = 0.0f, scopeHigh = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StentorProcessor)
};
