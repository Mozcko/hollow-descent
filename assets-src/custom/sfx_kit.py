"""sfx_kit - every sound effect of the game (assets/game/sfx/sfx_<sound>_<take>.wav), synthesised in layers.

Each sound is built like foley: a short transient (the contact), a body (the weight), modal resonances (the
material: steel, wood, stone, chitin) and filtered noise (air, fire, liquid). Several takes per sound, slightly
different, so repeats don't sound identical; the game picks one at random and also shifts its pitch a little.

Footsteps come per surface (step_<surface>), plus a mail layer for heavy armour. Ambience: a 20 s seamless bed
per stratum (amb_a1..a4, levelled quieter, no fade) and distant one-shots the game scatters around the hero.
Creatures: footfalls (crt_step_heavy / crt_step_light) and voices in three families (beast, spirit, construct),
each with an alert, a hurt and an idle sound; the game lowers their pitch for bigger creatures.

Sounds are written dry: the game adds the room (a stone reverb on the effects bus, `makeSounds` in
src/app/core/App.cpp). Every file is levelled to the same short-term loudness; the mix between sounds is the gain
each event plays it at (src/app/core/AppEvents.cpp).

    python3 assets-src/custom/sfx_kit.py assets/game/sfx [--seed N] [--only name,name]
Writes 16-bit mono WAVs at 44.1 kHz.
"""
import os
import sys
import wave

import numpy as np
from scipy import signal

RATE = 44100
args = sys.argv[1:]
OUT = args[0]
SEED = int(args[args.index("--seed") + 1]) if "--seed" in args else 7
ONLY = set(args[args.index("--only") + 1].split(",")) if "--only" in args else None


# --- Building blocks ------------------------------------------------------------------------------------------

def t_axis(seconds):
    return np.arange(int(seconds * RATE)) / RATE


def env(t, attack, decay, start=0.0):
    """Silent before `start`, a linear rise over `attack`, then an exponential fall (decay: time to ~1/e)."""
    u = t - start
    rise = np.clip(u / max(attack, 1e-4), 0, 1)
    return np.where(u < 0, 0.0, rise * np.exp(-np.maximum(u - attack, 0) / decay))


def swell(t, peak, length):
    """A smooth bump: rises to 1 at `peak` seconds, back to 0 at `length`."""
    up = np.clip(t / peak, 0, 1)
    down = np.clip((length - t) / max(length - peak, 1e-4), 0, 1)
    return np.where(t < peak, np.sin(up * np.pi / 2) ** 2, np.sin(down * np.pi / 2) ** 2)


def filt(x, kind, freq, order=2):
    """Butterworth filter: kind 'low', 'high' or 'band' (freq = (low, high))."""
    sos = signal.butter(order, freq, btype=kind, fs=RATE, output="sos")
    return signal.sosfilt(sos, x)


def noise(n, rng):
    return rng.uniform(-1, 1, n)


def sweep_band(x, centres, q=4.0, block=256):
    """Band-pass whose centre follows `centres` (one value per sample), in short blocks: whooshes, glugs."""
    out = np.zeros_like(x)
    zi = None
    for i in range(0, len(x), block):
        f = float(np.clip(centres[min(i, len(centres) - 1)], 40, RATE / 2.3))
        b, a = signal.iirpeak(f, q, fs=RATE)
        if zi is None:
            zi = signal.lfilter_zi(b, a) * 0
        out[i:i + block], zi = signal.lfilter(b, a, x[i:i + block], zi=zi)
    return out


def tone(t, f0, f1=None, glide=0.05, start=0.0):
    """A sine from f0 sliding to f1 (exponentially, time constant `glide`), starting at `start`."""
    f1 = f0 if f1 is None else f1
    u = np.maximum(t - start, 0)
    freq = f1 + (f0 - f1) * np.exp(-u / glide)
    return np.where(t < start, 0.0, np.sin(2 * np.pi * np.cumsum(freq) / RATE))


def thump(t, f0, f1, decay, start=0.0):
    """A body blow: a sine falling in pitch, fast attack."""
    return tone(t, f0, f1, 0.03, start) * env(t, 0.002, decay, start)


def modes(t, partials, decay, rng, start=0.0, detune=0.006):
    """Modal resonances of a struck object: (frequency, amplitude) pairs, the higher ones dying faster."""
    out = np.zeros_like(t)
    base = partials[0][0]
    for f, a in partials:
        f *= 1 + rng.uniform(-detune, detune)
        d = decay * (base / f) ** 0.5
        out += a * np.sin(2 * np.pi * f * np.maximum(t - start, 0) + rng.uniform(0, 6.28)) * env(t, 0.0008, d, start)
    return out


def burst(t, rng, band, decay, start=0.0, attack=0.001):
    """Band-passed noise with a fast attack: contact, splinters, dust."""
    return filt(noise(len(t), rng), "band", band) * env(t, attack, decay, start)


def grains(t, rng, rate, band, grain=0.004, start=0.0, end=None, decay=None, sizes=(0.3, 1.0)):
    """Scattered tiny clicks (crackle, pebbles, chain links): Poisson times, band-passed."""
    end = t[-1] if end is None else end
    x = np.zeros_like(t)
    n = rng.poisson(rate * (end - start))
    for when in rng.uniform(start, end, n):
        i = int(when * RATE)
        k = int(grain * RATE)
        if i + k >= len(t):
            continue
        amp = rng.uniform(*sizes) * (np.exp(-(when - start) / decay) if decay else 1.0)
        x[i:i + k] += amp * rng.uniform(-1, 1, k) * np.exp(-np.arange(k) / (k / 4))
    return filt(x, "band", band)


def metal(t, base, rng, decay, start=0.0, bright=1.0):
    """A struck steel plate: inharmonic partials (ratios of a free plate)."""
    ratios = [(1.0, 1.0), (1.59, 0.7), (2.14, 0.55), (2.65, 0.4 * bright), (3.6, 0.3 * bright),
              (4.95, 0.2 * bright), (6.3, 0.12 * bright)]
    return modes(t, [(base * r, a) for r, a in ratios], decay, rng, start)


def wood(t, base, rng, decay, start=0.0):
    """A knock on wood: few, low, heavily damped modes."""
    return modes(t, [(base, 1.0), (base * 2.3, 0.5), (base * 3.9, 0.25)], decay, rng, start, 0.03)


def delay(x, seconds):
    k = int(seconds * RATE)
    return np.concatenate([np.zeros(k), x[:len(x) - k]]) if k > 0 else x


def finish(x, fade=0.12):
    """Removes DC, fades the tail, levels the take to a common loudness (peak short-term RMS), limits peaks."""
    x = filt(x, "high", 30)
    n = max(int(fade * len(x)), int(0.01 * RATE))
    x[-n:] *= np.linspace(1, 0, n) ** 2
    x[: int(0.0015 * RATE)] *= np.linspace(0, 1, int(0.0015 * RATE))  # No click at the start
    win = int(0.05 * RATE)
    rms = np.sqrt(np.convolve(x * x, np.ones(win) / win, mode="same")).max() + 1e-9
    x = x * (10 ** (-14 / 20) / rms)  # Loudest 50 ms at -14 dBFS RMS
    return np.tanh(x * 1.2) / 1.2 * 0.97  # Soft limit: peaks stay under 0 dBFS without buzzing


# --- The sounds -----------------------------------------------------------------------------------------------
# Combat

def swing(rng, heavy=False):
    """A blade cutting the air: noise through a resonance that sweeps up then down (the blade passing)."""
    length = 0.42 if heavy else 0.3
    t = t_axis(length)
    lo, hi = (180, 700) if heavy else (320, 1300)
    hi *= rng.uniform(0.9, 1.1)
    shape = swell(t, length * 0.45, length)
    centre = lo + (hi - lo) * np.sin(np.pi * np.clip(t / length, 0, 1)) ** 1.5
    x = sweep_band(noise(len(t), rng), centre, 2.2) * shape
    x += 0.35 * filt(noise(len(t), rng), "low", 300) * shape  # Body of moving air
    if heavy:
        x += 0.25 * tone(t, 70, 55) * shape
    return finish(x)


def hit(rng):
    """A blade biting into a creature: a chitin crack, a wet body thump, a short squelch."""
    t = t_axis(0.38)
    x = 1.0 * thump(t, rng.uniform(150, 180), 60, 0.07)
    x += 0.7 * modes(t, [(rng.uniform(900, 1100), 1.0), (2300, 0.6), (3700, 0.35)], 0.025, rng)  # Shell
    squelch = burst(t, rng, (350, 1800), 0.05, 0.004)
    squelch *= 1 + 0.6 * np.sin(2 * np.pi * rng.uniform(35, 55) * t)  # Wet wobble
    x += 0.8 * squelch
    x += 0.5 * burst(t, rng, (3000, 9000), 0.006)  # The edge
    return finish(x)


def crit(rng):
    """Riposte / backstab: a deep blow, a cracking snap just after, a low tail."""
    t = t_axis(0.95)
    x = 1.2 * thump(t, 130, 42, 0.2)
    x += 0.9 * burst(t, rng, (250, 2200), 0.07)
    x += 0.8 * modes(t, [(1250, 1.0), (2900, 0.7), (4400, 0.4)], 0.03, rng, 0.014)  # Crack
    x += 0.6 * burst(t, rng, (2500, 9000), 0.01, 0.014)
    x += 0.5 * thump(t, 65, 32, 0.4, 0.02)  # Sub tail
    return finish(x, 0.3)


def player_hit(rng):
    """The hero is struck: a deep muffled blow on armour, mail rattling for a moment."""
    t = t_axis(0.5)
    x = 1.3 * thump(t, 115, 45, 0.11)
    x += 0.8 * burst(t, rng, (120, 900), 0.06)
    x += 0.45 * grains(t, rng, 260, (2500, 8000), 0.003, 0.0, 0.18, decay=0.07)  # Mail
    x += 0.25 * metal(t, rng.uniform(330, 380), rng, 0.08, bright=0.5)
    return finish(x)


def block(rng):
    """Steel on the shield: a clang over a wooden-backed knock."""
    t = t_axis(0.6)
    x = 0.8 * metal(t, rng.uniform(420, 470), rng, 0.22)
    x += 0.9 * wood(t, rng.uniform(140, 160), rng, 0.05)
    x += 0.6 * burst(t, rng, (1500, 8000), 0.008)
    return finish(x, 0.3)


def parry(rng):
    """A clean parry: a short scrape, then steel singing (two detuned partials beating)."""
    t = t_axis(1.5)
    scrape = sweep_band(noise(len(t), rng), 2000 + 5000 * np.clip(t / 0.09, 0, 1), 3.0) * swell(t, 0.04, 0.1)
    x = 0.9 * scrape
    base = rng.uniform(1150, 1250)
    x += 0.7 * metal(t, base, rng, 0.6, 0.06, bright=0.7)
    x += 0.35 * (np.sin(2 * np.pi * base * 1.003 * t) * env(t, 0.002, 0.7, 0.06))  # The beating
    x += 0.4 * thump(t, 200, 120, 0.04, 0.06)
    return finish(x, 0.4)


def guard_break(rng):
    """The guard gives: a dull heavy clang, the shield buckling, a stagger thud."""
    t = t_axis(0.8)
    x = 0.8 * metal(t, rng.uniform(260, 300), rng, 0.25, bright=0.6)
    x += 1.0 * thump(t, 100, 40, 0.15)
    x += 0.6 * modes(t, [(700, 1.0), (1650, 0.6)], 0.05, rng, 0.05)  # The bend
    x += 0.5 * burst(t, rng, (200, 1500), 0.08, 0.05)
    return finish(x, 0.3)


def roll(rng):
    """A roll: cloth and leather swishing, a body landing on stone, a short scuff."""
    t = t_axis(0.55)
    x = 0.7 * sweep_band(noise(len(t), rng), 500 + 700 * np.clip(t / 0.3, 0, 1), 1.5) * swell(t, 0.15, 0.35)
    x += 0.25 * grains(t, rng, 60, (3000, 7000), 0.003, 0.05, 0.3)  # Buckles
    x += 1.0 * thump(t, 120, 55, 0.06, 0.3)
    x += 0.6 * burst(t, rng, (800, 4000), 0.06, 0.31, 0.01)  # Scuff
    return finish(x)


def tell(rng):
    """A creature winding up: a quick airy intake and a faint high glint (reads, but doesn't startle)."""
    t = t_axis(0.35)
    x = 0.8 * sweep_band(noise(len(t), rng), 600 + 2500 * np.clip(t / 0.25, 0, 1), 2.0) * swell(t, 0.2, 0.3)
    x += 0.35 * modes(t, [(rng.uniform(3200, 3600), 1.0), (5200, 0.5)], 0.08, rng, 0.17)
    return finish(x)


def kill(rng):
    """A creature dies: its body collapses, and its soul leaves in a breath that rises into a cold shimmer."""
    t = t_axis(1.4)
    x = 1.0 * thump(t, 90, 40, 0.12)
    x += 0.5 * burst(t, rng, (150, 900), 0.1)
    breath = sweep_band(noise(len(t), rng), 300 + 1800 * np.clip((t - 0.1) / 0.8, 0, 1), 3.0)
    x += 0.7 * breath * swell(t, 0.45, 1.1)
    for f in (523, 784, 1046 * rng.uniform(0.99, 1.01), 1568):  # A hollow open fifth, high
        x += 0.12 * np.sin(2 * np.pi * f * t) * swell(t, 0.5, 1.4)
    return finish(x, 0.3)


def cast(rng):
    """A creature casting: whispering noise and a few eerie partials rising with a slow vibrato."""
    t = t_axis(0.8)
    vib = 1 + 0.01 * np.sin(2 * np.pi * 6 * t)
    x = np.zeros_like(t)
    for f, a in ((310, 1.0), (465, 0.7), (697, 0.5), (1210, 0.3)):
        freq = f * (1 + 0.5 * np.clip(t / 0.7, 0, 1)) * vib
        x += a * np.sin(2 * np.pi * np.cumsum(freq) / RATE)
    x *= 0.4 * swell(t, 0.5, 0.8)
    x += 0.6 * sweep_band(noise(len(t), rng), 1500 + 2000 * np.clip(t / 0.7, 0, 1), 4.0) * swell(t, 0.4, 0.8)
    return finish(x)


def boom(rng):
    """A slam or an explosion: a sub drop, a roar of noise, stone debris pattering after."""
    t = t_axis(1.5)
    x = 1.4 * thump(t, 75, 28, 0.35)
    x += 1.0 * filt(noise(len(t), rng), "low", 600) * env(t, 0.004, 0.25)
    x += 0.5 * burst(t, rng, (600, 4000), 0.05)
    x += 0.35 * grains(t, rng, 70, (1500, 6000), 0.006, 0.12, 1.1, decay=0.4)
    return finish(x, 0.3)


# World

def souls(rng):
    """Souls taken in: a soft inward breath and a glassy shimmer that falls toward the hero."""
    t = t_axis(0.8)
    x = 0.6 * sweep_band(noise(len(t), rng), 2500 - 1500 * np.clip(t / 0.6, 0, 1), 3.0) * swell(t, 0.25, 0.7)
    for i, f in enumerate((1318, 1046, 880, 659)):
        x += 0.18 * np.sin(2 * np.pi * f * rng.uniform(0.997, 1.003) * t) * env(t, 0.01, 0.25, 0.05 + 0.06 * i)
    return finish(x)


def pickup(rng):
    """An item picked up: leather and cloth, a small clink."""
    t = t_axis(0.35)
    x = 0.8 * sweep_band(noise(len(t), rng), 700 + 600 * np.clip(t / 0.2, 0, 1), 1.5) * swell(t, 0.08, 0.22)
    x += 0.5 * modes(t, [(rng.uniform(2300, 2600), 1.0), (5900, 0.4)], 0.05, rng, 0.12)
    x += 0.4 * wood(t, 260, rng, 0.03, 0.13)
    return finish(x)


def drink(rng):
    """The flask: a cork, three swallows (bubbles rising in pitch), a warm low breath out."""
    t = t_axis(1.1)
    x = 0.6 * modes(t, [(900, 1.0), (1500, 0.4)], 0.02, rng)  # Cork
    x += 0.4 * burst(t, rng, (1000, 5000), 0.01)
    for k in range(3):
        start = 0.15 + 0.2 * k + rng.uniform(-0.02, 0.02)
        u = np.clip((t - start) / 0.12, 0, 1)
        glug = sweep_band(noise(len(t), rng), 250 + 500 * u, 8.0) * env(t, 0.01, 0.06, start)
        x += 1.6 * glug
        x += 0.5 * thump(t, 110, 70, 0.04, start + 0.03)  # Swallow
    x += 0.35 * filt(noise(len(t), rng), "band", (200, 900)) * swell(t, 0.85, 1.1) * (t > 0.7)
    return finish(x, 0.2)


def rest(rng):
    """The bonfire takes: a whoosh of flame catching, then crackling embers and a low warm hum."""
    t = t_axis(1.8)
    x = 1.0 * filt(noise(len(t), rng), "band", (150, 1500)) * swell(t, 0.25, 0.9)
    x += 0.5 * grains(t, rng, 45, (1500, 7000), 0.003, 0.15, 1.7, sizes=(0.2, 1.0))  # Crackle
    x += 0.3 * (np.sin(2 * np.pi * 98 * t) + 0.5 * np.sin(2 * np.pi * 147 * t)) * swell(t, 0.6, 1.8)
    return finish(x, 0.3)


def relic(rng):
    """A relic bonds: a deep drone in fifths swelling, slow beating, a high glassy overtone."""
    t = t_axis(1.8)
    x = np.zeros_like(t)
    for f, a in ((65.4, 1.0), (98.0, 0.8), (130.8, 0.6), (196.0, 0.4), (1046.5, 0.12), (1568, 0.08)):
        x += a * (np.sin(2 * np.pi * f * t) + 0.5 * np.sin(2 * np.pi * f * 1.004 * t))
    x *= swell(t, 0.7, 1.8)
    x += 0.4 * sweep_band(noise(len(t), rng), 800 + 1200 * np.clip(t / 0.7, 0, 1), 3.0) * swell(t, 0.6, 1.2)
    return finish(x, 0.3)


def buy(rng):
    """Souls spent: a breath drawn out of the hero, a muted clink of the goods set down."""
    t = t_axis(0.7)
    x = 0.7 * sweep_band(noise(len(t), rng), 900 + 1600 * np.clip(t / 0.4, 0, 1), 3.0) * swell(t, 0.2, 0.45)
    x += 0.5 * modes(t, [(1760, 1.0), (2637, 0.6), (3520, 0.3)], 0.12, rng, 0.3)
    x += 0.5 * wood(t, 180, rng, 0.04, 0.32)
    return finish(x)


def forge(rng):
    """The weapon is reinforced: two hammer blows on the anvil, then the steam of the quench."""
    t = t_axis(1.6)
    x = np.zeros_like(t)
    for start, amp in ((0.0, 1.0), (0.32, 0.8)):
        x += amp * metal(t, rng.uniform(780, 840), rng, 0.35, start)
        x += amp * 0.7 * thump(t, 160, 80, 0.05, start)
        x += amp * 0.5 * burst(t, rng, (2000, 9000), 0.006, start)
    x += 0.5 * filt(noise(len(t), rng), "band", (2500, 9000)) * swell(t - 0.65, 0.08, 0.85) * (t > 0.65)
    return finish(x, 0.25)


def chest(rng):
    """A chest opens: the latch clunks, the hinge creaks, the lid knocks back."""
    t = t_axis(1.0)
    x = 0.8 * metal(t, rng.uniform(600, 680), rng, 0.05, bright=0.4)
    x += 0.6 * wood(t, 170, rng, 0.04)
    # The creak: stick-slip pulses (a rate that wanders between ~120 and ~320 a second, with jitter) through
    # wooden formants: a continuous groan, not separate clicks
    drift = np.cumsum(rng.standard_normal(len(t))) / np.sqrt(RATE) * 6
    rate = 200 + 90 * np.sin(2 * np.pi * 1.7 * t + rng.uniform(0, 6)) + 30 * drift
    rate *= 1 + 0.15 * rng.standard_normal(len(t))
    pulses = (np.diff(np.floor(np.cumsum(np.clip(rate, 60, 400)) / RATE), prepend=0) > 0).astype(float)
    creak = filt(pulses, "band", (350, 750)) + 0.7 * filt(pulses, "band", (1100, 1900))
    x += 1.6 * creak * swell(t - 0.1, 0.3, 0.6) * (t > 0.1)
    x += 0.9 * wood(t, 120, rng, 0.07, 0.75)
    x += 0.4 * burst(t, rng, (200, 1200), 0.05, 0.75)
    return finish(x, 0.15)


def gate(rng):
    """A gate: chains ratcheting over a grinding rumble, then the bars slam into stone."""
    t = t_axis(1.8)
    grind = filt(noise(len(t), rng), "band", (60, 400)) * (1 + 0.5 * np.sin(2 * np.pi * 7 * t))
    x = 1.6 * grind * swell(t, 0.4, 1.3)  # Grinding
    clicks = np.zeros_like(t)
    for when in np.arange(0.05, 1.2, 1 / 11) + rng.uniform(-0.01, 0.01, len(np.arange(0.05, 1.2, 1 / 11))):
        clicks += metal(t, rng.uniform(900, 1100), rng, 0.02, when, bright=0.5)
    x += 0.15 * clicks
    x += 1.3 * thump(t, 80, 35, 0.25, 1.25)
    x += 0.6 * metal(t, 210, rng, 0.3, 1.25, bright=0.5)
    x += 0.5 * burst(t, rng, (300, 3000), 0.12, 1.25)
    return finish(x, 0.2)


def prop_break(rng):
    """A barrel or crate bursting: splintering cracks, staves clattering down."""
    t = t_axis(0.7)
    x = np.zeros_like(t)
    for k in range(5):
        start = rng.uniform(0, 0.08) if k < 3 else rng.uniform(0.12, 0.35)
        x += rng.uniform(0.5, 1.0) * wood(t, rng.uniform(220, 520), rng, 0.03, start)
    x += 0.9 * burst(t, rng, (800, 5000), 0.03)
    x += 0.8 * thump(t, 130, 60, 0.06)
    x += 0.3 * grains(t, rng, 50, (1000, 5000), 0.005, 0.05, 0.6, decay=0.2)
    return finish(x)


def equip(rng):
    """Gear put on: a leather strap pulled tight, a buckle, a little mail."""
    t = t_axis(0.5)
    x = 0.6 * sweep_band(noise(len(t), rng), 900 + 900 * np.clip(t / 0.2, 0, 1), 2.0) * swell(t, 0.1, 0.25)
    x += 0.7 * modes(t, [(rng.uniform(1900, 2200), 1.0), (4700, 0.5)], 0.06, rng, 0.22)
    x += 0.3 * grains(t, rng, 120, (3000, 8000), 0.003, 0.24, 0.4, decay=0.06)
    return finish(x)


def second_wind(rng):
    """Death refused: two heavy heartbeats and a breath drawn in."""
    t = t_axis(1.4)
    x = np.zeros_like(t)
    for start in (0.0, 0.55):
        x += thump(t, 70, 40, 0.09, start) + 0.6 * thump(t, 60, 38, 0.08, start + 0.16)
    x += 0.5 * sweep_band(noise(len(t), rng), 500 + 1500 * np.clip((t - 0.7) / 0.5, 0, 1), 2.0) * swell(t - 0.7, 0.4, 0.7) * (t > 0.7)
    return finish(x, 0.15)


# Footsteps: one per surface the hero walks on (the game picks it from the floor piece under the foot)

def step_body(t, rng, f0=110.0, weight=1.0):
    """The heel landing: a short low thump, a little different every take."""
    return weight * thump(t, rng.uniform(0.9, 1.1) * f0, 0.6 * f0, 0.025)


def step_stone(rng):
    """A boot on flagstones: heel thump, a dry gritty scuff, a few loose grains."""
    t = t_axis(0.22)
    x = step_body(t, rng) + 0.55 * burst(t, rng, (1500, 6000), 0.012, rng.uniform(0.004, 0.012))
    x += 0.25 * grains(t, rng, 300, (3000, 9000), 0.002, 0.01, 0.09, decay=0.03)
    x += 0.2 * modes(t, [(rng.uniform(380, 460), 1.0), (rng.uniform(900, 1100), 0.5)], 0.02, rng)
    return finish(x, 0.3)


def step_earth(rng):
    """Packed earth and moss: a soft dull thud, muffled, a damp give."""
    t = t_axis(0.22)
    x = 1.1 * step_body(t, rng, 90) + 0.5 * burst(t, rng, (200, 1400), 0.03, 0.005, attack=0.006)
    x += 0.15 * sweep_band(noise(len(t), rng), 600 + 500 * np.clip(t / 0.08, 0, 1), 3.0) * env(t, 0.01, 0.04, 0.01)
    return finish(filt(x, "low", 1800, 4), 0.3)  # Earth swallows the highs


def step_wood(rng):
    """Planks: a hollow knock that rings a moment under the boot, sometimes a little creak."""
    t = t_axis(0.3)
    x = 0.7 * step_body(t, rng, 120) + wood(t, rng.uniform(150, 190), rng, 0.05)
    x += 0.3 * burst(t, rng, (1200, 4000), 0.008, 0.002)
    if rng.uniform() < 0.5:
        x += 0.12 * sweep_band(noise(len(t), rng), 700 + 300 * np.sin(2 * np.pi * 9 * t), 12.0) * swell(t - 0.05, 0.06, 0.14) * (t > 0.05)
    return finish(x, 0.3)


def step_metal(rng):
    """An iron grate: a thud and the bars ringing briefly, a rattle."""
    t = t_axis(0.35)
    x = 0.8 * step_body(t, rng) + 0.5 * metal(t, rng.uniform(520, 640), rng, 0.06, bright=0.7)
    x += 0.25 * grains(t, rng, 160, (2500, 7000), 0.003, 0.0, 0.06, decay=0.03)
    return finish(x, 0.25)


def step_crystal(rng):
    """Black stone set with Aurelia crystal: a stone step, and small shards chiming under the heel."""
    t = t_axis(0.35)
    x = step_body(t, rng) + 0.45 * burst(t, rng, (1500, 6000), 0.01, 0.005)
    for _ in range(3):
        x += 0.12 * modes(t, [(rng.uniform(2800, 5200), 1.0), (rng.uniform(6500, 8000), 0.4)], 0.05, rng,
                          rng.uniform(0.005, 0.03))
    return finish(x, 0.25)


def step_mail(rng):
    """Heavy armour on the move: mail links and plates shifting (layered over a step)."""
    t = t_axis(0.25)
    x = grains(t, rng, 500, (2500, 9000), 0.003, 0.0, 0.15, decay=0.06)
    x += 0.3 * modes(t, [(rng.uniform(1700, 2100), 1.0), (rng.uniform(3900, 4400), 0.5)], 0.03, rng, 0.01)
    return finish(x, 0.3)


# Ambience: a bed per stratum (a seamless loop) and distant sounds the game scatters around the hero

LOOP = 20.0  # Seconds of every bed


def loop_finish(x, xfade=2.0, level=-22):
    """Makes `x` (LOOP + xfade seconds) a seamless loop of LOOP seconds: its tail is crossfaded into its head
    (equal power). Levelled to `level` dBFS RMS over the whole bed, no fade."""
    n, k = int(LOOP * RATE), int(xfade * RATE)
    x = filt(x, "high", 25)
    y = x[:n].copy()
    ramp = np.linspace(0, np.pi / 2, k)
    y[:k] = x[:k] * np.sin(ramp) + x[n:n + k] * np.cos(ramp)
    y *= 10 ** (level / 20) / (np.sqrt(np.mean(y * y)) + 1e-9)
    return np.tanh(y * 1.2) / 1.2


def slow(t, rng, period):
    """A slow random swell (0..1) for the beds, sum of a few sines with periods dividing the loop."""
    v = np.zeros_like(t)
    for k in (1, 2, 3):
        v += np.sin(2 * np.pi * k * t / period + rng.uniform(0, 2 * np.pi)) / k
    return 0.5 + 0.5 * v / 1.84


def amb_bed(rng, act):
    t = t_axis(LOOP + 2.0)
    air = noise(len(t), rng)
    if act == 1:  # The Barracks: still air moving through long halls, a faint whistle
        x = filt(air, "band", (60, 400)) * (0.6 + 0.4 * slow(t, rng, LOOP))
        x += 0.08 * sweep_band(noise(len(t), rng), 900 + 300 * slow(t, rng, LOOP / 2), 14.0) * slow(t, rng, LOOP)
    elif act == 2:  # The Galleries: damp, a low hum, water somewhere
        x = filt(air, "band", (40, 250)) * 0.9 + 0.15 * tone(t, 55) * (0.5 + 0.5 * slow(t, rng, LOOP))
        x += 0.18 * filt(grains(t, rng, 60, (300, 1800), 0.01, sizes=(0.2, 1.0)), "low", 1500)
    elif act == 3:  # The Forges: a furnace roaring far off, the stone humming with it, embers
        x = filt(air, "low", 120) * 2.0 + 0.5 * filt(noise(len(t), rng), "band", (180, 700)) * (0.4 + 0.6 * slow(t, rng, LOOP / 2))
        x += 0.06 * grains(t, rng, 25, (1500, 6000), 0.004)
    else:  # The Hollow Heart: a slow heartbeat in the rock, crystal air, two tones beating
        x = 0.4 * filt(air, "band", (40, 200))
        for beat in np.arange(0.0, LOOP + 2.0, 2.0):
            x += 0.9 * thump(t, 55, 35, 0.12, beat) + 0.5 * thump(t, 48, 32, 0.1, beat + 0.32)
        x += 0.05 * (tone(t, 220) + tone(t, 220.5)) + 0.04 * filt(noise(len(t), rng), "band", (3000, 7000)) * slow(t, rng, LOOP)
    return loop_finish(x)


def amb_drip(rng):
    """A drop falling into a puddle somewhere: a plink with a short rising pitch."""
    t = t_axis(0.4)
    f = rng.uniform(900, 1500)
    x = tone(t, f, f * 1.6, 0.03) * env(t, 0.001, 0.035) + 0.3 * burst(t, rng, (2000, 6000), 0.004)
    return finish(x, 0.4)


def amb_creak(rng):
    """Old timber settling: a slow stick-slip groan."""
    t = t_axis(1.0)
    rate = rng.uniform(40, 90)
    x = grains(t, rng, rate, (300, 1400), 0.006, 0.05, 0.8, sizes=(0.5, 1.0)) * swell(t, 0.4, 0.9)
    x += 0.4 * wood(t, rng.uniform(110, 150), rng, 0.08, 0.05)
    return finish(x, 0.2)


def amb_clang(rng):
    """A hammer on an anvil, far away in the forges: two strokes."""
    t = t_axis(1.6)
    x = np.zeros_like(t)
    base = rng.uniform(380, 460)
    for k, start in enumerate((0.0, rng.uniform(0.45, 0.6))):
        x += (1.0 - 0.3 * k) * metal(t, base, rng, 0.35, start, bright=0.6)
    return finish(filt(x, "low", 3500), 0.2)


def amb_hiss(rng):
    """Steam escaping a vent: a hiss that swells and dies."""
    t = t_axis(1.8)
    x = filt(noise(len(t), rng), "band", (2500, 9000)) * swell(t, rng.uniform(0.2, 0.5), 1.7)
    return finish(x, 0.2)


def amb_chime(rng):
    """Aurelia crystal ringing on its own: a few clear partials, slowly fading."""
    t = t_axis(2.2)
    base = rng.choice([880.0, 987.8, 1174.7, 1318.5])
    x = modes(t, [(base, 1.0), (base * 2.76, 0.4), (base * 5.4, 0.2)], 0.6, rng)
    return finish(x, 0.25)


def amb_stones(rng):
    """Rubble giving way somewhere: a few stones knocking and rolling."""
    t = t_axis(1.2)
    x = np.zeros_like(t)
    when = 0.0
    for _ in range(rng.integers(3, 7)):
        when += rng.uniform(0.03, 0.18)
        x += rng.uniform(0.3, 1.0) * modes(t, [(rng.uniform(300, 900), 1.0), (rng.uniform(1200, 2500), 0.4)],
                                            0.03, rng, when)
    x += 0.3 * grains(t, rng, 120, (1500, 6000), 0.003, 0.0, when + 0.2, decay=0.3)
    return finish(filt(x, "low", 4000), 0.2)


# Creatures: their footfalls, and voices in three families (the game lowers the pitch for bigger creatures)

def voiced(t, f0, rng, formants, jitter=0.03, rough=0.0):
    """A throat: a pulse train at f0 (an array, Hz per sample) with jitter, through formant resonances. `rough`
    adds the rattle of a growl (amplitude flutter around 30 Hz)."""
    f = f0 * (1.0 + jitter * filt(rng.standard_normal(len(t)), "low", 12) * 3)
    phase = np.cumsum(f) / RATE
    pulses = (np.mod(phase, 1.0) < 0.08).astype(float) + 0.3 * noise(len(t), rng) * 0.2
    x = np.zeros_like(t)
    for centre, width, gain in formants:
        x += gain * filt(pulses, "band", (centre - width / 2, centre + width / 2))
    if rough:
        x *= 1.0 - rough * (0.5 + 0.5 * np.sin(2 * np.pi * rng.uniform(26, 34) * t))
    return x


def beast_alert(rng):
    """It has seen you: a throaty growl that rises and breaks into a snarl."""
    t = t_axis(0.8)
    f0 = rng.uniform(70, 95) * (1 + 0.5 * swell(t, 0.3, 0.8))
    x = voiced(t, f0, rng, [(450, 300, 1.0), (1100, 500, 0.6), (2600, 900, 0.25)], rough=0.8) * swell(t, 0.25, 0.78)
    x += 0.25 * filt(noise(len(t), rng), "band", (1500, 4500)) * swell(t, 0.35, 0.7)
    return finish(x, 0.2)


def beast_hurt(rng):
    """A blow that staggers it: a short pained snarl, pitch falling."""
    t = t_axis(0.4)
    f0 = rng.uniform(140, 190) * np.exp(-t / 0.25)
    x = voiced(t, f0 + 60, rng, [(700, 400, 1.0), (1600, 700, 0.6)], rough=0.5) * env(t, 0.005, 0.12)
    return finish(x, 0.25)


def beast_idle(rng):
    """Breathing and the click of chitin, nothing aware yet."""
    t = t_axis(0.9)
    x = 0.6 * filt(noise(len(t), rng), "band", (300, 1400)) * (swell(t, 0.25, 0.45) + 0.7 * swell(t - 0.45, 0.2, 0.4) * (t > 0.45))
    x += 0.4 * grains(t, rng, 30, (2500, 6000), 0.003, 0.1, 0.8)
    return finish(x, 0.2)


def spirit_alert(rng):
    """An echo turns to you: a whispered breath rising into a thin, wavering wail."""
    t = t_axis(1.0)
    f = rng.uniform(380, 480) * (1 + 0.35 * np.clip(t / 0.6, 0, 1)) * (1 + 0.02 * np.sin(2 * np.pi * 6 * t))
    x = 0.4 * (np.sin(2 * np.pi * np.cumsum(f) / RATE) + 0.5 * np.sin(2 * np.pi * np.cumsum(f * 1.503) / RATE))
    x *= swell(t, 0.6, 1.0)
    x += 0.7 * sweep_band(noise(len(t), rng), 1200 + 1800 * np.clip(t / 0.7, 0, 1), 4.0) * swell(t, 0.4, 0.9)
    return finish(x, 0.25)


def spirit_hurt(rng):
    """A memory torn: a glassy shriek, falling fast."""
    t = t_axis(0.45)
    f = rng.uniform(900, 1200) * np.exp(-t / 0.3)
    x = np.sin(2 * np.pi * np.cumsum(f) / RATE) * env(t, 0.004, 0.13)
    x += 0.4 * filt(noise(len(t), rng), "band", (2500, 7000)) * env(t, 0.002, 0.06)
    return finish(x, 0.25)


def spirit_idle(rng):
    """A murmur at the edge of hearing: breath shaped like words, no voice."""
    t = t_axis(1.2)
    x = np.zeros_like(t)
    when = 0.05
    while when < 1.0:
        length = rng.uniform(0.08, 0.2)
        x += sweep_band(noise(len(t), rng), np.full(len(t), rng.uniform(900, 2600)), 6.0) * swell(t - when, length / 2, length) * (t > when)
        when += length + rng.uniform(0.02, 0.1)
    return finish(x, 0.2)


def construct_alert(rng):
    """A construct wakes: stone grinding, then an iron groan rising."""
    t = t_axis(1.0)
    x = 0.8 * grains(t, rng, 220, (200, 1500), 0.008, 0.0, 0.6, sizes=(0.4, 1.0)) * swell(t, 0.3, 0.6)
    f0 = rng.uniform(55, 70) * (1 + 0.4 * np.clip((t - 0.3) / 0.6, 0, 1))
    x += voiced(t, f0, rng, [(250, 200, 1.0), (800, 300, 0.5)], jitter=0.01) * swell(t - 0.3, 0.4, 0.7) * (t > 0.3)
    x += 0.3 * metal(t, rng.uniform(180, 230), rng, 0.4, 0.3, bright=0.3)
    return finish(x, 0.2)


def construct_hurt(rng):
    """A blow on a construct: a crack of stone and a ringing iron clank."""
    t = t_axis(0.5)
    x = 0.8 * burst(t, rng, (600, 4000), 0.02) + 0.6 * metal(t, rng.uniform(260, 330), rng, 0.15, 0.005, 0.6)
    x += 0.5 * thump(t, 90, 50, 0.05)
    return finish(x, 0.25)


def construct_idle(rng):
    """A construct at rest: a low hum and something settling inside it."""
    t = t_axis(1.2)
    x = 0.5 * (tone(t, 48) + 0.5 * tone(t, 96.5)) * swell(t, 0.6, 1.2)
    x += 0.5 * grains(t, rng, 18, (400, 2000), 0.01, 0.2, 1.0, sizes=(0.4, 1.0))
    return finish(x, 0.2)


def crt_step_heavy(rng):
    """A heavy creature's foot: a deep thud and a little stone dust."""
    t = t_axis(0.4)
    x = thump(t, rng.uniform(55, 70), 32, 0.07) + 0.3 * burst(t, rng, (300, 2500), 0.025, 0.004)
    x += 0.15 * grains(t, rng, 120, (1500, 5000), 0.003, 0.02, 0.2, decay=0.08)
    return finish(x, 0.25)


def crt_step_light(rng):
    """Chitin feet on stone: two quick taps."""
    t = t_axis(0.18)
    x = np.zeros_like(t)
    for start in (0.0, rng.uniform(0.03, 0.06)):
        x += modes(t, [(rng.uniform(2200, 3200), 1.0), (rng.uniform(4500, 6000), 0.5)], 0.008, rng, start)
    return finish(x, 0.3)


# Blows by what they land on, and the statuses

def hit_shell(rng):
    """Steel on a stone carapace: a dry crack, chips flying."""
    t = t_axis(0.45)
    x = 1.0 * thump(t, rng.uniform(190, 220), 80, 0.05)
    x += 0.9 * modes(t, [(rng.uniform(620, 720), 1.0), (1500, 0.7), (2700, 0.45)], 0.035, rng)
    x += 0.7 * burst(t, rng, (1200, 6000), 0.012)
    x += 0.35 * grains(t, rng, 90, (1800, 6000), 0.004, 0.03, 0.3, decay=0.1)  # Chips
    return finish(x)


def hit_metal(rng):
    """Steel on forged plate: a short clang with a body behind it."""
    t = t_axis(0.55)
    x = 0.9 * metal(t, rng.uniform(520, 600), rng, 0.16, bright=0.8)
    x += 0.9 * thump(t, 170, 70, 0.06)
    x += 0.6 * burst(t, rng, (2500, 9000), 0.007)
    return finish(x, 0.25)


def hit_spirit(rng):
    """Steel through something that is barely there: a breath torn, a glassy after-ring."""
    t = t_axis(0.6)
    x = 0.9 * sweep_band(noise(len(t), rng), 2600 - 1800 * np.clip(t / 0.25, 0, 1), 2.5) * env(t, 0.004, 0.12)
    x += 0.5 * modes(t, [(rng.uniform(1300, 1450), 1.0), (2110, 0.6), (3350, 0.4)], 0.14, rng)
    x += 0.6 * thump(t, 130, 60, 0.05)
    return finish(x, 0.3)


def charged(rng):
    """The heavy is ready: a low swell and a glint of steel on top."""
    t = t_axis(0.5)
    x = 0.6 * tone(t, 110, 165) * swell(t, 0.12, 0.4)
    x += 0.5 * metal(t, 1500, rng, 0.2, 0.05, bright=0.5)
    return finish(x, 0.3)


def blood_burst(rng):
    """Wounds giving way: a wet pop and a spatter."""
    t = t_axis(0.55)
    x = 1.1 * thump(t, 120, 45, 0.09)
    x += 1.0 * burst(t, rng, (250, 1600), 0.07)
    x += 0.6 * grains(t, rng, 120, (700, 3200), 0.006, 0.03, 0.4, decay=0.12)
    return finish(x)


def shatter(rng):
    """Ice breaking: a hard crack, then shards ringing down."""
    t = t_axis(0.9)
    x = 1.0 * burst(t, rng, (1500, 9000), 0.012) + 0.7 * thump(t, 210, 90, 0.05)
    for k in range(7):
        at = 0.02 + 0.06 * k + rng.uniform(0, 0.03)
        x += 0.35 * modes(t, [(rng.uniform(2200, 5200), 1.0), (rng.uniform(5200, 7800), 0.5)], 0.06, rng, at) / (1 + 0.3 * k)
    return finish(x, 0.3)


def steam(rng):
    """Fire meeting frost: a hard hiss that opens and dies."""
    t = t_axis(0.95)
    x = 1.0 * sweep_band(noise(len(t), rng), 2400 + 3200 * np.clip(t / 0.3, 0, 1), 1.2) * env(t, 0.012, 0.3)
    x += 0.7 * thump(t, 100, 45, 0.12)
    return finish(x, 0.3)


# Interface: no room, quiet, short

def click(rng):
    """A menu move: a soft dull tap on stone."""
    t = t_axis(0.12)
    x = modes(t, [(rng.uniform(1700, 1900), 1.0), (3100, 0.4)], 0.018, rng) + 0.5 * burst(t, rng, (500, 3000), 0.006)
    return finish(x, 0.3)


SOUNDS = {
    "swing": (lambda r: swing(r), 3), "swing_heavy": (lambda r: swing(r, True), 2), "hit": (hit, 4),
    "crit": (crit, 2), "player_hit": (player_hit, 3), "block": (block, 3), "parry": (parry, 2),
    "guard_break": (guard_break, 1), "roll": (roll, 3), "tell": (tell, 2), "kill": (kill, 2), "cast": (cast, 2),
    "boom": (boom, 2), "souls": (souls, 2), "pickup": (pickup, 2), "drink": (drink, 2), "rest": (rest, 1),
    "relic": (relic, 1), "buy": (buy, 2), "forge": (forge, 1), "chest": (chest, 2), "gate": (gate, 1),
    "prop_break": (prop_break, 3), "hit_shell": (hit_shell, 3), "hit_metal": (hit_metal, 3),
    "hit_spirit": (hit_spirit, 3), "charged": (charged, 1), "blood_burst": (blood_burst, 2), "shatter": (shatter, 2),
    "steam": (steam, 2), "equip": (equip, 2), "second_wind": (second_wind, 1), "click": (click, 2),
    "step_stone": (step_stone, 4), "step_earth": (step_earth, 4), "step_wood": (step_wood, 4),
    "step_metal": (step_metal, 3), "step_crystal": (step_crystal, 3), "step_mail": (step_mail, 3),
    "amb_a1": (lambda r: amb_bed(r, 1), 1), "amb_a2": (lambda r: amb_bed(r, 2), 1),
    "amb_a3": (lambda r: amb_bed(r, 3), 1), "amb_a4": (lambda r: amb_bed(r, 4), 1),
    "amb_drip": (amb_drip, 3), "amb_creak": (amb_creak, 2), "amb_clang": (amb_clang, 2), "amb_hiss": (amb_hiss, 2),
    "amb_chime": (amb_chime, 3), "amb_stones": (amb_stones, 2),
    "beast_alert": (beast_alert, 3), "beast_hurt": (beast_hurt, 3), "beast_idle": (beast_idle, 2),
    "spirit_alert": (spirit_alert, 2), "spirit_hurt": (spirit_hurt, 3), "spirit_idle": (spirit_idle, 2),
    "construct_alert": (construct_alert, 2), "construct_hurt": (construct_hurt, 3), "construct_idle": (construct_idle, 2),
    "crt_step_heavy": (crt_step_heavy, 3), "crt_step_light": (crt_step_light, 3),
}


def write(name, x):
    os.makedirs(OUT, exist_ok=True)
    path = os.path.join(OUT, name + ".wav")
    data = (np.clip(x, -1, 1) * 32767).astype(np.int16)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data.tobytes())
    print(f"wrote {path} {len(x) / RATE:.2f}s peak {np.abs(x).max():.2f}")


for name, (build, takes) in SOUNDS.items():
    if ONLY and name not in ONLY:
        continue
    for old in [f for f in os.listdir(OUT) if f.startswith(f"sfx_{name}_")] if os.path.isdir(OUT) else []:
        if old[len(f"sfx_{name}_"):-4].isdigit():  # Fewer takes than before: drop the extra files
            os.remove(os.path.join(OUT, old))
    for k in range(takes):
        write(f"sfx_{name}_{k + 1}", build(np.random.default_rng(SEED * 1000 + k * 37 + sum(map(ord, name)))))
