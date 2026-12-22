"""Render the six wave 5 pilots from local Qwen3-TTS VoiceDesign takes.

Use --model with VoiceDesign for the initial performances. Then use
--responses --model with Qwen3-TTS Base to perform the extra lines in the
same voices. Use --responses revenge to work on just the greetings after a
player victory. Omit --model to remix cached takes without MLX. Only the
processed mono PCM files go into the game.
"""
import argparse
from pathlib import Path
import subprocess

import numpy as np
import soundfile as sf
from scipy.signal import butter, sosfilt

from render_commands import ROOT, calls

RATE = 24000
# Selected seed, playback tempo (pitch preserved), and acting direction.
PILOTS = {
    "Ian": (62, 1.04,
        "A British man in his late twenties from Manchester, a clear northern English accent. "
        "Light, slightly grainy tenor, friendly and quick off the mark. He's squeezing past a "
        "mate, calling out over his shoulder. A little grin in his voice. Rush the small "
        "words together. A beat after room, then sudden excitement as he doubles back."),
    "Nell": (258, 1.04,
        "An American woman in her early thirties, light New York accent, a bright, resonant "
        "natural speaking voice. She's a pilot in a hurry talking directly to her nervous "
        "friend. Warm, steady and reassuring at first, quick linked conversational speech. "
        "Pause after left, then raise the energy, decisive with real urgency. Conversational "
        "close microphone."),
    "Krail": (62, 1.0,
        "A forty-year-old Irish man with a distinctive Dublin accent, dry low baritone with a "
        "slightly rough edge. A pilot asking his colleague a pointed question under his "
        "breath. A quick double take, amused disbelief. Lean into 'said' and 'squadron', run "
        "the in-between words together. Understated and brisk, natural conversation."),
    "Harker": (447, 1.05,
        "A deep male Scottish speaking voice, late forties, worn, coarse, warm and very "
        "distinct Glasgow accent. Speaks rapidly and urgently to old friends, running one "
        "phrase straight into the next. Fast natural dialogue in English."),
    "Mox": (1282, 1.09,
        "A low-pitched androgynous female voice. An older Texas woman with a very deep "
        "smoker's rasp, almost a growl. She speaks in the bottom of her register, quick, dry, "
        "and sarcastic. Grumbling to another driver who swerved in front of her. Strong "
        "natural American Southern accent."),
    "Dace": (1247, 1.06,
        "A man from Sydney Australia with a dry masculine baritone, native Australian "
        "English. Amused, then suddenly nervous as he realises he's being overheard. "
        "Extremely quick conversational speech, coming up on a question. Full adult male "
        "voice."),
}

# Keep the selected performances independent of cue order.
RESPONSE_SEEDS = {
    "Ian":    {"taunt": 497,  "rematch": 497,  "revenge": 183},
    "Nell":   {"taunt": 728,  "rematch": 118,  "revenge": 183},
    "Krail":  {"taunt": 497,  "rematch": 118,  "revenge": 3889},
    "Harker": {"taunt": 497,  "rematch": 2645, "revenge": 183},
    "Mox":    {"taunt": 497,  "rematch": 118,  "revenge": 3889},
    "Dace":   {"taunt": 2645, "rematch": 2645, "revenge": 183},
}


def perform(model, script, seed, direction, target):
    import mlx.core as mx

    mx.random.seed(seed)
    take, = model.generate_voice_design(
        text=" ... ".join(script.values()), instruct=direction, language="English",
        temperature=.88, top_p=.97, top_k=50, max_tokens=115 if len(script) == 2 else 72)
    if take.sample_rate != RATE:
        raise ValueError(f"Unexpected sample rate {take.sample_rate}")
    sf.write(target, np.array(take.audio, dtype=np.float32).ravel(), RATE, subtype="FLOAT")


def perform_response(model, reference, script, line, seed, target):
    import mlx.core as mx

    # Condition on the original dry performance, before squelch or tempo edits.
    mx.random.seed(seed)
    take, = model.generate(
        text=line, ref_audio=str(reference), ref_text=" ... ".join(script.values()),
        lang_code="English", temperature=.85, top_p=.95, top_k=50, max_tokens=72)
    if take.sample_rate != RATE:
        raise ValueError(f"Unexpected sample rate {take.sample_rate}")
    sf.write(target, np.array(take.audio, dtype=np.float32).ravel(), RATE, subtype="FLOAT")


def phrases(raw, count):
    # Find pauses in 10 ms blocks. Shorten pauses within each cue without
    # cutting consonants. A dramatic pause can exceed the gap between calls.
    block = RATE // 100
    frames = raw[:len(raw) // block * block].reshape(-1, block)
    active = np.flatnonzero(np.mean(frames ** 2, axis=1) > (.008 * np.max(abs(raw))) ** 2)
    if not len(active):
        raise ValueError("Empty performance")
    groups = [active]
    if count == 2:
        # Both Relay arrivals are slightly longer than the maneuver. Look
        # for the break near the middle, away from pauses in either line.
        midpoints = (active[:-1] + active[1:]) / (2 * len(frames))
        gaps = np.where((midpoints > .42) & (midpoints < .70), np.diff(active), 0)
        gap = np.argmax(gaps)
        if gaps[gap] < 40:
            raise ValueError("No clear break between the two Relay calls")
        groups = [active[:gap + 1], active[gap + 1:]]
    for group in groups:
        start = max(0, group[0] - 4) * block
        pieces = []
        for i in np.flatnonzero(np.diff(group) > 23):
            pieces.append(raw[start:(group[i] + 9) * block])
            start = (group[i + 1] - 8) * block
        pieces.append(raw[start:(group[-1] + 7) * block])
        for piece in pieces:
            fade = np.linspace(0, 1, min(len(piece) // 2, 96))
            piece[:len(fade)] *= fade
            piece[-len(fade):] *= fade[::-1]
        yield np.concatenate(pieces)


def transmit(dry, tempo, seed):
    if tempo != 1:
        # Pad for the overlap-add window, then remove the added silence.
        fmt = ["-ar", str(RATE), "-ac", "1", "-f", "f32le"]
        result = subprocess.run(
            ["ffmpeg", "-v", "error", *fmt, "-i", "-", "-af", f"atempo={tempo}", *fmt, "-"],
            input=np.pad(dry, (0, RATE // 10)).astype("<f4").tobytes(),
            stdout=subprocess.PIPE, check=True)
        dry = np.frombuffer(result.stdout, "<f4")[:round(len(dry) / tempo)]

    def shape(x, low, high):
        y = sosfilt(butter(3, [low, high], fs=RATE, btype="bandpass", output="sos"), x)
        return y / (y.std() + 1e-9)

    # Let the carrier key up either side of the words. Keep the lower
    # harmonics and consonants, and leave room for changes in emphasis.
    voice = np.pad(np.tanh(.33 * shape(dry, 115, 5500)), (1680, 2640))
    t = np.arange(len(voice)) / RATE
    burst = np.exp(-((t - .024) / .014)**2) + np.exp(-((t[-1] - t - .044) / .020)**2)
    carrier = shape(np.random.default_rng(seed).standard_normal(len(t)), 670, 4300)
    wave = voice + carrier * (.005 + .105 * burst)
    wave *= np.clip(t / .008, 0, 1) * np.clip((t[-1] - t) / .014, 0, 1)
    return wave * min(.86 / np.max(abs(wave)), .23 / wave.std())


def read_take(path):
    raw, rate = sf.read(path)
    if rate != RATE or raw.ndim != 1 or not np.isfinite(raw).all():
        raise ValueError(f"Invalid recording: {path}")
    return raw


def performances(name, takes, model, responses):
    seed, _, direction = PILOTS[name]
    script = {key: lines[name] for cue, key, _, lines in calls()
              if cue in ("RelayAce", "WingLeader") and name in lines}
    original = takes / f"{name}-{seed}.wav"
    if not responses:
        if model is not None:
            perform(model, script, seed, direction, original)
        yield from zip(script, phrases(read_take(original), len(script)), strict=True)
        return

    for cue, key, _, lines in calls():
        if cue != "WingResponse" or name not in lines or responses not in ("all", key):
            continue
        take_seed = RESPONSE_SEEDS[name][key]
        path = takes / f"{name}-{key}-{take_seed}.wav"
        if model is not None:
            perform_response(model, original, script, lines[name], take_seed, path)
        yield key, next(phrases(read_take(path), 1))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--model", type=Path, help="Local VoiceDesign model, or Base for --responses")
    parser.add_argument("--responses", nargs="?", const="all", choices=("all", "taunt", "rematch", "revenge"),
                        help="Render all responses or just one kind of call")
    parser.add_argument("--takes", type=Path, default=ROOT / "build/arcade-preview/takes")
    parser.add_argument("--output", type=Path, default=ROOT / "assets/audio/radio")
    parser.add_argument("--voice", choices=PILOTS)
    parser.add_argument("--preview", type=Path, help="Also export one audition per pilot")
    args = parser.parse_args()
    model = None
    if args.model:
        from mlx_audio.tts.utils import load_model
        model = load_model(str(args.model.expanduser()))
        args.takes.mkdir(parents=True, exist_ok=True)
    args.output.mkdir(parents=True, exist_ok=True)
    if args.preview:
        args.preview.mkdir(parents=True, exist_ok=True)
    for name, (seed, tempo, _) in PILOTS.items():
        if args.voice and name != args.voice:
            continue
        preview = []
        for key, dry in performances(name, args.takes, model, args.responses):
            clip = transmit(dry, tempo, seed)
            if not RATE < len(clip) <= 3.5 * RATE:
                raise ValueError(f"{name}-{key} does not fit the radio panel")
            target = args.output / f"{name}-{key}.wav"
            sf.write(target, clip, RATE, subtype="PCM_16")
            print(f"{target.name}: {len(clip)/RATE:.2f}s  {20*np.log10(clip.std()):.1f} dBFS")
            if preview:
                preview.append(np.zeros(round(.4 * RATE)))
            preview.append(clip)
        if args.preview:
            suffix = {None: "", "all": "-responses"}.get(args.responses, f"-{args.responses}")
            sf.write(args.preview / f"{name}{suffix}.wav", np.concatenate(preview), RATE, subtype="PCM_16")


if __name__ == "__main__":
    main()
