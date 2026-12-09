import csv
import os
import struct
import wave
from pathlib import Path

import pytest


SOURCE = os.environ.get("MIXAURA_SOURCE_WAV")
OUTPUT_DIR = Path(os.environ.get("MIXAURA_OUTPUT_DIR", "test_audio/provided_voice"))


def read_pcm(path):
    with wave.open(str(path), "rb") as wav:
        assert wav.getcomptype() == "NONE"
        assert wav.getsampwidth() == 2
        channels = wav.getnchannels()
        frames = wav.getnframes()
        raw = wav.readframes(frames)
        values = struct.unpack("<" + "h" * (frames * channels), raw)
        return {
            "rate": wav.getframerate(),
            "channels": channels,
            "frames": frames,
            "samples": values,
        }


@pytest.fixture(scope="module")
def audio_triplet():
    if not SOURCE:
        pytest.skip("Set MIXAURA_SOURCE_WAV to the preserved original WAV.")
    original_path = Path(SOURCE)
    natural_path = OUTPUT_DIR / "correction_natural_chromatic.wav"
    aggressive_path = OUTPUT_DIR / "correction_aggressive_chromatic.wav"
    for path in (original_path, natural_path, aggressive_path):
        if not path.is_file():
            pytest.skip(f"Required audio file is not available: {path}")
    return read_pcm(original_path), read_pcm(natural_path), read_pcm(aggressive_path)


def test_outputs_keep_source_format_and_duration(audio_triplet):
    original, natural, aggressive = audio_triplet
    for output in (natural, aggressive):
        assert (output["rate"], output["channels"], output["frames"]) == (
            original["rate"],
            original["channels"],
            original["frames"],
        )


def test_outputs_are_finite_unclipped_and_non_silent(audio_triplet):
    _, natural, aggressive = audio_triplet
    for output in (natural, aggressive):
        samples = output["samples"]
        assert samples
        assert all(-32768 <= value <= 32767 for value in samples)
        assert max(abs(value) for value in samples) < 32767
        assert sum(value * value for value in samples) > 0


def test_both_correction_settings_change_the_audio(audio_triplet):
    original, natural, aggressive = audio_triplet
    source = original["samples"]
    for output in (natural, aggressive):
        difference_energy = sum((a - b) ** 2 for a, b in zip(source, output["samples"]))
        assert difference_energy > 0


def test_each_factory_preset_changes_the_processed_recording():
    if not SOURCE:
        pytest.skip("Set MIXAURA_SOURCE_WAV to the preserved original WAV.")
    metrics_path = OUTPUT_DIR / "preset_metrics.csv"
    if not metrics_path.is_file():
        pytest.skip(f"Preset render metrics are not available: {metrics_path}")
    with metrics_path.open(newline="", encoding="utf-8") as metrics_file:
        rows = list(csv.DictReader(metrics_file))
    assert len(rows) == 18
    assert len({row["preset"] for row in rows}) == 18
    assert all(float(row["difference_rms"]) > 1.0e-7 for row in rows)
    assert all(int(row["clipped_samples"]) == 0 for row in rows)
