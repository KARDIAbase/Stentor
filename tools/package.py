"""配布用の zip を作る。使い方（Stentor のフォルダで）: python tools/package.py
先に Release でビルドしておく。足りないものや、配れない状態を見つけたら止まる。
できるもの: build/dist/Stentor-<版>-win64.zip"""
import pathlib, re, subprocess, sys, zipfile

root = pathlib.Path(__file__).resolve().parent.parent
cmake = (root / "CMakeLists.txt").read_text(encoding="utf-8")
version = re.search(r"project\(Stentor VERSION ([\d.]+)\)", cmake)[1]
cache = (root / "build" / "CMakeCache.txt").read_text(encoding="utf-8", errors="replace")
found = re.search(r"^STENTOR_JUCE_DIR:\w+=(.+)$", cache, re.M)
modules = pathlib.Path(found[1]) / "modules"

# --- 使っている部品のライセンス（JUCE に入っている原文を集める。LV2 は使っていない）---
parts = {
    "JUCE 9.0.7 (AGPL-3.0-only)": "../LICENSE.md",
    "VST3 SDK": "juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt",
    "zlib": "juce_core/zip/zlib/LICENSE",
    "HarfBuzz": "juce_graphics/fonts/harfbuzz/COPYING",
    "SheenBidi": "juce_graphics/unicode/sheenbidi/LICENSE",
    "LunaSVG": "juce_graphics/drawables/lunasvg/LICENSE",
    "PlutoVG": "juce_graphics/drawables/lunasvg/plutovg/LICENSE",
    "libpng": "juce_graphics/image_formats/pnglib/LICENSE",
    "jpeglib (this software is based in part on the work of the Independent JPEG Group)": "juce_graphics/image_formats/jpglib/README",
    "libwebp": "juce_graphics/image_formats/libwebp/COPYING",
    "FLAC": "juce_audio_formats/codecs/flac/Flac Licence.txt",
    "libogg": "juce_audio_formats/codecs/ogg/COPYING",
    "libvorbis": "juce_audio_formats/codecs/vorbis/COPYING",
    "Opus": "juce_audio_formats/codecs/opus/opus/COPYING",
    "opusfile": "juce_audio_formats/codecs/opus/opusfile/COPYING",
    "libopusenc": "juce_audio_formats/codecs/opus/libopusenc/COPYING",
}
notice = "Stentor uses the following components.\n"
for name, path in parts.items():
    notice += f"\n{'=' * 78}\n{name}\n{'=' * 78}\n\n" + (modules / path).read_text(encoding="utf-8", errors="replace").strip() + "\n"

# --- 確かめる ---
problems = []
bundle = root / "build/Stentor_artefacts/Release/VST3/Stentor.vst3"
binary = (bundle / "Contents/x86_64-win/Stentor.vst3").read_bytes()
for dll in (b"MSVCP140", b"VCRUNTIME140"):
    if dll in binary:
        problems.append(f"{dll.decode()} が必要なビルドになっている（ほかの PC で動かないことがある）")
if version.encode("utf-16-le") not in binary:
    problems.append(f"VST3 の版が {version} ではない（ビルドし直す）")
licence = root / "LICENSE.txt"
if not licence.exists() or "GNU AFFERO GENERAL PUBLIC LICENSE" not in licence.read_text(encoding="utf-8"):
    problems.append("LICENSE.txt（AGPLv3 の全文）がない")
tracked = subprocess.run(["git", "ls-files", "Source", "tests", "tools/package.py", "docs", "CMakeLists.txt"],
                         cwd=root, capture_output=True, text=True, encoding="utf-8", check=True).stdout.split()
if subprocess.run(["git", "status", "--porcelain", "--", "Source", "tests", "tools/package.py", "docs", "CMakeLists.txt", "README.md"],
                  cwd=root, capture_output=True, text=True, check=True).stdout.strip():
    problems.append("コミットしていない変更がある（zip のソースと VST3 が食い違う）")
if problems:
    print("zip は作っていません：\n- " + "\n- ".join(problems))
    sys.exit(1)

# --- まとめる ---
out = root / "build/dist" / f"Stentor-{version}-win64.zip"
out.parent.mkdir(parents=True, exist_ok=True)
top = f"Stentor-{version}"
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for f in sorted(bundle.rglob("*")):
        if f.is_file():
            z.write(f, f"{top}/Stentor.vst3/{f.relative_to(bundle).as_posix()}")
    z.writestr(f"{top}/README.txt", re.sub(r"!\[.*\n\n", "", (root / "README.md").read_text(encoding="utf-8")).replace("\n", "\r\n").encode("utf-8-sig"))
    z.write(licence, f"{top}/LICENSE.txt")
    z.writestr(f"{top}/THIRD_PARTY.txt", notice)
    for f in [*tracked, "README.md", "LICENSE.txt"]:
        z.write(root / f, f"{top}/source/{f}")
print(out.relative_to(root), out.stat().st_size // 1024, "KB")
