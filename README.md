# Stentor

同じ音をひたすら重ねて割る、音MAD・ネタ動画用の VST3 エフェクトです。無料で使えます。
（A free VST3 effect that stacks the same sound up to 1000 times and hard-clips it. Windows, 64-bit.）

![Stentor の画面](docs/ui.png)

ダウンロード：<https://github.com/KARDIAbase/Stentor/releases>

**急に大きな音が出ます。最初は必ず音量を下げてください。**

## 入れ方
1. zip を展開し、`Stentor.vst3` を**フォルダごと** `C:\Program Files\Common Files\VST3\` にコピーします。
2. DAW を開き直し、プラグインを再スキャンします。
3. 音のトラックに Stentor を挿します。

消すときは、コピーした `Stentor.vst3` のフォルダを削除します。

## 使い方
プリセットを押してから、「重ねる数」を回すのが早道です。つまみはダブルクリックで最初の値に戻ります。

| つまみ | はたらき |
|---|---|
| 重ねる数 | ×1〜×1000。多いほど割れる |
| ずらし | 重ねる音を最大 20 ms の中に散らす |
| 低音・高音 | 割る前に最大 +24 dB |
| 粗さ | 低音質の動画のようにジャリジャリさせる |
| Mix | 元の音と混ぜる割合。100 % で割れた音だけ |
| 出力 | 最後の音量。0 dB より大きな音は出ない |
| 小音も割る | 小さい音を持ち上げてから割る |

## 動作環境
- 64bit の Windows で動く、VST3 対応の DAW
- 確かめたのは Windows 11 と REAPER だけです。ほかの環境では動かないことがあります。

## ライセンス
Copyright (C) 2026 KARDIAbase

GNU Affero General Public License version 3（AGPL-3.0-only）です。全文は `LICENSE.txt`、使っている部品のライセンスは `THIRD_PARTY.txt` にあります。無保証です。
Stentor で作った音や動画には、このライセンスは及びません。自由に使ってください。

ソースコードは <https://github.com/KARDIAbase/Stentor> と、配布 zip の `source` フォルダにあります。JUCE 9.0.7 は改造せずに使っていて、ソースは <https://github.com/juce-framework/JUCE/tree/9.0.7> にあります。

## 自分でビルドする
Visual Studio 2022（C++）と CMake 3.22 以上、JUCE 9.0.7 が必要です。
```
git clone --branch 9.0.7 --depth 1 https://github.com/juce-framework/JUCE.git
cmake -B build -G "Visual Studio 17 2022" -A x64 -DSTENTOR_JUCE_DIR=<JUCE のフォルダ>
cmake --build build --config Release --target Stentor_VST3
```
VST is a registered trademark of Steinberg Media Technologies GmbH.
