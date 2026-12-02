#!/usr/bin/env python3
"""Builds THIRD-PARTY-NOTICES.txt for Stable Jubelle (GPL-3.0) from the licence
files kept in the source tree. Run from the repository root:

    python3 tools/jubelle_release/make_third_party_notices.py > THIRD-PARTY-NOTICES.txt
"""
import os
import re

# (component, licence summary, files or (file, start-regex, end-regex) excerpts)
COMPONENTS = [
    ("Fraunhofer FDK AAC", "NOT INCLUDED in this version (removed; AAC is encoded with FFmpeg's own LGPL encoder)", []),
    ("FFmpeg (libavcodec, libavformat, libavutil, libswscale, libswresample)",
     "LGPL-2.1-or-later, dynamically linked. Its own LICENSE and NOTICE (with the source location of the exact build) are installed next to the libraries (bin/ffmpeg on Windows, the app's Frameworks on macOS)", []),
    ("Qt 6", "LGPL-3.0 (used under the LGPL / GPL-3.0; dynamically linked). Source: https://download.qt.io/official_releases/qt/", []),
    ("KDDockWidgets", "GPL-2.0 or GPL-3.0 (used under GPL-3.0)", ["src/framework/dockwindow/thirdparty/KDDockWidgets/LICENSE.txt"]),
    ("FluidSynth 2.3.3", "LGPL-2.1-or-later", ["src/framework/audio/thirdparty/fluidsynth/fluidsynth-2.3.3/LICENSE"]),
    ("LAME", "LGPL-2.0-or-later", ["src/framework/audio/thirdparty/lame/LICENSE"]),
    ("FLAC 1.4.3", "BSD-3-Clause (libFLAC)", ["src/framework/audio/thirdparty/flac/flac-1.4.3/COPYING.Xiph"]),
    ("Opus 1.5.2", "BSD-3-Clause", ["src/framework/audio/thirdparty/opus/opus-1.5.2/COPYING"]),
    ("libopusenc 0.2.1", "BSD-3-Clause", ["src/framework/audio/thirdparty/opusenc/libopusenc-0.2.1/COPYING"]),
    ("dr_libs (dr_flac, dr_mp3, dr_wav)", "Public domain (Unlicense) or MIT-0",
     [("src/framework/audio/thirdparty/dr_libs/dr_flac.h", r"This software is available as a choice", r"\*/\s*$")]),
    ("stb_vorbis", "MIT or public domain",
     [("src/framework/audio/thirdparty/stb/stb_vorbis.c", r"This software is available under 2 licenses", r"\*/\s*$")]),
    ("FreeType 2.14.1", "FreeType License (FTL)", ["src/framework/draw/thirdparty/freetype/freetype-2.14.1/docs/FTL.TXT"]),
    ("HarfBuzz", "Old MIT licence. Fetched at build time; licence text: https://github.com/harfbuzz/harfbuzz/blob/main/COPYING", []),
    ("pugixml", "MIT", [("src/framework/global/thirdparty/pugixml/pugixml.hpp", r"Copyright \(c\) 2006", r"\*/\s*$")]),
    ("picojson", "BSD-2-Clause", [("src/framework/global/thirdparty/picojson/picojson.h", r"Copyright 2009", r"\*/\s*$")]),
    ("utfcpp", "BSL-1.0", ["src/framework/global/thirdparty/utfcpp/LICENSE"]),
    ("kors_async", "MIT", ["src/framework/global/thirdparty/kors_async/LICENSE"]),
    ("kors_logger", "MIT", ["src/framework/global/thirdparty/kors_logger/LICENSE"]),
    ("kors_modularity", "MIT", ["src/framework/global/thirdparty/kors_modularity/LICENSE"]),
    ("kors_msgpack", "MIT", ["src/framework/global/thirdparty/kors_msgpack/LICENSE"]),
    ("kors_profiler", "MIT", ["src/framework/global/thirdparty/kors_profiler/LICENSE"]),
    ("kors_rpcqueue", "MIT", ["src/framework/global/thirdparty/kors_rpcqueue/LICENSE"]),
    ("dtl", "BSD-3-Clause", ["thirdparty/dtl/COPYING"]),
    ("intervaltree", "MIT", ["thirdparty/intervaltree/LICENSE"]),
    ("rtf2html", "LGPL-2.1-or-later", []),
    ("liblouis", "LGPL-2.1-or-later (library)", ["src/braille/thirdparty/liblouis/License.md"]),
    ("BeatRoot (MIDI import)", "GPL-2.0-or-later (used under GPL-3.0)", []),
    ("libmei", "From the Verovio/libmei project; distributed as part of this GPL-3.0 program", []),
    ("Steinberg VST 3 SDK 3.7.12", "GPL-3.0 option of Steinberg's dual licence (fetched at build time)", []),
    ("Steinberg ASIO SDK (Windows)", "GPL-3.0 option of Steinberg's dual licence (fetched at build time)", []),
    ("Bravura, Petaluma (Steinberg)", "SIL Open Font License 1.1", ["fonts/bravura/OFL.txt"]),
    ("Leland, Edwin (MuseScore Ltd)", "SIL Open Font License 1.1", ["fonts/leland/LICENSE.txt", "fonts/edwin/LICENSE.txt"]),
    ("MuseJazz", "SIL Open Font License 1.1", ["fonts/musejazz/OFL.txt"]),
    ("Leipzig", "SIL Open Font License 1.1", ["fonts/leipzig/OFL.txt"]),
    ("Finale Maestro, Finale Broadway (MakeMusic)", "SIL Open Font License 1.1", ["fonts/finalemaestro/OFL.txt", "fonts/finalebroadway/OFL.txt"]),
    ("Sebastian", "SIL Open Font License 1.1", ["fonts/sebastian/OFL.txt"]),
    ("Eugene", "SIL Open Font License 1.1", ["fonts/eugene/LICENSE.txt"]),
    ("Campania", "SIL Open Font License 1.1", ["fonts/campania/LICENSE"]),
    ("FreeSerif, FreeSans (GNU FreeFont)", "GPL-3.0-or-later with the font exception", []),
    ("MScore, mscoreTab, mscore-BC (MuseScore)", "GPL with the font exception, as distributed with MuseScore Studio", []),
    ("MS Basic SoundFont", "MIT", ["share/sound/MS Basic_License.md"]),
    ("FluidR3Mono SoundFont", "MIT", ["share/sound/FluidR3Mono_License.md"]),
]

LONG_TEXTS = [
    ("GNU Lesser General Public License, version 2.1 (FluidSynth, rtf2html, liblouis, FFmpeg)", "thirdparty/rtf2html/COPYING.LESSER"),
]


def excerpt(path, start, end):
    with open(path, encoding="utf-8", errors="replace") as f:
        lines = f.read().splitlines()
    out, on = [], False
    for line in lines:
        if not on and re.search(start, line):
            on = True
        if on:
            if re.search(end, line) and out:
                break
            out.append(line.rstrip(" */").rstrip())
    return "\n".join(out).strip()


def main():
    print("THIRD-PARTY NOTICES: Jubelle (Stable, based on MuseScore Studio 4.7.7)")
    print("=" * 72)
    print("Jubelle as a whole is licensed under the GNU General Public License,")
    print("version 3 (see LICENSE.txt). Its complete source code is published at")
    print("https://github.com/nlinemusic/stavelle for every release tag.")
    print("Jubelle is based on MuseScore Studio, Copyright (C) 1999-2026 MuseScore")
    print("Limited and others. It includes the components listed below, each")
    print("under its own licence.\n")
    for name, summary, sources in COMPONENTS:
        print("-" * 72)
        print(f"{name}\nLicence: {summary}\n")
        for src in sources:
            if isinstance(src, tuple):
                path, start, end = src
                text = excerpt(path, start, end)
            else:
                path = src
                with open(path, encoding="utf-8", errors="replace") as f:
                    text = f.read().strip()
            print(text + "\n")
    for title, path in LONG_TEXTS:
        print("=" * 72)
        print(title + "\n")
        with open(path, encoding="utf-8", errors="replace") as f:
            print(f.read().strip() + "\n")


if __name__ == "__main__":
    main()
