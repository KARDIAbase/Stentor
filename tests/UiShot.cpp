// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 KARDIAbase
// Stentor の画面を PNG に書き出す。使い方: StentorUiShot <出力.png> [プリセット番号 0〜3] [tone]
// tone を付けると、高音 +12 dB・粗さ 50 %・小音も割るオフで書き出す。
// 書き出す前に、VST3 の層を通さず本体だけで「約束より大きなブロック」も確かめる（だめなら 3 で終わる）。
#include "../Source/PluginEditor.h"

static bool oversizedBlockIsProcessed()
{
    StentorProcessor p;                       // 既定は ×10、出力 -6 dB。0.1 を入れると約 0.5
    p.params.getParameter ("autolevel")->setValueNotifyingHost (0.0f);
    p.prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> big (2, 2000);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < big.getNumSamples(); ++i)
            big.setSample (ch, i, 0.1f);
    juce::MidiBuffer midi;
    p.processBlock (big, midi);
    return big.findMinMax (0, 0, 2000).getStart() > 0.49f && big.findMinMax (1, 0, 2000).getStart() > 0.49f;
}

int main (int argc, char* argv[])
{
    if (argc < 2)
        return 2;
    juce::ScopedJuceInitialiser_GUI juceInit;
    if (! oversizedBlockIsProcessed())
        return 3;

    StentorProcessor processor;
    if (argc > 2)
        processor.applyPreset (StentorProcessor::presets.at ((size_t) juce::String (argv[2]).getIntValue()));

    if (argc > 3)
    {
        processor.params.getParameter ("treble")->setValueNotifyingHost (0.5f);
        processor.params.getParameter ("crush")->setValueNotifyingHost (0.5f);
        processor.params.getParameter ("autolevel")->setValueNotifyingHost (0.0f);
    }

    // 減衰する音を 0.5 秒おきに鳴らして、波形を流す
    processor.prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    for (int start = 0; start < 48000 * 4; start += 512)
    {
        for (int i = 0; i < 512; ++i)
        {
            const float t = (float) (start + i) / 48000.0f;
            const float v = 0.4f * std::exp (-7.0f * std::fmod (t, 0.5f)) * std::sin (juce::MathConstants<float>::twoPi * 180.0f * t);
            buf.setSample (0, i, v);
            buf.setSample (1, i, v);
        }
        processor.processBlock (buf, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
    juce::File file (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1])));
    file.deleteFile();
    juce::FileOutputStream out (file);
    const bool ok = out.openedOk() && juce::PNGImageFormat().writeImageToStream (image, out);
    editor.reset();
    return ok ? 0 : 1;
}
