#!/usr/bin/env python3
"""Attach Dmitry Gustenev's ownership record to the Eclipse Of Two master.

The PCM master is imported unchanged. This helper only rewrites the RIFF INFO
metadata so the shipped track and released packages carry its requested credit.
"""

from __future__ import annotations

import sys
import wave
from pathlib import Path

from audio_rights import ECLIPSE_COPYRIGHT, ECLIPSE_RIGHTS_HOLDER_LATIN, write_wav


def main() -> int:
    if len(sys.argv) != 2:
        print("usage: tools/import_eclipse_of_two.py assets/audio/tracks/Eclipse Of Two.wav")
        return 2
    path = Path(sys.argv[1])
    with wave.open(str(path), "rb") as source:
        if source.getcomptype() != "NONE" or source.getsampwidth() != 2:
            raise ValueError("Eclipse Of Two must be uncompressed 16-bit PCM WAV")
        channels = source.getnchannels()
        rate = source.getframerate()
        pcm = source.readframes(source.getnframes())
    write_wav(path, channels, rate, pcm, "Eclipse Of Two", "tools/import_eclipse_of_two.py",
              artist=ECLIPSE_RIGHTS_HOLDER_LATIN, copyright_line=ECLIPSE_COPYRIGHT)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
