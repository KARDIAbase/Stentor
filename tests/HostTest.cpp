// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 KARDIAbase
// できあがった Stentor.vst3 をホストのように読み込み、音を通して確かめる。
// 使い方: StentorHostTest <Stentor.vst3 のパス>   全部通れば 0 で終わる。
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>
#include <complex>
#include <map>

using namespace juce;

namespace
{
    int failures = 0;

    void check (bool ok, const String& what)
    {
        std::cout << (ok ? "  OK   " : "  FAIL ") << what << std::endl;
        if (! ok)
            ++failures;
    }

    AudioProcessorParameter* findParam (AudioPluginInstance& p, const String& id)
    {
        // VST3 では ID が数字になるので、表示名で探す
        static const std::map<String, String> names {
            { "stack", String::fromUTF8 ("重ねる数") }, { "spread", String::fromUTF8 ("ずらし") },
            { "bass", String::fromUTF8 ("低音") }, { "treble", String::fromUTF8 ("高音") }, { "autolevel", String::fromUTF8 ("小音も割る") }, { "crush", String::fromUTF8 ("粗さ") }, { "mix", "Mix" }, { "output", String::fromUTF8 ("出力") } };
        for (auto* param : p.getParameters())
            if (param->getName (64) == names.at (id))
                return param;
        return nullptr;
    }

    void setText (AudioPluginInstance& p, const String& id, const String& text)
    {
        if (auto* param = findParam (p, id))
            param->setValueNotifyingHost (param->getValueForText (text));
        else
            check (false, "parameter " + id + " exists");
    }

    // amp（既定 0.1）の 440 Hz を 1 秒通して、最後の半分の最大値を返す
    float runSine (AudioPluginInstance& p, double sr, int block, float amp = 0.1f)
    {
        p.prepareToPlay (sr, block);
        AudioBuffer<float> buf (2, block);
        MidiBuffer midi;
        float peak = 0.0f;
        bool allFinite = true;
        const int total = (int) sr;
        for (int start = 0; start < total; start += block)
        {
            for (int i = 0; i < block; ++i)
            {
                const float v = amp * std::sin (MathConstants<float>::twoPi * 440.0f * (float) (start + i) / (float) sr);
                buf.setSample (0, i, v);
                buf.setSample (1, i, v);
            }
            p.processBlock (buf, midi);
            if (start > total / 2)
                peak = jmax (peak, buf.getMagnitude (0, block));
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < block; ++i)
                    allFinite = allFinite && std::isfinite (buf.getSample (ch, i));
        }
        p.releaseResources();
        check (allFinite, "no NaN / inf");
        return peak;
    }
}

int main (int argc, char* argv[])
{
    if (argc < 2)
    {
        std::cout << "usage: StentorHostTest <Stentor.vst3>" << std::endl;
        return 2;
    }

    ScopedJuceInitialiser_GUI juceInit;
    VST3PluginFormat format;
    OwnedArray<PluginDescription> found;
    format.findAllTypesForFile (found, String::fromUTF8 (argv[1]));
    check (found.size() == 1, "plugin found");
    if (found.isEmpty())
        return 1;

    String error;
    auto plugin = format.createInstanceFromDescription (*found[0], 48000.0, 512, error);
    check (plugin != nullptr, "plugin loads " + error);
    if (plugin == nullptr)
        return 1;

    int named = 0;
    for (auto* param : plugin->getParameters())
    {
        std::cout << "  param: " << param->getName (64) << " = " << param->getCurrentValueAsText() << std::endl;
        for (auto id : { "stack", "spread", "bass", "treble", "autolevel", "crush", "mix", "output" })
            named += findParam (*plugin, id) == param ? 1 : 0;
    }
    check (named == 8, "8 parameters by name");
    std::cout << "  name: " << plugin->getName() << std::endl;

    // 小音も割る：とても小さい音（0.02）でも ×10 で割れる。無音に近い雑音（-80 dB）は持ち上げない
    check (findParam (*plugin, "autolevel")->getValue() > 0.5f, "autolevel is on by default");
    setText (*plugin, "output", "0");
    float peak = runSine (*plugin, 48000.0, 512, 0.02f);
    std::cout << "  autolevel, quiet input 0.02: " << peak << std::endl;
    check (peak > 0.99f && peak <= 1.0f, "autolevel clips quiet input");
    peak = runSine (*plugin, 48000.0, 512, 0.0001f);
    std::cout << "  autolevel, noise floor 0.0001: " << peak << std::endl;
    check (peak < 0.01f, "autolevel leaves the noise floor alone");
    setText (*plugin, "output", "-6");

    // ここから先は、重ねる数だけの大きさを見るので切る
    setText (*plugin, "autolevel", findParam (*plugin, "autolevel")->getText (0.0f, 64));

    // 既定（×10、出力 -6 dB）：0.1×10=1.0 なので出力は約 0.5
    peak = runSine (*plugin, 48000.0, 512);
    std::cout << "  default peak " << peak << std::endl;
    check (peak > 0.45f && peak <= 0.51f, "default x10 peak ~0.5");

    // ×100、出力 0 dB：割れて ±1 に張りつく。1 は超えない
    setText (*plugin, "stack", "100");
    setText (*plugin, "output", "0");
    peak = runSine (*plugin, 48000.0, 512);
    std::cout << "  x100 peak " << peak << std::endl;
    check (peak > 0.99f && peak <= 1.0f, "x100 clips at 1.0");

    // ×1、Mix 0（元の音だけ）：入力と同じ 0.1
    setText (*plugin, "stack", "1");
    setText (*plugin, "mix", "0");
    peak = runSine (*plugin, 48000.0, 512);
    std::cout << "  dry peak " << peak << std::endl;
    check (std::abs (peak - 0.1f) < 0.005f, "mix 0 passes dry");

    setText (*plugin, "mix", "100");

    // 粗さ 100 %：1 秒に約 2000 回しか値が変わらない。0 % では毎回変わる
    for (auto crushText : { "0", "100" })
    {
        setText (*plugin, "crush", crushText);
        plugin->prepareToPlay (48000.0, 4800);
        AudioBuffer<float> buf (2, 4800);
        MidiBuffer midi;
        int changes = 0;
        for (int b = 0; b < 2; ++b)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 4800; ++i)
                    buf.setSample (ch, i, (float) (0.1 * std::sin (0.0613 * i + 0.01)));
            plugin->processBlock (buf, midi);
        }
        for (int i = 1; i < 4800; ++i)
            changes += buf.getSample (0, i) != buf.getSample (0, i - 1) ? 1 : 0;
        std::cout << "  crush " << crushText << ": " << changes * 10 << " changes per second" << std::endl;
        check (String (crushText) == "0" ? changes > 4700 : (changes > 190 && changes < 210), "crush lowers the sample rate");
        plugin->releaseResources();
    }
    setText (*plugin, "crush", "0");

    // 高音：低い音と一緒に強く割っても、上げれば 6 kHz がはっきり大きくなる
    {
        setText (*plugin, "stack", "30");
        double level[2] {};
        for (int k = 0; k < 2; ++k)
        {
            setText (*plugin, "treble", k == 0 ? "0" : "24");
            plugin->prepareToPlay (48000.0, 4800);
            AudioBuffer<float> buf (2, 4800);
            MidiBuffer midi;
            for (int b = 0; b < 4; ++b)
            {
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < 4800; ++i)
                        buf.setSample (ch, i, (float) (0.3 * std::sin (MathConstants<double>::twoPi * 110.0 * i / 48000.0)
                                                     + 0.03 * std::sin (MathConstants<double>::twoPi * 6000.0 * i / 48000.0)));
                plugin->processBlock (buf, midi);
            }
            std::complex<double> sum;
            for (int i = 0; i < 4800; ++i)
                sum += (double) buf.getSample (0, i) * std::polar (1.0, -MathConstants<double>::twoPi * 6000.0 * i / 48000.0);
            level[k] = std::abs (sum) / 2400.0;
            plugin->releaseResources();
        }
        std::cout << "  6 kHz level, treble 0: " << level[0] << ", 24: " << level[1] << std::endl;
        check (level[1] > level[0] * 4.0, "treble brings highs out after clipping");
        setText (*plugin, "treble", "0");
    }

    // 全部最大：低音・高音・粗さ・ずらし。1 を超えない
    setText (*plugin, "stack", "1000");
    setText (*plugin, "spread", "20");
    setText (*plugin, "bass", "24");
    setText (*plugin, "treble", "24");
    setText (*plugin, "crush", "100");
    peak = runSine (*plugin, 44100.0, 256);
    std::cout << "  max peak " << peak << ", latency " << plugin->getLatencySamples() << std::endl;
    check (peak > 0.9f && peak <= 1.0f, "all max stays <= 1.0");
    check (plugin->getLatencySamples() == 0, "no latency");

    setText (*plugin, "bass", "0");
    setText (*plugin, "treble", "0");
    setText (*plugin, "crush", "0");

    // 鳴らしながら「ずらし」を動かしても、波形が飛ばない（プチッと鳴らない）
    {
        setText (*plugin, "stack", "2");
        plugin->prepareToPlay (48000.0, 512);
        AudioBuffer<float> buf (2, 512);
        MidiBuffer midi;
        float last = 0.0f, jump = 0.0f;
        for (int b = 0; b < 60; ++b)
        {
            setText (*plugin, "spread", b % 20 < 10 ? "2" : "15");
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 512; ++i)
                    buf.setSample (ch, i, 0.1f * std::sin (MathConstants<float>::twoPi * 100.0f * (float) (b * 512 + i) / 48000.0f));
            plugin->processBlock (buf, midi);
            for (int i = 0; i < 512; ++i)
            {
                if (b > 0)
                    jump = jmax (jump, std::abs (buf.getSample (0, i) - last));
                last = buf.getSample (0, i);
            }
        }
        std::cout << "  largest step while moving spread " << jump << std::endl;
        check (jump < 0.01f, "no click while moving spread");
        plugin->releaseResources();
    }

    // 「ずらし」で特定の高さの音が目立たない（レーザーのような音にならない）。
    // 短いパルスを通し、全部の重ねがそろう高さ（1.0 = 完全にそろう）を探す
    for (auto mixText : { "100", "50" })
    {
        setText (*plugin, "stack", "16");
        setText (*plugin, "spread", "12");
        setText (*plugin, "mix", mixText);
        plugin->prepareToPlay (48000.0, 2048);
        AudioBuffer<float> buf (2, 2048);
        MidiBuffer midi;
        buf.clear();
        plugin->processBlock (buf, midi);   // Mix などが落ち着くまで待つ
        buf.clear();
        plugin->processBlock (buf, midi);
        buf.clear();
        buf.setSample (0, 0, 0.01f);
        buf.setSample (1, 0, 0.01f);
        plugin->processBlock (buf, midi);
        double dc = 0.0, strongest = 0.0;
        for (int i = 0; i < 2048; ++i)
            dc += buf.getSample (0, i);
        for (double f = 200.0; f < 16000.0; f += 10.0)
        {
            std::complex<double> sum;
            for (int i = 0; i < 700; ++i)
                sum += (double) buf.getSample (0, i) * std::polar (1.0, -MathConstants<double>::twoPi * f * i / 48000.0);
            strongest = jmax (strongest, std::abs (sum) / dc);
        }
        std::cout << "  strongest pitch at spread 12 ms, mix " << mixText << ": " << strongest << std::endl;
        check (dc > 0.01 && strongest < 0.65, "spread has no pitched ring");
        plugin->releaseResources();
    }
    setText (*plugin, "mix", "100");

    // 「ずらし」を動かしている間も音程が動かない。
    // 音程が一定のサイン波なら y[n+1] + y[n-1] - 2cos(w)y[n] は 0 になる
    {
        setText (*plugin, "stack", "2");
        setText (*plugin, "spread", "2");
        plugin->prepareToPlay (48000.0, 512);
        AudioBuffer<float> buf (2, 512);
        MidiBuffer midi;
        const double w = MathConstants<double>::twoPi * 1000.0 / 48000.0;
        double y1 = 0.0, y2 = 0.0, bend = 0.0;
        for (int b = 0; b < 60; ++b)
        {
            setText (*plugin, "spread", b % 20 < 10 ? "2" : "15");
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 512; ++i)
                    buf.setSample (ch, i, (float) (0.1 * std::sin (w * (b * 512 + i))));
            plugin->processBlock (buf, midi);
            for (int i = 0; i < 512; ++i)
            {
                const double y = buf.getSample (0, i);
                if (b > 3)
                    bend = jmax (bend, std::abs (y + y2 - 2.0 * std::cos (w) * y1));
                y2 = y1;
                y1 = y;
            }
        }
        std::cout << "  pitch bend while moving spread " << bend << std::endl;
        check (bend < 0.0002, "no pitch sweep while moving spread");
        plugin->releaseResources();
    }

    // 状態の保存と読み戻し
    setText (*plugin, "stack", "1000");
    MemoryBlock state;
    plugin->getStateInformation (state);
    setText (*plugin, "stack", "5");
    plugin->setStateInformation (state.getData(), (int) state.getSize());
    const auto stackText = findParam (*plugin, "stack")->getCurrentValueAsText();
    std::cout << "  restored stack " << stackText << std::endl;
    check (stackText.contains ("1000"), "state restores stack");

    // 専用の画面が、VST3 の状態で開いて閉じられる
    {
        std::unique_ptr<AudioProcessorEditor> editor (plugin->createEditorAndMakeActive());
        check (editor != nullptr && editor->getWidth() > 0, "editor opens");
        if (editor != nullptr)
            std::cout << "  editor " << editor->getWidth() << " x " << editor->getHeight() << std::endl;
    }

    plugin.reset();
    std::cout << (failures == 0 ? "ALL PASSED" : String (failures) + " FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
