"""Render Jukebox Song, its interchangeable instruments and a stereo preview.

Run with Python 3, NumPy, SciPy, SoundFile and FFmpeg. All instruments are
synthesized here or use the Starfighter drum synthesizer in kit.py.
"""
from itertools import product
from pathlib import Path
import subprocess

import numpy as np
import soundfile as sf
from scipy import signal
from scipy.ndimage import maximum_filter1d, gaussian_filter1d

import kit


ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "assets/audio/jukebox"
RATE = 32000
TEMPO = 96
STEP = RATE * 15 // TEMPO  # One sixteenth at 96 bpm is exactly 5,000 frames.
BARS = 32
FRAMES = STEP * 16 * BARS
TAU = 2 * np.pi
RNG = np.random.default_rng(197912)


def tone(pitch, length, release):
    gate = length * STEP / RATE
    t = np.arange(round((gate + release) * RATE)) / RATE
    f = 440 * 2 ** ((pitch - 69) / 12)
    env = np.clip(1 - (t - gate) / release, 0, 1) ** 2
    return t, f, env


def noise(t, lo, hi):
    band = signal.butter(2, (lo, hi), btype="bandpass", fs=RATE, output="sos")
    x = signal.sosfilt(band, RNG.standard_normal(len(t)))
    return x / x.std()


def bass(pitch, length, slide=0, pop=False):
    # A centred fingerstyle fundamental, picked octave and a little fret clack.
    t, f, env = tone(pitch, length, .044)
    phase = TAU / RATE * np.cumsum(f * 2 ** ((slide * np.exp(-t * 25) + .5 * np.exp(-t * 94)) / 12))
    body = np.sin(phase) + .36 * np.sin(2 * phase + .27)
    body += .17 * np.sin(3 * phase + .65) + .095 * np.sin(5 * phase)
    pluck = sum(np.sin(h * phase + .003 * h * h) / h for h in range(4, 21))
    body += (2.9 if pop else 1.2) * pluck * np.exp(-t * 19)
    body += (.25 if pop else .08) * noise(t, 670, 4100) * np.exp(-t * 95)
    return np.tanh(body * 1.4) * env * (1 - np.exp(-t * 500)) * np.exp(-t * 1.35)


def whistle(pitch, length, slide):
    # Mono portamento, delayed vibrato and a breathy, narrow pulse over a sine.
    t, f, env = tone(pitch, length, .103)
    cents = 16 * np.sin(TAU * 5.3 * t) * np.clip((t - .105) * 4, 0, 1)
    phase = TAU / RATE * np.cumsum(f * 2 ** ((slide * np.exp(-t * 24) + cents / 100) / 12))
    pulse = np.sin(phase) + .26 * np.sin(2 * phase + .27 * np.sin(9 * t))
    pulse += .15 * np.sin(3 * phase) + .076 * np.sin(4 * phase + .6)
    return pulse * env * (1 - np.exp(-t * 77)) * (.79 + .21 * np.exp(-t * 4))


def tine(pitch, length):
    t, f, env = tone(pitch, length, .24)
    phase = TAU * f * t
    hammer = 1.22 * np.exp(-8 * t) + .21
    key = np.sin(phase + hammer * np.sin(2.003 * phase))
    key += .32 * np.sin(2.002 * phase + hammer * np.sin(phase))
    key += .18 * np.sin(7.012 * phase) * np.exp(-18 * t)
    return key * (1 - np.exp(-280 * t)) * env * np.exp(-1.65 * t)


def string(pitch, length, muted, wah):
    # Moving resonant peak across the string's harmonics approximates a wah
    # pedal. The damped strokes keep the strumming hand audible in the gaps.
    t, f, env = tone(pitch, length, .034)
    phase = TAU * f * (t + .00016 * (1 - np.exp(-90 * t)))
    cutoff = 650 + wah * 1750 * np.exp(-12 * t)
    chord = np.zeros_like(t)
    for h in range(1, min(20, int(7400 / f))):
        peak = 1 / (1 + ((h * f - cutoff) / 360) ** 2)
        pickup = np.sin(h * .48) * np.sin(h * .78) / h ** .65
        chord += pickup * (.33 + 1.6 * peak) * np.sin(phase * h) * np.exp(-t * h * 1.26)
    pick = noise(t, 1400, 5500) * np.exp(-t * 85)
    if muted:
        chord = (.33 * chord + .25 * pick) * np.exp(-t * 54)
    else:
        chord = (chord + .14 * pick) * np.exp(-t * 5)
    return np.tanh(1.94 * chord) * env * (1 - np.exp(-t * 1100))


def clap():
    t = np.arange(int(RATE * .26)) / RATE
    bursts = sum(np.exp(-np.abs(t - d) * 325) for d in (.002, .011, .019, .027))
    return noise(t, 840, 6100) * (bursts + .36 * np.exp(-t * 16)) * .46


def place(track, step, sound, gain, pan=0, behind=0):
    # Nudge alternate sixteenths, then lay the backbeat a few ms behind.
    swing = .105 if int(np.floor(step + .001)) % 2 else 0
    start = round((step + swing) * STEP + behind * RATE) % FRAMES
    audio = sound[:, None] if sound.ndim == 1 else sound
    audio = audio * gain * np.sqrt([1 - pan, 1 + pan])
    count = min(len(audio), FRAMES - start)
    track[start:start + count] += audio[:count]
    track[:len(audio) - count] += audio[count:]


def rhythm(track):
    sounds = {key: signal.resample_poly(sample, RATE, kit.sr, axis=0)
              for key, sample in kit.kit().items() if key not in ("boom", "ride")}
    clap_l, clap_r = clap(), clap()
    pumps = np.zeros(FRAMES, np.float32)
    for bar in range(BARS):
        start = bar * 16
        fill = bar % 8 == 7
        if bar in (19, 31):
            kicks = [0, 3, 6, 8]
        else:
            kicks = ([0, 3, 7, 8, 10], [0, 6, 8, 11, 14], [0, 3, 6, 10], [0, 6, 8, 10, 15])[bar % 4]
        for step in kicks:
            strength = .73 if step in (3, 7, 11, 15) else 1
            place(track, start + step, sounds["kick"], strength)
            t = np.arange(STEP * 2) / RATE
            duck = .35 * strength * np.exp(-t * 16) * (1 - np.exp(-t * 620))
            pos = round((start + step + (.105 if step % 2 else 0)) * STEP)
            pumps[(pos + np.arange(len(t))) % FRAMES] += duck
        for step in (4, 12):
            place(track, start + step, sounds["snare"], .9, behind=.012)
            place(track, start + step, clap_l, .41, -.66, .003)
            place(track, start + step, clap_r, .4, .66, .017)
        for step in ([3, 10, 13] if fill else [7, 15] if bar % 2 == 0 else [3, 9]):
            place(track, start + step, sounds["ghost"], RNG.uniform(.09, .18), -.15, .011)
        for step in range(16):
            if step % 2 and (bar < 4 or bar in (16, 17, 18) or RNG.random() < .27):
                continue
            opening = (step == 14 and bar % 2 == 1) or (step == 6 and bar % 4 == 2)
            level = .245 if opening else (.195, .068, .137, .084)[step % 4]
            place(track, start + step, sounds["open" if opening else "closed"],
                  level * RNG.uniform(.83, 1.05), -.29, RNG.uniform(-.005, .005))
        if bar % 4 == 3:
            pattern = [(13, "midtom"), (14, "lowtom"), (15, "snare")] if fill else [(14, "ghost"), (15, "ghost")]
            for step, drum in pattern:
                place(track, start + step, sounds[drum], .41 if fill else .24, (step - 14) * .44)
        if bar in (4, 12, 20, 28):
            place(track, start, sounds["crash"], .2, .21)
    return 1 - pumps


# Inversions avoid jumps in the rhythm section. Each chord supplies the bass
# root, electric piano voicing and four upper strings of the guitar.
CHORDS = {
    "Em9": (28, [55, 59, 62, 66], [62, 66, 67, 71]),
    "A13": (33, [55, 59, 61, 66], [61, 66, 67, 71]),
    "Cmaj9": (36, [52, 55, 59, 62], [59, 62, 64, 67]),
    "B7": (35, [51, 57, 62, 66], [57, 62, 63, 66]),
    "Gmaj9": (31, [54, 57, 59, 62], [62, 66, 69, 71]),
    "F#m7": (30, [54, 57, 61, 64], [61, 64, 66, 69]),
}
VAMP = ["Em9", "A13", "Em9", "A13", "Em9", "A13", "Cmaj9", "B7"]
CHANGES = VAMP * 2 + ["Gmaj9", "F#m7", "Em9", "B7"] + VAMP + VAMP[-4:]


def backing(foundry, relay, outcasts):
    for bar, name in enumerate(CHANGES):
        root, keys, guitar = CHORDS[name]
        start = bar * 16
        next_root = CHORDS[CHANGES[(bar + 1) % BARS]][0]
        third = 3 if name in ("Em9", "F#m7") else 4
        riff = [
            (0, 2.1, 0), (3, .6, 12), (6, 1.45, 7), (8, .65, 10),
            (10, 1.75, 12), (13, .54, 7), (14, .75, third)
        ] if bar % 2 == 0 else [
            (0, 3.2, 0), (5, .5, 12), (6, .7, 7), (8, 2.55, 0),
            (11, .5, third), (13, .61, 7), (14, .73, 0)
        ]
        if name.endswith("maj9"):
            riff = [(0, 3.5, 0), (5, .65, 7), (6, 1.7, 11), (10, 1.2, 12), (13, 1.26, 7)]
        if name == "B7":
            riff = [(0, 2.4, 0), (3, .6, 7), (6, .7, 12), (8, 1.1, 7), (10, 1.45, 0)]
        if bar not in (19, 31):
            riff.append((15, .73, next_root - root + (1 if next_root < root else -1)))
        if bar in (16, 17):
            riff = riff[:3] + [(8, 4.4, 0)]
        for step, length, interval in riff:
            slide = -2.5 if step == 0 and bar % 4 == 0 else 0
            note = bass(root + interval, length, slide, interval == 12)
            place(foundry, start + step, note, .83 if length < 1 else 1, behind=.004)

        for step, length, level in [(0, 5.8, .93), (7, 1.1, .54), (10, 3.5, .84)]:
            for i, pitch in enumerate(keys):
                place(relay, start + step, tine(pitch, length), level * .15,
                      -.4 + .22 * i, i * .008 + .009)
        strokes = [(1, False), (2, True), (3, False), (5, True), (6, False),
                   (9, True), (10, False), (11, True), (13, False), (15, True)]
        if bar % 2:
            strokes = [(0, True), (2, False), (3, True), (5, False), (7, False),
                       (8, True), (9, False), (11, True), (14, False)]
        if bar in (16, 17, 18, 19):
            strokes = [(2, False), (5, True), (7, False), (10, False)]
        for step, muted in strokes:
            notes = guitar if step % 2 == 0 else guitar[::-1]
            wah = .53 + .4 * np.sin(TAU * (step + 2 * bar) / 8)
            length = .24 if muted else .58 if step % 2 else .87
            level = RNG.uniform(.24, .36) if muted else RNG.uniform(.35, .49)
            for i, pitch in enumerate(notes):
                note = string(pitch + RNG.uniform(-.035, .035), length, muted, wah)
                place(outcasts, start + step, note, level, .25, i * .006 - .008)


def phrases():
    # The first two bars answer one another. Leave whole bars open to the
    # rhythm section, then take the final answer higher on the last chorus.
    calls = [
        [(2, 2.6, 71), (5, .65, 74), (6, 3.5, 76), (11, 1.4, 79), (14, 1.8, 76)],
        [(0, 2.9, 73), (3, .75, 71), (5, 1.3, 69), (7, 4.6, 66)],
        [(3, 1.3, 67), (5, .66, 69), (6, 4.6, 71), (11, 1.6, 74), (14, 1.5, 71)],
        [(0, 5.5, 69), (7, 1.4, 66), (10, 3.6, 64)],
        [(1, 1.5, 76), (3, 2.7, 79), (6, 3.7, 81), (11, 1.7, 79), (14, 1.6, 76)],
        [(0, 3.4, 78), (5, .7, 76), (6, 5.5, 73), (13, 1.4, 71)],
        [(0, 2.5, 67), (3, 1.4, 71), (5, 2.1, 74), (8, 4.5, 76)],
        [(0, 3.55, 75), (5, 1.7, 78), (8, 3.7, 71)],
    ]
    order = {2: 2, 3: 3, 9: 1, 10: 2, 12: 4, 13: 5, 14: 6, 15: 7,
             16: 2, 17: 3, 18: 0, 19: 7, 28: 4, 29: 5, 30: 6, 31: 7}
    for start in (4, 20):
        for i in range(4):
            order[start + i] = i
    for bar, phrase in sorted(order.items()):
        yield bar, calls[phrase]


def hook(track):
    for bar, notes in phrases():
        last = None
        for step, length, pitch in notes:
            glide = -.85 if last is None else (last - pitch) * .79
            note = whistle(pitch, length, glide)
            place(track, 16 * bar + step, note, .45, -.08, .008)
            for delay, gain, pan in [(3, .103, .68), (6, .052, -.74)]:
                place(track, 16 * bar + step + delay, note, gain, pan, .008)
            last = pitch


def balance(tracks):
    # Circular processing lets the final chord and room decay carry into bar 1.
    for name, track in tracks.items():
        if name not in ("foundry", "slap"):
            width = {"drums": .045, "relay": .15, "outcasts": .26, "brass": .19, "keys": .22}[name]
            track += width * np.roll(track[:, ::-1], int(RATE * .019), axis=0)
            for i, delay in enumerate((.042, .063, .091, .121, .179, .252, .347)):
                track += width * .52 ** (1 + i / 2) * np.roll(track[:, ::-1], int(RATE * delay), axis=0)
        rms = {"drums": .122, "foundry": .096, "relay": .058, "outcasts": .043,
               "brass": .055, "slap": .095, "keys": .043}[name]
        track *= rms / np.sqrt(np.mean(track ** 2))


def mix(tracks):
    balance(tracks)
    # Apply one shared limiter envelope so that the four sides remain additive.
    peak = np.max(abs(sum(tracks.values())), axis=1)
    guard = maximum_filter1d(peak, 780, mode="wrap")
    trim = gaussian_filter1d(np.minimum(1, .76 / np.maximum(guard, .001)), 82, mode="wrap")
    for track in tracks.values():
        track *= trim[:, None]


def write_stem(name, track):
    path = OUT / f"funk-{name}.ogg"
    sf.write(path, track, RATE, format="OGG", subtype="VORBIS", compression_level=.58)
    decoded, rate = sf.read(path, dtype="float32")
    assert rate == RATE and decoded.shape == track.shape
    return decoded


def render():
    tracks = {name: np.zeros((FRAMES, 2), np.float32)
              for name in ("drums", "relay", "foundry", "outcasts")}
    duck = rhythm(tracks["drums"])
    backing(tracks["foundry"], tracks["relay"], tracks["outcasts"])
    hook(tracks["relay"])
    tracks["foundry"] *= duck[:, None]
    mix(tracks)
    OUT.mkdir(parents=True, exist_ok=True)
    preview = np.zeros_like(tracks["drums"])
    for name, track in tracks.items():
        preview += write_stem(name, track)
    assert np.max(abs(preview)) < 1
    subprocess.run(["ffmpeg", "-nostdin", "-loglevel", "error", "-y", "-f", "f32le",
                    "-ar", str(RATE), "-ac", "2", "-i", "-", "-c:a", "libmp3lame",
                    "-b:a", "192k", "-metadata", "title=Jukebox Song", "-metadata",
                    "album=Rift Wars", ROOT / "concepts/music/Jukebox Song.mp3"],
                   input=preview.astype("<f4").tobytes(), check=True)


def horn(pitch, length, fall=False):
    # Scoop into the note before the bell brightens. Only the end of each
    # phrase falls away, which lets the whole section breathe together.
    t, f, env = tone(pitch, length, .073)
    bend = -.89 * np.exp(-t * 60) + .07 * np.sin(TAU * 5.1 * t)
    if fall:
        bend -= 3.5 * np.clip((t - length * STEP / RATE + .065) / .14, 0, 1) ** 2
    phase = TAU / RATE * np.cumsum(f * 2 ** (bend / 12))
    brightness = .47 + .46 * (1 - np.exp(-t * 95)) * np.exp(-t * 4)
    section = sum(brightness ** (h - 1) * np.sin(h * phase + h * h * .03)
                  for h in range(1, 10))
    return np.tanh(section * 1.32) * env * (1 - np.exp(-t * 109)) * np.exp(-t * 1.16)


def brass_section(track):
    hook_bars = dict(phrases())
    for bar, name in enumerate(CHANGES):
        start = 16 * bar
        # Split the lead between slightly detuned trumpets and a low trombone.
        notes = hook_bars.get(bar, [])
        for i, (step, length, pitch) in enumerate(notes):
            end = i == len(notes) - 1
            gate = length * (.82 if end else .71)
            place(track, start + step, horn(pitch - .045, gate, end), .37, -.57, .003)
            place(track, start + step, horn(pitch + .054, gate, end), .27, .58, .014)
            place(track, start + step, horn(pitch - 12, gate, end), .41, .08, .01)
        # Short voiced answers during the rests keep harmony in the mix
        # even when the pianist on the Relay deck has been swapped out.
        stabs = [(0, 1.24), (6, .74), (10, 1.94), (14, .65)] if not notes else [(0, 1.54), (10, .88)]
        for step, length in stabs:
            for i, pitch in enumerate(CHORDS[name][1]):
                place(track, start + step, horn(pitch, length), .10 if notes else .21,
                      -.42 + .25 * i, i * .004)


def slap_bass(pitch, length, popped, rng):
    t, f, env = tone(pitch, length, .042)
    phase = TAU * f * (t + .0026 * (1 - np.exp(-68 * t)))
    # The bright octave pops contrast with rubbery, thumbed low notes.
    click = signal.sosfilt(signal.butter(2, [980, 5600], "bandpass", fs=RATE, output="sos"),
                           rng.standard_normal(t.size))
    buzz = (2.1 if popped else .84) * np.exp(-t * 20)
    vibration = np.sin(phase + buzz * np.sin(3 * phase))
    vibration += .65 * np.sin(2 * phase + buzz * np.sin(5 * phase)) * np.exp(-t * 8)
    vibration += .23 * np.sin(3 * phase) + (.98 if popped else .54) * click * np.exp(-t * 91)
    return np.tanh(vibration * 1.42) * env * (1 - np.exp(-t * 1110)) * np.exp(-t * 2.25)


def clavinet(pitch, length):
    t, f, env = tone(pitch, length, .041)
    phase = TAU * f * t
    # Two combs represent a hammer strike off centre and a bridge pickup.
    pluck = sum(np.sin(h * .44) * np.sin(h * 1.22) * np.sin(phase * h) *
                np.exp(-t * (4.5 + h * 1.88)) / h ** .52 for h in range(1, 15))
    return np.tanh(2.5 * pluck) * env * (1 - np.exp(-t * 1900))


def alternate_groove(slap, keys):
    rng = np.random.default_rng(14002)
    for bar, name in enumerate(CHANGES):
        start = 16 * bar
        root, chord, _ = CHORDS[name]
        line = [(0, 1.65, 0), (2, .39, 12), (3, .89, 0), (6, .59, 7),
                (7, .62, 12), (8, 1.9, 0), (11, .56, 12), (13, 1.5, 7)]
        if bar % 2:
            line = [(0, 2.9, 0), (3, .7, 12), (5, .47, 0), (6, 1.27, 7),
                    (8, .67, 12), (10, 1.4, 0), (12, .6, 7), (14, .6, 12)]
        if 16 <= bar < 20:
            line = [(0, 3.5, 0), (6, 1.4, 12), (8, 2.9, 7)]
        if bar % 8 == 7:
            line = line[:5]
        for step, length, interval in line:
            note = slap_bass(root + interval, length, interval == 12, rng)
            place(slap, start + step, note, .85 if interval else 1, behind=.007)
        # Alternate octave punches with short, syncopated chord responses.
        for step in ((1, 4, 7, 9, 13, 15) if bar % 2 else (2, 5, 7, 10, 12, 14)):
            if step % 3 == 1:
                place(keys, start + step, clavinet(root + 24, 1.4), .94, -.27)
            else:
                for i, pitch in enumerate(chord[1:]):
                    place(keys, start + step, clavinet(pitch, .67 if step % 2 else 1.4),
                          .51, .11 + i * .18, i * .004)


def render_alternates():
    tracks = {name: np.zeros((FRAMES, 2), np.float32) for name in ("brass", "slap", "keys")}
    brass_section(tracks["brass"])
    alternate_groove(tracks["slap"], tracks["keys"])
    balance(tracks)
    originals = {name: sf.read(OUT / f"funk-{name}.ogg", dtype="float32")[0]
                 for name in ("drums", "relay", "foundry", "outcasts")}
    options = [("relay", "brass"), ("foundry", "slap"), ("outcasts", "keys")]
    # The stock mix is already mastered. Limit only new parts and account for
    # the instantaneous headroom left by every possible combination of decks.
    headroom = np.ones(FRAMES, np.float32)
    for names in product(*options):
        fixed = originals["drums"] + sum(originals[n] for n in names if n in originals)
        extra = sum(tracks[n] for n in names if n in tracks)
        allowed = (.80 - np.sign(extra) * fixed) / np.maximum(np.abs(extra), .001)
        headroom = np.minimum(headroom, allowed.min(axis=1))
    trim = gaussian_filter1d(-maximum_filter1d(-headroom, 720, mode="wrap"), 78, mode="wrap")
    for name, track in tracks.items():
        tracks[name] = write_stem(name, track * trim[:, None])
    available = originals | tracks
    for names in product(*options):
        mixdown = originals["drums"] + sum(available[n] for n in names)
        assert np.max(abs(mixdown)) < 1, names


if __name__ == "__main__":
    render()
    render_alternates()
