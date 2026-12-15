#!/usr/bin/env python3
"""Import the user-provided lobby track without modifying its PCM samples."""

import sys
import wave
from pathlib import Path

from audio_rights import USER_CALM_ARTIST, USER_CALM_COPYRIGHT, USER_CALM_ORIGIN, write_wav

ROOT = Path(__file__).resolve().parents[1]


def main() -> None:
    source = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "calm.wav"
    target = ROOT / "assets/audio/tracks/calm.wav"
    with wave.open(str(source), "rb") as audio:
        if audio.getcomptype() != "NONE" or audio.getsampwidth() != 2 or audio.getnchannels() not in (1, 2):
            raise ValueError("calm.wav must be uncompressed 16-bit PCM mono or stereo")
        channels, rate = audio.getnchannels(), audio.getframerate()
        pcm = audio.readframes(audio.getnframes())
    write_wav(target, channels, rate, pcm, "calm", "tools/import_calm.py",
              artist=USER_CALM_ARTIST, copyright_line=USER_CALM_COPYRIGHT, origin=USER_CALM_ORIGIN)


if __name__ == "__main__":
    main()
