"""sfx_kit - the combat sounds (assets/game/sfx/*.wav), synthesised from layers instead of the engine's 8-bit presets.

Each sound is built like a foley hit: a short broadband transient (the contact), a low body (the weight) and, for
metal, a few inharmonic partials ringing out (the clang). Several takes per sound, slightly different, so repeated
hits don't sound identical; the game picks one at random.

    python3 assets-src/custom/sfx_kit.py assets/game/sfx [--seed N]
Writes 16-bit mono WAVs at 44.1 kHz.
"""
import os
import sys
import wave

import numpy as np

RATE = 44100
args = sys.argv[1:]
OUT = args[0]
SEED = int(args[args.index("--seed") + 1]) if "--seed" in args else 7


def t_axis(seconds):
    return np.arange(int(seconds * RATE)) / RATE


def env(t, attack, decay):
    """A fast rise then an exponential fall (decay = time to fall to ~1/e)."""
    rise = np.clip(t / max(attack, 1e-4), 0, 1)
    return rise * np.exp(-np.maximum(t - attack, 0) / decay)


def lowpass(x, cutoff):
    """One-pole low-pass, run twice for a softer slope."""
    a = np.exp(-2 * np.pi * cutoff / RATE)
    for _ in range(2):
        y = np.empty_like(x)
        acc = 0.0
        for i, v in enumerate(x):
            acc = (1 - a) * v + a * acc
            y[i] = acc
        x = y
    return x


def highpass(x, cutoff):
    return x - lowpass(x, cutoff)


def bandpass(x, low, high):
    return lowpass(highpass(x, low), high)


def thump(t, f0, f1, decay, rng):
    """A body blow: a sine falling in pitch from f0 to f1, a little noise for skin."""
    freq = f1 + (f0 - f1) * np.exp(-t / 0.03)
    phase = 2 * np.pi * np.cumsum(freq) / RATE
    body = np.sin(phase) * env(t, 0.002, decay)
    return body


def crunch(t, rng, low, high, decay, amount=1.0):
    noise = rng.uniform(-1, 1, len(t))
    return bandpass(noise, low, high) * env(t, 0.001, decay) * amount


def ring(t, partials, decay, rng, detune=0.004):
    """Metal: inharmonic partials, the higher ones dying faster."""
    out = np.zeros_like(t)
    for i, (f, a) in enumerate(partials):
        f *= 1 + rng.uniform(-detune, detune)
        out += a * np.sin(2 * np.pi * f * t + rng.uniform(0, 6.28)) * env(t, 0.001, decay / (1 + i * 0.6))
    return out


def finish(x, peak=0.9):
    x = x / (np.max(np.abs(x)) + 1e-9)
    x = np.tanh(x * 1.1) / np.tanh(1.1)  # Gentle: rounds the peaks without buzzing harmonics
    fade = max(int(0.15 * len(x)), int(0.01 * RATE))  # The tail fades out instead of stopping
    x[-fade:] *= np.linspace(1, 0, fade) ** 2
    return x * peak


def write(name, x):
    os.makedirs(OUT, exist_ok=True)
    path = os.path.join(OUT, name + ".wav")
    data = (np.clip(x, -1, 1) * 32767).astype(np.int16)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data.tobytes())
    print("wrote", path, f"{len(x) / RATE:.2f}s")


def hit(rng):
    """A blade biting into a creature: a dull body thump under a wet, short crunch."""
    t = t_axis(0.4)
    x = 0.9 * thump(t, rng.uniform(150, 180), rng.uniform(55, 70), 0.08, rng)
    x += crunch(t, rng, 300, 2600, 0.035, 0.9)
    x += crunch(t, rng, 2500, 7000, 0.008, 0.35)  # The edge
    return finish(x)


def crit(rng):
    """A critical: a heavier thump, a cracking snap, a longer low tail."""
    t = t_axis(0.9)
    x = 1.1 * thump(t, 140, 45, 0.18, rng)
    x += crunch(t, rng, 200, 1800, 0.06, 1.0)
    snap = crunch(t, rng, 1800, 9000, 0.006, 0.8)
    delay = int(0.012 * RATE)
    x[delay:] += snap[:-delay]  # The crack just after contact
    x += 0.4 * thump(t, 70, 38, 0.35, rng)
    return finish(x, 0.95)


def player_hit(rng):
    """The hero takes a blow: a deep muffled impact, armour rattling briefly."""
    t = t_axis(0.45)
    x = 1.2 * thump(t, 120, 48, 0.12, rng)
    x += crunch(t, rng, 120, 900, 0.07, 0.9)
    x += 0.25 * ring(t, [(410, 1.0), (1130, 0.6), (1870, 0.4)], 0.07, rng)
    return finish(x)


def block(rng):
    """Steel on a shield: a sharp clang with a short ring and a dull wooden-backed knock."""
    t = t_axis(0.55)
    base = rng.uniform(380, 430)
    x = 0.7 * ring(t, [(base, 1.0), (base * 2.76, 0.7), (base * 5.4, 0.45), (base * 8.9, 0.25)], 0.16, rng)
    x += crunch(t, rng, 1500, 8000, 0.01, 0.6)
    x += 0.6 * thump(t, 180, 90, 0.05, rng)
    return finish(x, 0.85)


def parry(rng):
    """A clean parry: a bright, long ring that sings, a scrape before it."""
    t = t_axis(1.6)
    base = rng.uniform(820, 880)
    x = 0.8 * ring(t, [(base, 1.0), (base * 2.32, 0.6), (base * 4.25, 0.4), (base * 6.8, 0.2)], 0.45, rng, 0.002)
    scrape = crunch(t, rng, 3000, 9000, 0.04, 0.5)
    x += scrape
    x += 0.4 * thump(t, 220, 120, 0.04, rng)
    return finish(x, 0.85)


def swing(rng):
    """A weapon cutting the air: band-passed noise swelling and fading, its pitch rising."""
    t = t_axis(0.28)
    noise = rng.uniform(-1, 1, len(t))
    shape = np.sin(np.pi * np.clip(t / 0.28, 0, 1)) ** 2
    low = bandpass(noise, 250, 900)
    high = bandpass(noise, 900, 3000)
    mix = np.clip(t / 0.28, 0, 1)
    x = (low * (1 - mix) + high * mix) * shape
    return finish(x, 0.6)


SOUNDS = {"hit": (hit, 3), "crit": (crit, 2), "player_hit": (player_hit, 3), "block": (block, 3),
          "parry": (parry, 2), "swing": (swing, 3)}

for name, (build, takes) in SOUNDS.items():
    for k in range(takes):
        write(f"sfx_{name}_{k + 1}", build(np.random.default_rng(SEED * 100 + k * 7 + len(name))))
