"""Render the cross-song cassette bank. Requires C++17, NumPy, SciPy and SoundFile.

All tapes start on the downbeat of the same 16-bar chorus at 120 BPM. Run
with 'python tools/score/jukebox_mix.py' to rebuild just the mix/ directory.
"""
import tempfile

import numpy as np
import soundfile as sf
from scipy.ndimage import gaussian_filter1d, maximum_filter1d

import jukebox_song as funk
from bank import Score, build_synth, kit
from jukebox_score import AlternateScore, DESTINATION, MIX_RATE, SWAPS, arrange, render_stems


OUT = DESTINATION / "mix"
BPM = 120
CHANGES = funk.VAMP * 2
FRAMES = MIX_RATE * 240 // BPM * len(CHANGES)
# E minor with the Dorian sixth on A13, then Cmaj9 and a dominant turnaround.
# Intervals are relative to the bass of each chord, in order of preference.
INTERVALS = {
    "Em9": (0, 7, 3, 10, 2, 5),
    "A13": (0, 7, 4, 10, 9, 2),
    "Cmaj9": (0, 7, 4, 11, 2, 9),
    "B7": (0, 7, 4, 10),
}
LANES = (("relay", "brass"), ("foundry", "slap"), ("outcasts", "keys"), ("drums",))


def nearest(note, root, intervals):
    candidates = [note + (root + i - note + 6) % 12 - 6 for i in intervals]
    return min(candidates, key=lambda pitch: abs(note - pitch))


class Chorus:
    """Revoice the written Starfighter notes before asking the synth to play them."""
    def __init__(self, ix, bpm, root, synth, drums):
        super().__init__(ix, BPM, root, synth, drums)
        self.transpose = (4 - root + 6) % 12 - 6
        self.basses = {}

    def phrase(self, bar, notes, base, vol, kind="lead", color=1, echo=.30, pan=0):
        # Keep all the melody, including the original brass answers, on one tape.
        super().phrase(bar, notes, base, vol, "lead", color, echo, pan)

    def n(self, name, t, dur, midi, vol, *args, **kwargs):
        if not 128 <= t < 384:
            return
        bar, step = divmod(t, 16)
        chord = CHANGES[int(bar) % len(CHANGES)]
        root = funk.CHORDS[chord][0]
        tones = INTERVALS[chord]
        if name in ("bass", "reese", "drive"):
            # Each source score states its bass root on beat one. Preserve
            # octave jumps, fifths, and the displaced Rivet Line accents.
            if step == 0:
                self.basses[bar] = midi
            interval = midi - self.basses[bar]
            midi = root + (2 if interval == 1 else tones[2] if interval == 3 else interval)
        elif name == "guitar":
            # The guitar and electric piano both generate their own fifth.
            # Keep those fifths inside the current harmony.
            offset = midi - self.basses[bar] - 12
            midi = root + 12 + (12 if self.ix in (0, 3) else 0)
            if offset:
                midi += 7 if chord != "B7" else 12
        else:
            if name == "lead" and step + dur > 17:
                following = CHANGES[(int(bar) + 1) % len(CHANGES)]
                next_root = funk.CHORDS[following][0]
                tones = [i for i in tones if (i + root - next_root) % 12 in INTERVALS[following]]
            midi = nearest(midi + self.transpose, root, tones)
            if name in ("strings", "cloud", "brass", "stab"):
                vol *= .55
        super().n(name, t, dur, midi, vol, *args, **kwargs)
        if name in ("strings", "cloud", "brass", "stab"):
            # The kit and the bass can now be auditioned independently of
            # the harmony. Route the already synthesized pads with the lead.
            event = self.events[-1]
            self.events[-1] = (t, "pulse", *event[2:])


class SynthChorus(Chorus, Score):
    pass


class AlternateChorus(Chorus, AlternateScore):
    pass


def flight_tracks(index, synth, drums):
    regular = arrange(index, synth, drums, SynthChorus)
    tracks = dict(render_stems(regular))
    alternate = arrange(index, synth, drums, AlternateChorus)
    for name, audio in render_stems(alternate, SWAPS):
        tracks[SWAPS[name]] = audio
    Score.voice.cache_clear()
    AlternateScore.voice.cache_clear()
    return tracks


def funk_tracks():
    # Re-run the note and groove generators at the new tick length. Keep
    # the swung sixteenths, short strums and late backbeat intact.
    funk.TEMPO = BPM
    funk.STEP = MIX_RATE * 15 // BPM
    funk.BARS = len(CHANGES)
    funk.FRAMES = FRAMES
    funk.CHANGES = CHANGES
    funk.CHORDS["B7"] = (35, [51, 57, 59, 66], [57, 59, 63, 66])
    riffs = dict(funk.phrases())
    riffs.update({0: riffs[4], 1: riffs[5]})
    funk.phrases = lambda: ((i, riffs[i]) for i in range(funk.BARS) if i in riffs)
    tracks = {part: np.zeros((FRAMES, 2), np.float32) for lane in LANES for part in lane}
    duck = funk.rhythm(tracks["drums"])
    funk.backing(tracks["foundry"], tracks["relay"], tracks["outcasts"])
    funk.hook(tracks["relay"])
    funk.brass_section(tracks["brass"])
    funk.alternate_groove(tracks["slap"], tracks["keys"])
    tracks["foundry"] *= duck[:, None]
    tracks["slap"] *= duck[:, None]
    funk.balance(tracks)
    return tracks


def peak_of_all_mixes(bank):
    # At each sample each of the four lanes can independently contribute
    # its maximum or minimum. Their sums bound all 10 x 10 x 10 x 5 mixes.
    high = np.zeros((FRAMES, 2), np.float32)
    low = np.zeros_like(high)
    for lane in LANES:
        options = [track for (_, part), track in bank.items() if part in lane]
        high += np.maximum.reduce(options)
        low += np.minimum.reduce(options)
    return np.maximum(high, -low).max(axis=1)


def export(bank):
    OUT.mkdir(parents=True, exist_ok=True)
    for lane, level in zip(LANES, (.059, .087, .045, .114)):
        for (_, part), track in bank.items():
            if part in lane:
                track *= level / np.sqrt(np.mean(track ** 2))
    # Link the limiter across the whole bank to keep the balance stable
    # across swaps. Look ahead over the loop point as well.
    guard = maximum_filter1d(peak_of_all_mixes(bank), 640, mode="wrap")
    gain = gaussian_filter1d(np.minimum(1, .84 / np.maximum(guard, .001)), 72, mode="wrap")
    for key, track in bank.items():
        path = OUT / f"{key[0]}-{key[1]}.ogg"
        sf.write(path, track * gain[:, None], MIX_RATE, subtype="VORBIS", compression_level=.55)
        decoded, rate = sf.read(path, dtype="float32")
        assert rate == MIX_RATE and decoded.shape == (FRAMES, 2)
        assert np.isfinite(decoded).all() and np.max(abs(decoded)) > .01
        bank[key] = decoded
    peak = peak_of_all_mixes(bank).max()
    assert peak < 1
    print(f"{len(bank)} tapes, {FRAMES} frames each. Highest decoded mix peak: {peak:.3f}")


if __name__ == "__main__":
    bank = {("funk", name): track for name, track in funk_tracks().items()}
    with tempfile.TemporaryDirectory() as folder:
        synth = build_synth(folder)
        drums = kit()
        for index in range(4):
            number = 1 + index * 5
            for name, audio in flight_tracks(index, synth, drums).items():
                bank[number, name] = audio
            print(f"Rendered {number}", flush=True)
    export(bank)
