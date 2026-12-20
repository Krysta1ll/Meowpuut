#!/usr/bin/env python3
"""The skin packages (.mpskinb) that come with the desktop apps.

  skins.py copy <resources folder>    puts them in <resources folder>/Skins
  skins.py check <product>...         refuses a product that must not go out: for release builds

They are taken from Skins/ at the top of the repository, where Meowpuut-SkinStudio's `release-skins.sh --desktop <repository>`
puts the signed ones. MEOWPUUT_SKINS_DIR names another folder for a development build, which may have none or test ones."""
import hashlib, json, os, shutil, struct, sys
from pathlib import Path

SHIPPED = ("simple", "cherry_fog", "soft_gel", "magazine", "riso", "instrument", "water_light", "fine_line", "papercut", "centenary",
           "pixel_link")


def copy(resources):
    source = Path(os.environ.get("MEOWPUUT_SKINS_DIR") or Path(__file__).parent.parent / "Skins")
    target = resources / "Skins"
    target.mkdir(exist_ok=True)
    packages = sorted(source.glob("*.mpskinb"))
    for package in packages:
        shutil.copy(package, target)
    print(f"{len(packages)} skin packages -> {target}")


def heads(data):
    """The package's header and its signer's certificate. Core checks the signatures; this only reads who made them."""
    if data[:8] != b"MPSKBN\x00\x01":
        raise ValueError("not a bundled package")
    n = struct.unpack_from("<I", data, 8)[0]
    return json.loads(data[12:12 + n]), json.loads(data[14 + n:14 + n + struct.unpack_from("<H", data, 12 + n)[0]])


def problems(product):
    found = set()
    for package in sorted((product / "Skins").glob("*.mpskinb")):
        data = package.read_bytes()
        try:
            head, cert = heads(data)
        except (ValueError, struct.error) as error:
            yield f"{package.name}: {error}"
            continue
        found.add(head["id"])
        if package.name != f"{head['id']}-{head['rev']}-{hashlib.sha256(data).hexdigest()[:16]}.mpskinb":
            yield f"{package.name}: not the file it was named for"
        if any(kid.startswith("test-") for kid in (head["kid"], cert["kid"], cert["root"])):
            yield f"{package.name}: signed with a test key"
        if not {"macos", "windows"} <= head["minClient"].keys():
            yield f"{package.name}: not made for macOS and Windows"
    if missing := [id for id in SHIPPED if id not in found]:
        yield f"missing: {' '.join(missing)}"


def main(command, *folders):
    if command == "copy":
        copy(Path(*folders))
        return 0
    bad = [f"error: {folder}/Skins: {problem}" for folder in folders for problem in problems(Path(folder))]
    print("\n".join(bad) or f"skins: all {len(SHIPPED)} in {len(folders)} places", file=sys.stderr if bad else sys.stdout)
    return bool(bad)


if __name__ == "__main__":
    if len(sys.argv) < 3 or sys.argv[1] not in ("copy", "check"):
        sys.exit(__doc__)
    sys.exit(main(*sys.argv[1:]))
