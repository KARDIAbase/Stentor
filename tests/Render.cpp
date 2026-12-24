// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 KARDIAbase
// 実際の素材を Stentor の本体に通して、結果を書き出す（割れ方を測る・聴くため）。
// 使い方: StentorRender <入力.f32> <出力.f32> [ID=値 ...]   例: stack=50 bass=12 crush=60
// ファイルは 48 kHz・ステレオ・32bit float を左右交互に並べただけのもの。
#include "../Source/PluginProcessor.h"

int main (int argc, char* argv[])
{
    if (argc < 3)
        return 2;
    juce::ScopedJuceInitialiser_GUI juceInit;
    StentorProcessor p;
    for (int i = 3; i < argc; ++i)
    {
        const juce::String arg (argv[i]);
        auto* param = p.params.getParameter (arg.upToFirstOccurrenceOf ("=", false, false));
        if (param == nullptr)
            return 3;
        param->setValueNotifyingHost (param->convertTo0to1 (arg.fromFirstOccurrenceOf ("=", false, false).getFloatValue()));
    }

    const auto cwd = juce::File::getCurrentWorkingDirectory();
    juce::MemoryBlock data;
    if (! cwd.getChildFile (juce::String::fromUTF8 (argv[1])).loadFileAsData (data))
        return 4;
    auto* samples = static_cast<float*> (data.getData());
    const int frames = (int) (data.getSize() / (2 * sizeof (float)));

    p.prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    for (int start = 0; start < frames; start += 512)
    {
        const int count = juce::jmin (512, frames - start);
        buf.setSize (2, count, false, false, true);
        for (int i = 0; i < count; ++i)
            for (int ch = 0; ch < 2; ++ch)
                buf.setSample (ch, i, samples[(start + i) * 2 + ch]);
        p.processBlock (buf, midi);
        for (int i = 0; i < count; ++i)
            for (int ch = 0; ch < 2; ++ch)
                samples[(start + i) * 2 + ch] = buf.getSample (ch, i);
    }
    return cwd.getChildFile (juce::String::fromUTF8 (argv[2])).replaceWithData (data.getData(), data.getSize()) ? 0 : 5;
}
