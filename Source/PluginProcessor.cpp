// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 KARDIAbase
#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    // 日本語の文字列（ソースは UTF-8、MSVC は /utf-8）
    juce::String jp (const char* utf8) { return juce::String::fromUTF8 (utf8); }

    // 重ねる位置（0〜1、ずらし ms に掛ける）。等間隔だと、その間隔の音程が付いて
    // 金属・レーザーのような音になる。特定の高さが目立たない並びを探して決めた値で、
    // 前から何本使っても偏りにくい順。
    constexpr std::array<float, 16> tapPositions {
        0.0000f, 1.0000f, 0.7423f, 0.4442f, 0.7536f, 0.5484f, 0.1180f, 0.6063f,
        0.6092f, 0.2917f, 0.7900f, 0.2736f, 0.1891f, 0.4335f, 0.0208f, 0.2484f };
}

//                                                 名前        重ねる  ずらし  低音   高音  粗さ
const std::array<StentorProcessor::Preset, 4> StentorProcessor::presets { {
    { "定番",     10.0f,    0.0f,  0.0f,  0.0f,  0.0f },
    { "重低音",   20.0f,    0.0f, 18.0f,  0.0f,  0.0f },
    { "ザラザラ", 30.0f,    0.0f,  0.0f,  6.0f, 80.0f },
    { "限界",     1000.0f,  0.0f, 12.0f,  0.0f,  0.0f },
} };

void StentorProcessor::applyPreset (const Preset& p)
{
    auto set = [this] (const char* id, float value)
    {
        auto* param = params.getParameter (id);
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (value));
        param->endChangeGesture();
    };
    set ("stack", p.stack);
    set ("spread", p.spread);
    set ("bass", p.bass);
    set ("treble", p.treble);
    set ("autolevel", 1.0f);
    set ("crush", p.crush);
}

bool StentorProcessor::matchesPreset (const Preset& p) const
{
    auto same = [] (const std::atomic<float>* a, float b) { return std::abs (a->load() - b) < 0.05f; };
    return autoLevelParam->load() > 0.5f && same (stackParam, p.stack) && same (spreadParam, p.spread) && same (bassParam, p.bass)
        && same (trebleParam, p.treble) && same (crushParam, p.crush);
}

StentorProcessor::StentorProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "Stentor", createLayout())
{
    stackParam  = params.getRawParameterValue ("stack");
    spreadParam = params.getRawParameterValue ("spread");
    bassParam   = params.getRawParameterValue ("bass");
    trebleParam = params.getRawParameterValue ("treble");
    autoLevelParam = params.getRawParameterValue ("autolevel");
    crushParam  = params.getRawParameterValue ("crush");
    mixParam    = params.getRawParameterValue ("mix");
    outputParam = params.getRawParameterValue ("output");
}

juce::AudioProcessorValueTreeState::ParameterLayout StentorProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    NormalisableRange<float> stackRange (1.0f, 1000.0f, 1.0f);
    stackRange.setSkewForCentre (30.0f);
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "stack", 1 }, jp ("重ねる数"), stackRange, 10.0f,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int) { return jp ("×") + String (roundToInt (v)); })
            .withValueFromStringFunction ([] (const String& s) { return s.retainCharacters ("0123456789.").getFloatValue(); })));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "spread", 1 }, jp ("ずらし"), NormalisableRange<float> (0.0f, maxSpreadMs, 0.01f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("ms")));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "bass", 1 }, jp ("低音"), NormalisableRange<float> (0.0f, 24.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "treble", 1 }, jp ("高音"), NormalisableRange<float> (0.0f, 24.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "crush", 1 }, jp ("粗さ"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("%")));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "mix", 1 }, "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        AudioParameterFloatAttributes().withLabel ("%")));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "output", 1 }, jp ("出力"), NormalisableRange<float> (-24.0f, 0.0f, 0.1f), -6.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));

    layout.add (std::make_unique<AudioParameterBool> (
        ParameterID { "autolevel", 1 }, jp ("小音も割る"), true,
        AudioParameterBoolAttributes()
            .withStringFromValueFunction ([] (bool v, int) { return v ? jp ("オン") : jp ("オフ"); })
            .withValueFromStringFunction ([] (const String& s) { return s == jp ("オン") || s.equalsIgnoreCase ("on"); })));

    return layout;
}

bool StentorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void StentorProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    // ずらしの最大が入る長さ
    const int maxSpreadSamples = (int) std::ceil (maxSpreadMs * 0.001 * sampleRate);
    historySize = maxSpreadSamples + 4;
    for (auto& h : history)
        h.assign ((size_t) historySize, 0.0f);
    writePos = 0;

    dryBuffer.setSize (maxChannels, samplesPerBlock, false, false, true);

    lastBassDb = lastTrebleDb = -1.0f;
    updateToneFilters (bassParam->load(), trebleParam->load());
    for (auto* filters : { &bassFilters, &trebleFilters })
        for (auto& f : *filters)
            f.reset();

    stackSmoothed.reset (sampleRate, 0.02);
    stackSmoothed.setCurrentAndTargetValue (stackParam->load());
    currentTaps = nextTaps = makeTaps (spreadParam->load());
    tapFade = 1.0f;
    tapFadeStep = (float) (1.0 / (0.03 * sampleRate));
    envelope = 0.0f;
    envelopeRelease = (float) std::exp (-1.0 / (0.3 * sampleRate));
    autoSmoothed.reset (sampleRate, 0.05);
    autoSmoothed.setCurrentAndTargetValue (autoLevelParam->load() > 0.5f ? 1.0f : 0.0f);
    crushSmoothed.reset (sampleRate, 0.05);
    crushSmoothed.setCurrentAndTargetValue (crushParam->load() * 0.01f);
    crushPhase = 0.0f;
    crushHeld.fill (0.0f);
    mixSmoothed.reset (sampleRate, 0.02);
    mixSmoothed.setCurrentAndTargetValue (mixParam->load() * 0.01f);
    outputSmoothed.reset (sampleRate, 0.02);
    outputSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outputParam->load()));

    // 画面には約 3 秒ぶんを出す
    scopeColumnLength = juce::jmax (1, (int) (sampleRate * 3.0 / scopeSize));
    scopeCount = scopeClipped = 0;
    scopeLow = scopeHigh = 0.0f;
}

StentorProcessor::Taps StentorProcessor::makeTaps (float spreadMs) const
{
    Taps taps;
    taps.spread = spreadMs;
    for (size_t k = 0; k < taps.delay.size(); ++k)
        taps.delay[k] = juce::roundToInt (tapPositions[k] * spreadMs * 0.001 * currentSampleRate);
    return taps;
}

void StentorProcessor::updateToneFilters (float bassDb, float trebleDb)
{
    // 音のスレッドでメモリを確保しないよう、係数は中身だけ書き換える
    using Coefficients = juce::dsp::IIR::ArrayCoefficients<float>;
    if (! juce::approximatelyEqual (bassDb, lastBassDb))
    {
        lastBassDb = bassDb;
        const auto c = Coefficients::makeLowShelf (currentSampleRate, 100.0f, 0.707f, juce::Decibels::decibelsToGain (bassDb));
        for (auto& f : bassFilters)
            *f.coefficients = c;
    }
    if (! juce::approximatelyEqual (trebleDb, lastTrebleDb))
    {
        lastTrebleDb = trebleDb;
        const auto c = Coefficients::makeHighShelf (currentSampleRate, 2500.0f, 0.707f, juce::Decibels::decibelsToGain (trebleDb));
        for (auto& f : trebleFilters)
            *f.coefficients = c;
    }
}

float StentorProcessor::autoGain (float peak)
{
    // 持ち上げるのは +40 dB まで。-50 dB より小さい音（無音の雑音・余韻の終わり）は、だんだん持ち上げなくする
    constexpr float lowest = 0.01f, quiet = 0.003f;
    if (peak >= 1.0f)
        return 1.0f;
    const float gain = 1.0f / juce::jmax (peak, lowest);
    return peak < quiet ? 1.0f + (gain - 1.0f) * peak / quiet : gain;
}

void StentorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    // ホストが約束より大きなブロックを渡してきても、小分けにして必ず処理する
    const int maxChunk = dryBuffer.getNumSamples();
    if (maxChunk == 0)
        return;
    for (int start = 0; start < buffer.getNumSamples(); start += maxChunk)
    {
        juce::AudioBuffer<float> chunk (buffer.getArrayOfWritePointers(), buffer.getNumChannels(),
                                        start, juce::jmin (maxChunk, buffer.getNumSamples() - start));
        processChunk (chunk);
    }
}

void StentorProcessor::processChunk (juce::AudioBuffer<float>& buffer)
{
    const int numChannels = juce::jmin (buffer.getNumChannels(), maxChannels);
    const int numSamples  = buffer.getNumSamples();

    // --- ブロックごとの設定 ---
    updateToneFilters (bassParam->load(), trebleParam->load());

    stackSmoothed.setTargetValue (stackParam->load());
    autoSmoothed.setTargetValue (autoLevelParam->load() > 0.5f ? 1.0f : 0.0f);
    mixSmoothed.setTargetValue (mixParam->load() * 0.01f);
    crushSmoothed.setTargetValue (crushParam->load() * 0.01f);
    outputSmoothed.setTargetValue (juce::Decibels::decibelsToGain (outputParam->load()));

    // --- 重ねる（×N）→ 低音・高音 ---
    // ずらし：最大 16 本を、不ぞろいな間隔（tapPositions）で 0〜ずらし ms に並べる。
    // つまみを動かしたときは、間隔を伸び縮みさせず（音程が動いてレーザーのようになる）、
    // 古い並びから新しい並びへ短く切り替える。
    const float spreadTarget = spreadParam->load();

    for (int n = 0; n < numSamples; ++n)
    {
        if (tapFade >= 1.0f && ! juce::approximatelyEqual (spreadTarget, nextTaps.spread))
        {
            currentTaps = nextTaps;
            nextTaps = makeTaps (spreadTarget);
            tapFade = 0.0f;
        }
        tapFade = juce::jmin (1.0f, tapFade + tapFadeStep);

        const float stack  = stackSmoothed.getNextValue();
        const float voices = juce::jmin (stack, (float) maxTaps);

        // 小音も割る：入力のピーク（左右の大きい方）が 0 dB になるように持ち上げてから重ねる
        envelope *= envelopeRelease;
        for (int ch = 0; ch < numChannels; ++ch)
            envelope = juce::jmax (envelope, std::abs (buffer.getSample (ch, n)));
        const float level = 1.0f + (autoGain (envelope) - 1.0f) * autoSmoothed.getNextValue();

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& h = history[(size_t) ch];
            auto past = [&h, this] (int delay)
            {
                const int i = writePos - delay;
                return h[(size_t) (i < 0 ? i + historySize : i)];
            };
            h[(size_t) writePos] = buffer.getSample (ch, n);

            // 合計の大きさは、ずらしの有無によらず stack 倍
            auto stacked = [&] (const Taps& taps)
            {
                if (taps.spread <= 0.0f)
                    return past (0) * stack;
                float sum = 0.0f;
                for (int k = 0; (float) k < voices; ++k)
                    sum += juce::jmin (1.0f, voices - (float) k) * past (taps.delay[(size_t) k]);
                return sum * stack / voices;
            };

            float v = stacked (nextTaps);
            if (tapFade < 1.0f)
                v = v * tapFade + stacked (currentTaps) * (1.0f - tapFade);

            dryBuffer.setSample (ch, n, past (0));
            buffer.setSample (ch, n, trebleFilters[(size_t) ch].processSample (bassFilters[(size_t) ch].processSample (v * level)));
        }

        writePos = (writePos + 1) % historySize;
    }

    // --- 割る ---
    for (int ch = 0; ch < numChannels; ++ch)
        juce::FloatVectorOperations::clip (buffer.getWritePointer (ch), buffer.getReadPointer (ch), -1.0f, 1.0f, numSamples);

    // --- 粗さ：同じ値を何サンプルか続けて、低いサンプリングレートの音にする（なめらかにしない）---
    const float crushRange = std::log (2000.0f / (float) currentSampleRate);   // 100 % で 2 kHz
    for (int n = 0; n < numSamples; ++n)
    {
        const float crush = crushSmoothed.getNextValue();
        crushPhase += crush > 0.0f ? std::exp (crush * crushRange) : 1.0f;
        const bool take = crush <= 0.0f || crushPhase >= 1.0f;
        if (take)
            crushPhase = crush > 0.0f ? crushPhase - std::floor (crushPhase) : 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& held = crushHeld[(size_t) ch];
            if (take)
                held = buffer.getSample (ch, n);
            buffer.setSample (ch, n, held);
        }
    }

    // --- 画面用：割った直後の波形と、割れているサンプルの数 ---
    constexpr float clipLevel = 0.999f;
    for (int n = 0; n < numSamples; ++n)
    {
        const float v = buffer.getSample (0, n);
        scopeLow  = juce::jmin (scopeLow, v);
        scopeHigh = juce::jmax (scopeHigh, v);
        scopeClipped += std::abs (v) >= clipLevel ? 1 : 0;

        if (++scopeCount >= scopeColumnLength)
        {
            const int pos = scopePos.load (std::memory_order_relaxed);
            auto& column = scope[(size_t) pos];
            column.low     = juce::jmax (-1.0f, scopeLow);
            column.high    = juce::jmin (1.0f, scopeHigh);
            column.clipped = (float) scopeClipped / (float) scopeCount;
            scopePos = (pos + 1) % scopeSize;
            scopeCount = scopeClipped = 0;
            scopeLow = scopeHigh = 0.0f;
        }
    }

    // --- Mix → 出力 → 安全リミット ---
    for (int n = 0; n < numSamples; ++n)
    {
        const float mix = mixSmoothed.getNextValue();
        const float out = outputSmoothed.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float y = (buffer.getSample (ch, n) * mix + dryBuffer.getSample (ch, n) * (1.0f - mix)) * out;
            buffer.setSample (ch, n, juce::jlimit (-1.0f, 1.0f, y));
        }
    }

    for (int ch = numChannels; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);
}

juce::AudioProcessorEditor* StentorProcessor::createEditor()
{
    return new StentorEditor (*this);
}

void StentorProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = params.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void StentorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (params.state.getType()))
            params.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new StentorProcessor();
}
