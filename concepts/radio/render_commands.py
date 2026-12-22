"""Render in-game transmissions for fleet command and enemy captains.

Run with the Kokoro v1.0 environment described in the Pip and Voss notes:
    python concepts/radio/render_commands.py MODEL_DIRECTORY [--cue Mine] [--clean DIR]
    python concepts/radio/render_commands.py MODEL_DIRECTORY --voice Vex
    python concepts/radio/render_commands.py MODEL_DIRECTORY --cue ArcadeCaptain
    python concepts/radio/render_commands.py MODEL_DIRECTORY --cue Admiral
    python concepts/radio/render_commands.py MODEL_DIRECTORY --cue ArcadeAdmiral
Wave 5 uses render_wings.py with a separate voice design model.
The game needs only the processed WAVs. The audition files stay untouched.
"""
import argparse
import csv
from pathlib import Path

import numpy as np
from scipy.signal import resample_poly


ROOT = Path(__file__).resolve().parents[2]
PROFILES = {
    "Pip": ("en-us", {"af_heart": .72, "af_bella": .28}, 1.08, 1.08),
    "Voss": ("en-gb", {"bm_lewis": .63, "bm_daniel": .22, "am_onyx": .15}, 1.01, 1.07),
    "Vex": ("en-gb", {"bm_george": .44, "bm_fable": .22, "am_onyx": .34}, 1.02, 1.08),
    "Rusk": ("en-us", {"am_onyx": .65, "am_fenrir": .35}, 1.0, 1.06),
    "Ward": ("en-gb", {"bf_emma": .65, "bf_alice": .35}, 1.0, 1.04),
    "Holt": ("en-us", {"af_sarah": .62, "af_alloy": .38}, 1.0, 1.05),
    "Keel": ("en-us", {"am_eric": .60, "am_echo": .40}, 1.0, 1.03),
    "Ash": ("en-us", {"af_jessica": .64, "af_nova": .36}, 1.0, 1.04),
}


def calls():
    for row in (ROOT / "header/ui/radioCalls.def").read_text().splitlines():
        if not row.strip() or row.startswith("//"):
            continue
        if not row.startswith("RADIO_CALL(") or not row.endswith(")"):
            raise ValueError(row)
        cue, key, pace, p1, p2, v1, v2 = next(csv.reader([row[11:-1]], skipinitialspace=True))
        yield cue, key, pace, {"Pip": f"{p1} {p2}", "Voss": f"{v1} {v2}"}
    for row in (ROOT / "header/ui/vexCalls.def").read_text().splitlines():
        if not row.strip() or row.startswith("//"):
            continue
        if not row.startswith("VEX_CALL(") or not row.endswith(")"):
            raise ValueError(row)
        cue, key, pace, first, second = next(csv.reader([row[9:-1]], skipinitialspace=True))
        yield cue, key, pace, {"Vex": f"{first} {second}".strip()}
    for row in (ROOT / "header/ui/captainCalls.def").read_text().splitlines():
        if not row.strip() or row.startswith("//"):
            continue
        if not row.startswith("CAPTAIN_CALL(") or not row.endswith(")"):
            raise ValueError(row)
        voice, key, pace, first, second = next(csv.reader([row[13:-1]], skipinitialspace=True))
        cue = {"wing": "WingLeader", "arcade": "ArcadeCaptain", "admiral": "ArcadeAdmiral"}[key]
        yield cue, key, pace, {voice: f"{first} {second}".strip()}
    for file, prefix, cue in (("relayCalls.def", "RELAY_CALL(", "RelayAce"),
                              ("wingCalls.def", "WING_CALL(", "WingResponse")):
        for row in (ROOT / "header/ui" / file).read_text().splitlines():
            if not row.strip() or row.startswith("//"):
                continue
            if not row.startswith(prefix) or not row.endswith(")"):
                raise ValueError(row)
            _, _, stem, first, second = next(csv.reader([row[len(prefix):-1]], skipinitialspace=True))
            voice, key = stem.split("-", 1)
            yield cue, key, "routine" if key == "arrival" else "urgent", {voice: f"{first} {second}"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("models", type=Path)
    parser.add_argument("--cue", choices=sorted({cue for cue, _, _, lines in calls()
                                                 if PROFILES.keys() & lines.keys()}))
    parser.add_argument("--voice", choices=PROFILES)
    parser.add_argument("--clean", type=Path)
    args = parser.parse_args()
    from kokoro_onnx import Kokoro
    from formal.generate import sr, transmit

    models = args.models.expanduser()
    engine = Kokoro(str(models / "kokoro-v1.0.onnx"), str(models / "voices-v1.0.bin"))
    for name, (lang, weights, routine, urgent) in PROFILES.items():
        if args.voice and args.voice != name:
            continue
        style = sum(engine.get_voice_style(key) * amount for key, amount in weights.items())
        for cue, key, pace, lines in calls():
            if name not in lines or (args.cue and args.cue != cue):
                continue
            # Tears in the Veil rhyme with "pairs".
            text = lines[name].replace("Veil Tears", "Veil tares")
            speed = {"routine": routine, "urgent": urgent}[pace]
            x, rate = engine.create(text, voice=style, speed=speed, lang=lang)
            assert rate == sr
            active = np.flatnonzero(abs(x) > .004)
            x = x[max(0, active[0] - 720):active[-1] + 1440]
            if name == "Voss":
                x = resample_poly(x, 1000, 945)
            elif name == "Vex":
                x = resample_poly(x, 1000, 920)
            elif name == "Rusk":
                x = resample_poly(x, 1000, 940)
            elif name == "Holt":
                x = resample_poly(x, 1000, 915)
            elif name == "Keel":
                x = resample_poly(x, 1000, 950)
            if len(x) / sr + .29 > 3.5:
                raise ValueError(f"Shorten {name} {cue} to fit the 3.5 second radio panel")
            transmit(key, x, name, ROOT / "assets/audio/radio", args.clean)


if __name__ == "__main__":
    main()
