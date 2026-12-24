// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 KARDIAbase
// 音を本体に通しながら、その瞬間の画面を1コマずつ PNG に書き出す（紹介用の動画・音・画像を作るため）。
// 使い方: StentorMovie <入力.f32> <出力.f32> <設定.txt> [画像のフォルダ [last]]   last を付けると最後の1コマだけ書き出す
// 音は 48 kHz・ステレオ・32bit float を左右交互に並べただけのもの。30 コマ/秒（1コマ 1600 サンプル）。
// 設定.txt は1行が1コマ。ID=値 を空白で区切る（例: stack=10 crush=80）。書かなかったつまみは前のまま。
#include "../Source/PluginEditor.h"

int main (int argc, char* argv[])
{
    if (argc < 4)
        return 2;
    juce::ScopedJuceInitialiser_GUI juceInit;
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    auto file = [&] (int i) { return cwd.getChildFile (juce::String::fromUTF8 (argv[i])); };

    juce::MemoryBlock data;
    if (! file (1).loadFileAsData (data))
        return 4;
    auto* samples = static_cast<float*> (data.getData());
    constexpr int frameLength = 1600;
    const int frames = (int) (data.getSize() / (2 * sizeof (float))) / frameLength;
    juce::StringArray lines;
    file (3).readLines (lines);

    StentorProcessor p;
    p.prepareToPlay (48000.0, frameLength);
    juce::AudioBuffer<float> buf (2, frameLength);
    juce::MidiBuffer midi;
    for (int f = 0; f < frames; ++f)
    {
        for (const auto& arg : juce::StringArray::fromTokens (lines[f], " ", {}))
        {
            if (! arg.containsChar ('='))
                continue;
            auto* param = p.params.getParameter (arg.upToFirstOccurrenceOf ("=", false, false));
            if (param == nullptr)
                return 3;
            param->setValueNotifyingHost (param->convertTo0to1 (arg.fromFirstOccurrenceOf ("=", false, false).getFloatValue()));
        }
        if (f == 0)
            p.prepareToPlay (48000.0, frameLength);     // 最初の設定から始める（なめらかな移り変わりを挟まない）

        auto* s = samples + (size_t) f * frameLength * 2;
        for (int i = 0; i < frameLength; ++i)
            for (int ch = 0; ch < 2; ++ch)
                buf.setSample (ch, i, s[i * 2 + ch]);
        p.processBlock (buf, midi);
        for (int i = 0; i < frameLength; ++i)
            for (int ch = 0; ch < 2; ++ch)
                s[i * 2 + ch] = buf.getSample (ch, i);

        if (argc > 5 ? f == frames - 1 : argc > 4)
        {
            // 画面は作り直すたびに今の状態になる（タイマーを待たなくてよい）
            std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
            const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
            const auto out = file (4).getChildFile ("f" + juce::String (f).paddedLeft ('0', 5) + ".png");
            out.deleteFile();
            juce::FileOutputStream stream (out);
            if (! stream.openedOk() || ! juce::PNGImageFormat().writeImageToStream (image, stream))
                return 1;
        }
    }
    return file (2).replaceWithData (data.getData(), (size_t) frames * frameLength * 2 * sizeof (float)) ? 0 : 5;
}
