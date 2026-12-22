"""Stage Vita assets without changing the source art, audio or a player's saves."""
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from pathlib import Path
import re
import struct
import subprocess
import sys
from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED

import soundfile as sf


root, build = map(Path, sys.argv[1:])
output = build / "RiftWars-1.02.vpk"


def prepare(path):
    name = path.relative_to(root).as_posix()
    size = "200:280" if name.startswith("texture/cards/") else (
        "960:960" if name == "texture/aether-mine.png" else None)
    if not size and (path.suffix != ".ogg" or sf.info(path).subtype == "VORBIS"):
        return name, path

    # Preserve native Vorbis streams and their loop boundaries. Only convert
    # other Ogg codecs (e.g. Opus) for the Vita decoder.
    # Cache by source bytes and conversion settings, never by path alone.
    settings = size or "vorbis-0.6"
    key = sha256(path.read_bytes() + settings.encode()).hexdigest()
    converted = build / "converted" / (key + path.suffix)
    if not converted.exists():
        temp = converted.with_suffix(".tmp" + path.suffix)
        if size:
            subprocess.run(["ffmpeg", "-nostdin", "-loglevel", "error", "-y",
                            "-i", path, "-vf", "scale=" + size + ":flags=lanczos",
                            "-frames:v", "1", "-pix_fmt", "rgba", temp], check=True)
        else:
            with sf.SoundFile(path) as source, sf.SoundFile(
                    temp, mode="w", samplerate=source.samplerate, channels=source.channels,
                    format="OGG", subtype="VORBIS", compression_level=.6) as dest:
                for block in source.blocks(blocksize=32768, dtype="float32"):
                    dest.write(block)
            if abs(sf.info(temp).frames - sf.info(path).frames) > 64:
                raise ValueError(f"Music duration changed during conversion of {name}")
        temp.replace(converted)
    return name, converted


patterns = ("assets/audio/*.ogg", "assets/audio/*.wav", "assets/audio/radio/*.wav",
            "assets/audio/starfighter/*/*.ogg", "assets/audio/jukebox/*.ogg", "assets/audio/jukebox/mix/*.ogg",
            "assets/fonts/*.ttf", "assets/fonts/*LICENSE.txt", "assets/flight-deck/*.glb",
            "assets/flight-deck/*.png", "texture/**/*.png")
paths = [p for pattern in patterns for p in root.glob(pattern)]
# Old working copies can still contain retired portraits. The game draws its
# crew from the character models, so these images must never enter a VPK.
old_art = re.compile(r"texture/(?:factions/(?:captain-|admiral-|wing[-/]).*|ether-(?:crewman|skull-husk))\.png")
paths = [p for p in paths if not old_art.fullmatch(p.relative_to(root).as_posix())]
(build / "converted").mkdir(exist_ok=True)
with ThreadPoolExecutor(max_workers=4) as pool:
    files = dict(pool.map(prepare, paths))
files["eboot.bin"] = build / "eboot.bin"
files["sce_sys/param.sfo"] = build / "param.sfo"
files["sce_sys/icon0.png"] = root / "packaging/vita/icon0.png"

# Check the embedded paths too, including every line of both radio voices.
binary = (build / "RiftWars").read_bytes()
pattern = rb'(?:assets|texture)/[A-Za-z0-9_./ -]+\.(?:glb|ttf|png|ogg|wav)(?=\x00)'
required = {p.decode() for p in re.findall(pattern, binary)}
# GenBoostStall synthesizes this effect when the optional override is absent.
required.discard("assets/audio/boost_stall.wav")
models = root / "src/ui/flightDeck.cpp"
for ship in re.findall(r'\{"([a-z-]+)", "', models.read_text()):
    required.add(f"assets/flight-deck/{ship}.glb")
required.update(f"assets/flight-deck/berth-{i}.png" for i in range(1, 7))
required.update(f"assets/audio/jukebox/{folder}{song}-{part}.ogg"
                for folder in ("", "mix/")
                for song in ("funk", "1", "6", "11", "16")
                for part in ("relay", "foundry", "outcasts", "drums", "brass", "slap", "keys"))
missing = required.difference(files)
if missing:
    raise ValueError(f"Missing runtime assets: {sorted(missing)}")
if not required or not any(n.startswith("assets/audio/radio/") for n in required):
    raise ValueError("No radio paths in executable")
if not files["eboot.bin"].read_bytes().startswith(b"SCE\0"):
    raise ValueError("Expected a Vita executable")
sfo = files["sce_sys/param.sfo"].read_bytes()
if not all(s + b"\0" in sfo for s in (b"STRF00001", b"01.02", b"Rift Wars")):
    raise ValueError("Incorrect Vita title or update version")
icon = files["sce_sys/icon0.png"].read_bytes()
if struct.unpack_from(">IIBB", icon, 16) != (128, 128, 8, 3):
    raise ValueError("Use an indexed 128 x 128 Vita icon")
for name in ("game_music", "menu_music"):
    if sf.info(files[f"assets/audio/{name}.ogg"]).subtype != "VORBIS":
        raise ValueError(f"Unexpected codec for {name}")

temp = output.with_suffix(".tmp")
with ZipFile(temp, "w", ZIP_DEFLATED, compresslevel=6) as archive:
    for name, path in sorted(files.items()):
        method = ZIP_STORED if path.suffix in (".png", ".ogg") else ZIP_DEFLATED
        archive.write(path, name, method)
with ZipFile(temp) as archive:
    if set(archive.namelist()) != files.keys() or archive.testzip() is not None:
        raise ValueError("VPK archive failed validation")
temp.replace(output)
print(f"{output}: {len(files)} entries, {output.stat().st_size} bytes")
print("SHA-256", sha256(output.read_bytes()).hexdigest())
