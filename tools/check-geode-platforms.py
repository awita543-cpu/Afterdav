import sys
import zipfile
from pathlib import Path

BINARIES = [
    "after.dav.dll",
    "after.dav.dylib",
    "after.dav.android32.so",
    "after.dav.android64.so",
    "after.dav.ios.dylib",
]


APPLE = {"after.dav.dylib", "after.dav.ios.dylib"}


def check(path: Path, apple_optional: bool = False) -> bool:
    with zipfile.ZipFile(path) as archive:
        names = set(archive.namelist())
    missing = [binary for binary in BINARIES if binary not in names]
    if apple_optional and missing and all(binary in APPLE for binary in missing):
        print(f"::warning::{path}: published without {', '.join(missing)} (the macOS/iOS build did not finish)")
        return True
    if missing:
        print(f"{path}: BAD - missing {', '.join(missing)}")
        return False
    print(f"{path}: ok - {len(BINARIES)} platform binaries present")
    return True


def main(argv):
    if len(argv) < 2:
        print("usage: check-geode-platforms.py <package-or-directory>")
        return 2
    apple_optional = "--apple-optional" in argv
    argv = [argument for argument in argv if argument != "--apple-optional"]
    targets = []
    for argument in argv[1:]:
        path = Path(argument)
        targets.extend(sorted(path.rglob("*.geode")) if path.is_dir() else [path])
    if not targets:
        print("no .geode files found")
        return 1
    results = [check(target, apple_optional) for target in targets if target.exists()]
    return 0 if all(results) else 1


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
