"""Procedurally synthesise every WAV sound effect and the looping BGM.

Usage: python tools/gen_audio.py
Outputs 44.1 kHz 16-bit PCM WAV files into resources/audio/.
No third-party samples are used, everything is offline and royalty free.
"""
from __future__ import annotations

import math
import wave
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "resources" / "audio"
OUT.mkdir(parents=True, exist_ok=True)
SR = 44100
RNG = np.random.default_rng(20261231)


def midi(n: int) -> float:
    return 440.0 * (2.0 ** ((n - 69) / 12.0))


def seconds(d: float) -> int:
    return max(1, int(round(d * SR)))


def env_ad(n: int, attack: float, decay: float, sr: int = SR) -> np.ndarray:
    """Linear attack + exponential decay envelope, length n."""
    t = np.arange(n) / sr
    a = max(attack, 1e-4)
    e = np.minimum(1.0, t / a) * np.exp(-np.maximum(0.0, t - a) / max(decay, 1e-4))
    return e


def fade_edges(x: np.ndarray, ms_in: float = 2.0, ms_out: float = 8.0) -> np.ndarray:
    n = len(x)
    ni = min(n // 2, int(SR * ms_in / 1000))
    no = min(n // 2, int(SR * ms_out / 1000))
    if ni > 0:
        x[:ni] *= np.linspace(0, 1, ni)
    if no > 0:
        x[-no:] *= np.linspace(1, 0, no)
    return x


def tone(freq: float, dur: float, kind: str = "sine", f_end: float | None = None,
         attack: float = 0.004, decay: float | None = None, detune: float = 0.0) -> np.ndarray:
    n = seconds(dur)
    t = np.arange(n) / SR
    f0 = freq * (1 + detune)
    if f_end is not None:
        # exponential glide
        freq_t = f0 * (f_end / f0) ** (t / max(dur, 1e-4))
        phase = 2 * np.pi * np.cumsum(freq_t) / SR
    else:
        phase = 2 * np.pi * f0 * t
    decay = decay if decay is not None else max(0.05, dur * 0.35)
    if kind == "sine":
        x = np.sin(phase)
    elif kind == "tri":
        x = 2 / np.pi * np.arcsin(np.sin(phase))
    elif kind == "marimba":
        x = (np.sin(phase) * np.exp(-t / max(0.05, decay))
             + 0.34 * np.sin(2.98 * phase) * np.exp(-t / (decay * 0.35))
             + 0.14 * np.sin(5.02 * phase) * np.exp(-t / (decay * 0.18)))
        x += 0.05 * RNG.standard_normal(n) * np.exp(-t / 0.008)
    elif kind == "bell":
        x = (np.sin(phase) + 0.48 * np.sin(2.0 * phase) * np.exp(-t / max(0.03, decay * 0.6))
             + 0.26 * np.sin(3.01 * phase) * np.exp(-t / max(0.02, decay * 0.4))
             + 0.12 * np.sin(4.2 * phase) * np.exp(-t / max(0.015, decay * 0.25)))
    elif kind == "pluck":
        x = (np.sin(phase) + 0.25 * np.sin(2 * phase) * np.exp(-t / max(0.03, decay * 0.5))
             + 0.12 * np.sin(3 * phase) * np.exp(-t / max(0.02, decay * 0.3)))
    elif kind == "pad":
        x = (np.sin(phase) + 0.22 * np.sin(2 * phase + 0.3) + 0.10 * np.sin(3 * phase + 0.9)) / 1.25
    elif kind == "square":
        x = np.tanh(3.5 * np.sin(phase)) * 0.7
    else:
        x = np.sin(phase)
    if f_end is not None:
        x *= env_ad(n, attack, decay)
    else:
        x *= env_ad(n, attack, decay)
    return x


def place(buf: np.ndarray, x: np.ndarray, start: float, gain: float = 1.0, pan: float = 0.0) -> None:
    """Mix mono x into stereo (N,2) buf at start seconds with equal-power pan (-1..1)."""
    i = int(round(start * SR))
    if i >= len(buf):
        return
    if i < 0:
        x = x[-i:]
        i = 0
    n = min(len(x), len(buf) - i)
    if n <= 0:
        return
    p = (pan + 1) * 0.25 * math.pi
    buf[i:i + n, 0] += x[:n] * gain * math.cos(p)
    buf[i:i + n, 1] += x[:n] * gain * math.sin(p)


def place_mono(buf: np.ndarray, x: np.ndarray, start: float, gain: float = 1.0) -> None:
    i = int(round(start * SR))
    if i >= len(buf):
        return
    if i < 0:
        x = x[-i:]
        i = 0
    n = min(len(x), len(buf) - i)
    if n > 0:
        buf[i:i + n] += x[:n] * gain


def write_wav(path: Path, data: np.ndarray, stereo: bool = False) -> None:
    data = np.asarray(data, dtype=np.float64)
    peak = float(np.max(np.abs(data))) or 1.0
    if peak > 0.92:
        data = data * (0.92 / peak)
    pcm = np.clip(data * 32767.0, -32768, 32767).astype("<i2")
    with wave.open(str(path), "wb") as w:
        w.setnchannels(2 if stereo else 1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())
    print(f"{path.name:16s} {len(data) / SR:6.2f}s  {path.stat().st_size:8d} B  peak {peak:.2f}")


def make_sfx() -> None:
    # click -----------------------------------------------------------------
    b = np.zeros(seconds(0.20))
    place_mono(b, tone(1200, 0.06, "marimba", decay=0.025), 0.0, 0.8)
    place_mono(b, tone(1800, 0.10, "sine", decay=0.035), 0.02, 0.35)
    write_wav(OUT / "click.wav", fade_edges(b))

    # select ----------------------------------------------------------------
    b = np.zeros(seconds(0.28))
    place_mono(b, tone(740, 0.10, "sine", decay=0.05), 0.0, 0.6)
    place_mono(b, tone(1108, 0.18, "bell", decay=0.08), 0.05, 0.55)
    write_wav(OUT / "select.wav", fade_edges(b))

    # swap ------------------------------------------------------------------
    b = np.zeros(seconds(0.30))
    place_mono(b, tone(660, 0.09, "marimba", decay=0.05), 0.0, 0.7)
    place_mono(b, tone(880, 0.16, "marimba", decay=0.08), 0.07, 0.65)
    place_mono(b, tone(1320, 0.12, "sine", decay=0.05), 0.10, 0.18)
    write_wav(OUT / "swap.wav", fade_edges(b))

    # invalid ---------------------------------------------------------------
    b = np.zeros(seconds(0.32))
    place_mono(b, tone(190, 0.15, "tri", f_end=110, decay=0.07), 0.0, 0.8)
    place_mono(b, tone(140, 0.16, "tri", f_end=85, decay=0.08), 0.09, 0.6)
    write_wav(OUT / "invalid.wav", fade_edges(b))

    # match1..4: rising pitch per cascade level ------------------------------
    roots = [523.25, 587.33, 659.25, 783.99]  # C5 D5 E5 G5
    chord = [0, 4, 7, 12]
    for idx, root in enumerate(roots, start=1):
        b = np.zeros(seconds(0.55))
        for j, semi in enumerate(chord):
            f = root * (2 ** (semi / 12.0))
            x = tone(f, 0.42, "marimba", decay=0.14 + 0.015 * j)
            place_mono(b, x, 0.035 * j, 0.52 - 0.07 * j)
            place_mono(b, tone(f * 2, 0.22, "bell", decay=0.07), 0.035 * j + 0.01, 0.12)
        # sparkle
        place_mono(b, tone(root * 4, 0.18, "sine", decay=0.06), 0.11, 0.12)
        write_wav(OUT / f"match{idx}.wav", fade_edges(b, 1, 20))

    # special ---------------------------------------------------------------
    b = np.zeros(seconds(0.65))
    seq = [72, 76, 79, 84, 88]
    for j, n in enumerate(seq):
        place_mono(b, tone(midi(n), 0.30, "bell", decay=0.11), 0.045 * j, 0.42)
        place_mono(b, tone(midi(n), 0.22, "marimba", decay=0.07), 0.045 * j, 0.25)
    write_wav(OUT / "special.wav", fade_edges(b, 1, 25))

    # rocket ----------------------------------------------------------------
    b = np.zeros(seconds(0.55))
    nz = RNG.standard_normal(seconds(0.50))
    t = np.arange(len(nz)) / SR
    # band-ish swoosh: noise through simple moving average, rising sweep
    kernel = np.ones(6) / 6.0
    nz = np.convolve(nz, kernel, mode="same") * np.exp(-t / 0.16)
    place_mono(b, tone(280, 0.50, "sine", f_end=1500, decay=0.22), 0.0, 0.55)
    place_mono(b, nz, 0.0, 0.45)
    place_mono(b, tone(1400, 0.12, "bell", decay=0.05), 0.38, 0.25)
    write_wav(OUT / "rocket.wav", fade_edges(b, 2, 30))

    # bomb ------------------------------------------------------------------
    b = np.zeros(seconds(0.85))
    place_mono(b, tone(120, 0.42, "sine", f_end=38, decay=0.16), 0.0, 1.0)
    place_mono(b, tone(70, 0.50, "tri", f_end=30, decay=0.2), 0.0, 0.5)
    n = seconds(0.65)
    noise = RNG.standard_normal(n)
    t = np.arange(n) / SR
    # darken noise with moving average
    noise = np.convolve(noise, np.ones(10) / 10.0, mode="same") * np.exp(-t / 0.16)
    place_mono(b, noise, 0.01, 0.9)
    place_mono(b, tone(900, 0.30, "bell", decay=0.1), 0.02, 0.15)
    write_wav(OUT / "bomb.wav", fade_edges(b, 1, 40))

    # lightning (super animal: diagonal electric strike) ---------------------
    b = np.zeros(seconds(0.85))
    rng2 = np.random.default_rng(77)
    for j in range(7):
        n = seconds(0.07)
        nz = rng2.standard_normal(n)
        nz = np.diff(np.concatenate([[0.0], nz]))  # bright high-pass crackle
        nz = nz / (np.max(np.abs(nz)) or 1.0) * np.hanning(n)
        place_mono(b, nz, 0.035 * j, 0.24 - 0.015 * j)
    place_mono(b, tone(1500, 0.45, "sine", f_end=180, decay=0.14), 0.0, 0.42)
    place_mono(b, tone(2400, 0.26, "bell", decay=0.09), 0.02, 0.26)
    place_mono(b, tone(880, 0.40, "square", f_end=220, decay=0.16), 0.05, 0.16)
    place_mono(b, tone(120, 0.35, "sine", f_end=48, decay=0.14), 0.10, 0.55)
    place_mono(b, tone(1800, 0.3, "bell", decay=0.12), 0.40, 0.22)
    write_wav(OUT / "lightning.wav", fade_edges(b, 1, 35))

    # crate break (wood crack) ----------------------------------------------
    b = np.zeros(seconds(0.35))
    rng3 = np.random.default_rng(123)
    for j, at in enumerate([0.0, 0.055, 0.13]):
        n = seconds(0.09)
        nz = rng3.standard_normal(n)
        nz = np.convolve(nz, np.ones(2) / 2.0, mode="same") * np.exp(-np.arange(n) / SR / 0.025)
        place_mono(b, nz, at, 0.55 - 0.1 * j)
        place_mono(b, tone(210 - 25 * j, 0.10, "marimba", f_end=90, decay=0.035), at, 0.45)
    write_wav(OUT / "crate.wav", fade_edges(b, 1, 25))

    # rainbow ---------------------------------------------------------------
    b = np.zeros(seconds(1.0))
    seq = [72, 76, 79, 84, 88, 91, 96]
    for j, n in enumerate(seq):
        place_mono(b, tone(midi(n), 0.45, "bell", decay=0.17), 0.055 * j, 0.36)
        place_mono(b, tone(midi(n) * 1.003, 0.40, "sine", decay=0.2), 0.055 * j, 0.18)
    sw = tone(520, 0.90, "sine", f_end=1700, decay=0.4)
    sw *= 0.5 + 0.5 * np.sin(2 * np.pi * 7 * np.arange(len(sw)) / SR) ** 2
    place_mono(b, sw, 0.02, 0.22)
    write_wav(OUT / "rainbow.wav", fade_edges(b, 3, 60))

    # combo -----------------------------------------------------------------
    b = np.zeros(seconds(0.55))
    for j, n in enumerate([79, 84, 88, 91]):
        place_mono(b, tone(midi(n), 0.22, "marimba", decay=0.09), 0.055 * j, 0.5)
    place_mono(b, tone(midi(96), 0.25, "bell", decay=0.08), 0.22, 0.22)
    write_wav(OUT / "combo.wav", fade_edges(b, 1, 25))

    # shuffle ---------------------------------------------------------------
    b = np.zeros(seconds(0.50))
    for j in range(9):
        n = seconds(0.07)
        nz = RNG.standard_normal(n)
        nz = np.convolve(nz, np.ones(3) / 3.0, mode="same") * np.hanning(n)
        place_mono(b, nz, 0.028 * j, 0.25 + 0.02 * (j % 3))
    place_mono(b, tone(440, 0.18, "marimba", decay=0.07), 0.25, 0.3)
    write_wav(OUT / "shuffle.wav", fade_edges(b, 2, 30))

    # star ------------------------------------------------------------------
    b = np.zeros(seconds(0.75))
    place_mono(b, tone(midi(88), 0.6, "bell", decay=0.24), 0.0, 0.65)
    place_mono(b, tone(midi(95), 0.5, "bell", decay=0.2), 0.025, 0.32)
    place_mono(b, tone(midi(93), 0.5, "bell", decay=0.18), 0.03, 0.2)
    write_wav(OUT / "star.wav", fade_edges(b, 2, 40))

    # win -------------------------------------------------------------------
    b = np.zeros(seconds(1.9))
    melody = [(72, 0.00, 0.22), (76, 0.13, 0.22), (79, 0.26, 0.22), (84, 0.39, 0.50),
              (79, 0.66, 0.18), (84, 0.80, 0.95)]
    for n, at, dur in melody:
        place_mono(b, tone(midi(n), dur + 0.3, "square", decay=dur * 0.75), at, 0.16)
        place_mono(b, tone(midi(n), dur + 0.4, "bell", decay=dur * 0.9), at, 0.42)
        place_mono(b, tone(midi(n - 12), dur + 0.35, "marimba", decay=dur * 0.7), at, 0.28)
    for j, n in enumerate([72, 76, 79, 84]):
        place_mono(b, tone(midi(n), 1.0, "pad", attack=0.05, decay=0.8), 0.80, 0.16)
    for j, n in enumerate([88, 91, 96, 100]):
        place_mono(b, tone(midi(n), 0.4, "bell", decay=0.12), 0.82 + j * 0.07, 0.16)
    write_wav(OUT / "win.wav", fade_edges(b, 2, 80))

    # lose ------------------------------------------------------------------
    b = np.zeros(seconds(1.5))
    for j, (n, at) in enumerate([(67, 0.0), (64, 0.25), (60, 0.50), (55, 0.78)]):
        place_mono(b, tone(midi(n), 0.75, "bell", decay=0.28), at, 0.4)
        place_mono(b, tone(midi(n - 12), 0.8, "marimba", decay=0.3), at, 0.32)
    write_wav(OUT / "lose.wav", fade_edges(b, 2, 100))


def make_bgm() -> None:
    """24 second seamless loop: 10 bars, 100 BPM (beat 0.6 s, bar 2.4 s)."""
    beat = 0.6
    bar = beat * 4
    bars = 10
    total = bar * bars
    n = seconds(total)
    buf = np.zeros((n, 2))

    # chord per bar (root midi, quality) ; C  G  Am  F  C  G  F  G  Am  G
    chords = [
        (48, [0, 4, 7]), (43, [0, 4, 7]), (45, [0, 3, 7]), (41, [0, 4, 7]),
        (48, [0, 4, 7]), (43, [0, 4, 7]), (41, [0, 4, 7]), (43, [0, 4, 7]),
        (45, [0, 3, 7]), (43, [0, 4, 7]),
    ]
    # pad: sustained chord per bar with soft attack/release
    for i, (root, quals) in enumerate(chords):
        start = i * bar
        for j, q in enumerate(quals):
            f = midi(root + 12 + q)
            x = tone(f, bar + 0.5, "pad", attack=0.35, decay=6.0)
            x *= np.minimum(1.0, np.arange(len(x)) / (0.35 * SR)) * np.minimum(1.0, (len(x) - np.arange(len(x))) / (0.55 * SR))
            place(buf, x, start, 0.055, pan=(-0.35 + 0.35 * j))
        # bass pluck on beat 1 and 3
        for b in (0, 2):
            place(buf, tone(midi(root - 12), 0.65, "marimba", decay=0.25), start + b * beat, 0.22, 0.0)
            place(buf, tone(midi(root), 0.50, "pluck", decay=0.20), start + b * beat + beat * 0.5, 0.075, 0.0)

    # melody, 8th-note grid. Use pentatonic C D E G A, with rests.
    # bar: list of (eighth index 0..7 or (pos, midi, length)), default rests.
    N = None
    C5, D5, E5, G5, A5, C6, D6, E6, G6, A6 = 72, 74, 76, 79, 81, 84, 86, 88, 91, 93
    B4, A4, G4, E4 = 71, 69, 67, 64
    melody = [
        [C5, N, E5, G5, N, E5, D5, N],
        [D5, N, G5, N, E5, D5, B4, N],
        [A4, N, C5, E5, N, D5, C5, N],
        [C5, N, A4, N, C5, D5, E5, N],
        [G5, N, E5, G5, N, A5, G5, N],
        [E5, N, D5, E5, N, G5, D5, N],
        [A5, N, G5, E5, N, D5, C5, N],
        [D5, E5, G5, N, A5, G5, E5, N],
        [C6, N, A5, G5, N, E5, G5, N],
        [A5, N, G5, D5, N, B4, D5, N],
    ]
    for bi, notes in enumerate(melody):
        for ei, nt in enumerate(notes):
            if nt is None:
                continue
            at = bi * bar + ei * beat / 2
            # slight swing on off-beats
            if ei % 2 == 1:
                at += 0.018
            x = tone(midi(nt), 0.55, "marimba", decay=0.17)
            place(buf, x, at, 0.36, pan=-0.12)
            x2 = tone(midi(nt), 0.45, "bell", decay=0.13)
            place(buf, x2, at + 0.004, 0.12, pan=0.18)
            if ei in (0, 4):
                # little octave echo / harmony
                place(buf, tone(midi(nt - 12), 0.50, "pluck", decay=0.16), at + 0.02, 0.09, 0.1)

    # soft shaker on 8ths (very quiet) for movement
    for bi in range(bars):
        for ei in range(8):
            at = bi * bar + ei * beat / 2
            nz = RNG.standard_normal(seconds(0.05))
            nz = np.convolve(nz, np.ones(9) / 9.0, mode="same") * np.hanning(len(nz))
            place(buf, nz, at, 0.018 if ei % 2 == 0 else 0.010, pan=0.35 if ei % 2 else -0.3)

    # gentle tail-crossfade of the last 40 ms with the start to guarantee click-free loop
    xf = seconds(0.04)
    ramp = np.linspace(0, 1, xf)[:, None]
    buf[:xf] = buf[:xf] * ramp + buf[-xf:] * (1 - ramp)
    buf = buf[:-xf]
    # tiny fades for safety (20 samples)
    buf[:20] *= np.linspace(0, 1, 20)[:, None]
    buf[-20:] *= np.linspace(1, 0, 20)[:, None]
    # normalise to a comfortable level
    peak = float(np.max(np.abs(buf))) or 1.0
    buf *= 0.82 / peak
    write_wav(OUT / "bgm.wav", buf, stereo=True)


if __name__ == "__main__":
    make_sfx()
    make_bgm()
