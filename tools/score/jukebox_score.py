"""Render the four Starfighter jukebox cuts with bank.py's synth and dependencies."""
import argparse
import tempfile
from functools import lru_cache

import numpy as np
import soundfile as sf

from bank import OUT, RATE, Score, build_synth, frequency, kit
from themes import sky, iron, burn, black


DESTINATION = OUT.parent / "jukebox"
MIX_RATE = 32000
THEMES = ((sky, 120, 38), (iron, 134.4, 28), (burn, 168, 30), (black, 150, 37))
SWAPS = {"relay": "brass", "foundry": "slap", "outcasts": "keys"}


def string_voice(note, gate, slide, bend, variant, slap):
    """A thumbed electric bass or stereo FM tines on the guitar's power fifth."""
    t = np.arange(round((gate + (.041 if slap else .24)) * RATE)) / RATE
    detune = slide * np.exp(-32 * t) + bend * np.minimum(t / gate, 1)
    if slap:
        detune += 1.5 * np.exp(-140 * t)
    phase = np.cumsum(2 * np.pi * frequency(note) * 2 ** (detune / 12) / RATE)
    if slap:
        # The short metallic pop decays much faster than the vibrating string.
        body = np.sin(phase) + .47 * np.sin(2 * phase) * np.exp(-7 * t)
        bark = np.sin(3 * phase + 2.6 * np.sin(2 * phase) * np.exp(-45 * t))
        buzz = np.sin(8.02 * phase) + .43 * np.sin(12.04 * phase)
        x = body + .57 * bark * np.exp(-13 * t) + .46 * buzz * np.exp(-47 * t)
        x = np.tanh(x * 1.24) * (.4 + .6 * np.exp(-8 * t))
        stereo = np.column_stack((x, x))
    else:
        tone = np.zeros_like(t)
        for ratio, level in ((1, .4), (1.4983, .62), (2, 1), (4, .39)):
            p = phase * ratio
            tine = (1.38 + .08 * variant) * np.sin(3.007 * p) * np.exp(-17 * t)
            tone += level * np.sin(p + tine + .18 * np.sin(1.003 * p))
        chorus = .15 * np.sin(phase * 2.013 + np.sin(t * 27))
        stereo = np.column_stack((tone + chorus, tone - chorus)) * np.exp(-4.6 * t[:, None])
    envelope = np.minimum(t / .0018, 1) * np.clip((t[-1] - t) / (t[-1] - gate), 0, 1)**2
    stereo *= envelope[:, None]
    return (stereo / np.sqrt(np.mean(stereo[t < gate] ** 2))).astype(np.float32)


class AlternateScore(Score):
    """Replay the written parts on different instruments with identical timing."""
    @lru_cache(maxsize=256)
    def voice(self, name, dur, midi, bright, slide, bend, var):
        if name in ("bass", "drive", "reese", "guitar"):
            return string_voice(midi, dur * self.tick, slide, bend, var, name != "guitar")
        if name == "lead":
            name = "brass"
        elif name == "pulse":
            name = "stab"
        return super().voice(name, dur, midi, bright, slide, bend, var)


def arrange(index, synth, drums, score_type=Score):
    theme, bpm, root = THEMES[index]
    score = score_type(index, bpm, root, synth, drums)
    # Keep the signature synth melody on its own fader throughout the call and response.
    score.arrange(theme, "relay", "relay")
    if theme in (sky, burn):
        # Slipstream's guitar originally enters at the boss. Give the patrol
        # a muted answer. Afterburn gets a new guitar part against the break.
        changes = ((0, 3, -4, -2, 0, 1, -4, -5) if theme == sky else
                   (0, 8, 3, -2, 5, 8, -2, 7, 0, -2, 8, 5, 0, 8, 3, -2))
        for bar, shift in enumerate(changes, start=8):
            note = root + 12 + shift
            if theme == sky:
                riff = ((0, 2.3), (6, 1.2), (11, 1.4)) if bar % 2 else ((3, 1.2), (10, 2.5))
            else:
                riff = ((0, 4.5), (7, 1.2), (10, 1.8)) if bar % 2 else ((0, 2.4), (6, 1.2), (10, 3.8))
            for offset, gate in riff:
                score.n("guitar", bar * 16 + offset, gate, note, .069, -.12, .87)
    return score


def deck(patch):
    if patch in ("lead", "pulse"):
        return "relay"
    if patch in ("drive", "reese", "bass", "brass", "stab"):
        return "foundry"
    if patch == "guitar":
        return "outcasts"
    return "drums"


def render_stems(score, names=("drums", "relay", "foundry", "outcasts")):
    # The kick drives the same ducking envelope in each pass. A silent
    # copy keeps the bass pumping even if the kit fader is pulled down.
    events = score.events
    silent = np.zeros_like(score.drums["kick"])
    for name in names:
        score.events = []
        for event in events:
            if deck(event[1]) == name:
                score.events.append(event)
            elif event[1] == "kick":
                score.events.append((*event[:2], silent, *event[3:]))
        audio = score.render(128, 384)
        # Open with the hook, let the patrol breathe, then build to the
        # downbeat again. Rotate after rendering so tails cross both joins.
        audio = np.roll(audio, -len(audio) // 2, axis=0)
        yield name, resample(audio)


def resample(audio):
    # A periodic Fourier resample preserves the exact loop length and phase.
    frames = round(len(audio) * MIX_RATE / RATE)
    hz = np.fft.rfftfreq(len(audio), 1 / RATE)[:frames // 2 + 1]
    db = np.interp(hz, [0, 20, 40, 95, 340, 850, 2800, 12000, 15500, 16000],
                   [-80, -16, -1, -1, -3.4, 0, .3, 0, -12, -80])
    spectrum = np.fft.rfft(audio, axis=0)[:len(hz)]
    spectrum *= (10 ** (db / 20) * frames / len(audio))[:, None]
    return np.fft.irfft(spectrum, n=frames, axis=0).astype(np.float32)


def write_mix(number, stems):
    # Bring the sparser rhythm guitars forward now they have a dedicated deck.
    stems["outcasts"] *= {1: 1.9, 6: 1.05, 11: 1.65, 16: 1.25}[number]
    mix = sum(stems.values())
    # Link the four decks and both channels. The original balance is
    # recovered by summing the exports at unity, even on the loudest hits.
    level = np.max(abs(mix), axis=1)
    gain = .16 / np.sqrt(np.mean(mix ** 2))
    peak = level * gain
    scale = np.full_like(peak, gain)
    loud = peak > .54
    ceiling = .54 + .22 * np.tanh((peak[loud] - .54) / .22)
    scale[loud] *= ceiling / peak[loud]
    for name, audio in stems.items():
        path = DESTINATION / f"{number}-{name}.ogg"
        sf.write(path, audio * scale[:, None], MIX_RATE, subtype="VORBIS", compression_level=.54)
    print(f"Rendered {number}: {len(mix)} frames", flush=True)


def write_alternates(number, score):
    # Match the decoded records, so swapping a part keeps its fader position.
    for name, audio in render_stems(score, SWAPS):
        original, rate = sf.read(DESTINATION / f"{number}-{name}.ogg", dtype="float32")
        assert rate == MIX_RATE and audio.shape == original.shape
        audio *= np.sqrt(np.mean(original**2) / np.mean(audio**2))
        path = DESTINATION / f"{number}-{SWAPS[name]}.ogg"
        sf.write(path, audio, MIX_RATE, subtype="VORBIS", compression_level=.54)
    print(f"Rendered {number} alternates", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--alternates-only", action="store_true", help="Use existing mixes for level matching")
    args = parser.parse_args()
    DESTINATION.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory() as folder:
        synth = build_synth(folder)
        drums = kit()
        for index in range(len(THEMES)):
            number = 1 + 5 * index
            if not args.alternates_only:
                score = arrange(index, synth, drums)
                write_mix(number, dict(render_stems(score)))
            alternate = arrange(index, synth, drums, AlternateScore)
            write_alternates(number, alternate)
            AlternateScore.voice.cache_clear()
            Score.voice.cache_clear()
