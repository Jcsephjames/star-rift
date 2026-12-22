import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import struct
import subprocess
import sys
import tarfile
import tempfile
from urllib.error import HTTPError
from urllib.request import Request, urlopen

import xbmc
import xbmcgui
import xbmcplugin


GAME = Path("/storage/star-rift")
BUILDS = GAME / "builds"
CURRENT = GAME / "active-build"
REPO = "Jcsephjames/star-rift"
TAG = "libreelec-pi4"
ASSET = "star-rift-pi4-arm64.tar.gz"
MAX_BYTES = 512 * 1024 * 1024


def selected_build():
    try:
        version = CURRENT.read_text(encoding="ascii").strip()
    except (OSError, UnicodeError):
        return GAME
    if re.fullmatch(r"(?:[0-9]+|local-[0-9a-f]{7,40})", version) and (BUILDS / version / "star-rift").is_file():
        return BUILDS / version
    return GAME


def fetch_release():
    request = Request(
        f"https://api.github.com/repos/{REPO}/releases/tags/{TAG}",
        headers={"Accept": "application/vnd.github+json", "User-Agent": "STAR-RIFT-Kodi"},
    )
    try:
        with urlopen(request, timeout=4) as response:
            release = json.load(response)
    except HTTPError as error:
        if error.code == 404:
            return None
        raise
    return next(
        (asset for asset in release["assets"] if asset["name"] == ASSET and asset["state"] == "uploaded"),
        None,
    )


def download(asset, archive, progress):
    size = asset["size"]
    digest = asset.get("digest", "")
    if (not isinstance(size, int) or not 0 < size <= MAX_BYTES or
            not isinstance(digest, str) or not re.fullmatch(r"sha256:[0-9a-f]{64}", digest)):
        raise ValueError("GitHub did not provide a valid size and SHA-256 for the Pi build.")
    url = f"https://github.com/{REPO}/releases/download/{TAG}/{ASSET}"
    hasher = hashlib.sha256()
    received = 0
    with urlopen(Request(url, headers={"User-Agent": "STAR-RIFT-Kodi"}), timeout=12) as remote, archive.open("wb") as output:
        for chunk in iter(lambda: remote.read(256 * 1024), b""):
            if progress.iscanceled():
                return False
            received += len(chunk)
            if received > size:
                raise ValueError("GitHub download exceeded its advertised size.")
            output.write(chunk)
            hasher.update(chunk)
            progress.update(100 * received // size)
    if received != size or f"sha256:{hasher.hexdigest()}" != digest:
        raise ValueError("GitHub download failed its integrity check.")
    return True


def extract_build(archive, destination):
    total = 0
    with tarfile.open(archive, mode="r:gz") as package:
        for member in package:
            parts = PurePosixPath(member.name).parts
            if not parts or parts[0] != "star-rift" or ".." in parts:
                raise ValueError("Unexpected file path in the Pi package.")
            relative = parts[1:]
            if relative and relative[0] not in {
                "star-rift", "star-rift-controller-check", "assets", "texture", "hdmi-alsa.conf",
            }:
                raise ValueError("Unexpected file in the Pi package.")
            target = destination.joinpath(*relative)
            if member.isdir():
                target.mkdir(parents=True, exist_ok=True)
                continue
            if not member.isfile() or not relative:
                raise ValueError("Unexpected file type in the Pi package.")
            total += member.size
            if total > MAX_BYTES:
                raise ValueError("The unpacked Pi package exceeds its size limit.")
            target.parent.mkdir(parents=True, exist_ok=True)
            with package.extractfile(member) as source, target.open("xb") as output:
                shutil.copyfileobj(source, output)

    executable = destination / "star-rift"
    with executable.open("rb") as binary:
        header = binary.read(20)
    if header[:6] != b"\x7fELF\x02\x01" or len(header) != 20 or struct.unpack_from("<H", header, 18)[0] != 183:
        raise ValueError("The downloaded game is not an ARM64 Linux executable.")
    if not (destination / "assets").is_dir() or not (destination / "texture").is_dir():
        raise ValueError("The downloaded game is missing assets.")
    executable.chmod(0o755)
    (destination / "starrift_save.txt").symlink_to(GAME / "starrift_save.txt")


def install_update(existing):
    asset = fetch_release()
    if asset is None:
        return existing
    version = str(asset["id"])
    if not version.isdecimal():
        raise ValueError("The release asset has an invalid identifier.")
    if existing in {BUILDS / version, BUILDS / f"local-{asset.get('label', '')}"}:
        return existing

    BUILDS.mkdir(parents=True, exist_ok=True)
    progress = xbmcgui.DialogProgress()
    progress.create("STAR RIFT", "Downloading the new Pi build…")
    try:
        with tempfile.TemporaryDirectory(prefix=".update-", dir=BUILDS) as temporary:
            stage = Path(temporary)
            archive = stage / ASSET
            if not download(asset, archive, progress):
                return existing
            progress.update(100, "Installing the new Pi build…")
            extract_build(archive, stage / "game")
            target = BUILDS / version
            if not target.exists():
                (stage / "game").rename(target)
            (stage / "active-build").write_text(version + "\n", encoding="ascii")
            (stage / "active-build").replace(CURRENT)
            for old in BUILDS.iterdir():
                if old.name.isdecimal() and old not in {existing, target}:
                    shutil.rmtree(old, ignore_errors=True)
            return target
    finally:
        progress.close()


def play():
    existing = selected_build()
    try:
        game = install_update(existing)
    except (OSError, ValueError, KeyError, tarfile.TarError) as error:
        xbmc.log(f"STAR RIFT update: {error}", xbmc.LOGWARNING)
        xbmcgui.Dialog().notification("STAR RIFT", "Update unavailable. Using the installed build.")
        game = existing

    if not os.access(game / "star-rift", os.X_OK):
        xbmcgui.Dialog().ok("STAR RIFT", "The game is missing from /storage/star-rift.")
        return
    try:
        subprocess.run(
            [
                "systemd-run", "--unit=star-rift-game", "--collect", "--no-block",
                "/bin/sh", str(Path(__file__).with_name("launch.sh")), str(game),
            ],
            check=True, capture_output=True, text=True, timeout=8,
        )
    except (OSError, subprocess.SubprocessError) as error:
        xbmc.log(f"STAR RIFT launch: {error} {getattr(error, 'stderr', '')}", xbmc.LOGERROR)
        xbmcgui.Dialog().ok("STAR RIFT", "Kodi could not start the game. Check the Kodi log.")


def main():
    handle = int(sys.argv[1])
    should_play = sys.argv[2] == "?play=1"
    if not should_play:
        item = xbmcgui.ListItem("Play STAR RIFT")
        icon = str(Path(__file__).with_name("resources") / "icon.png")
        item.setArt({"icon": icon, "thumb": icon})
        xbmcplugin.addDirectoryItem(handle, f"{sys.argv[0]}?play=1", item, isFolder=True)
    xbmcplugin.endOfDirectory(handle, cacheToDisc=False)
    if should_play:
        play()


if __name__ == "__main__":
    main()
