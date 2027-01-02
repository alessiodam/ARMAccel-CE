"""Bundle the calculator files and a developer kit from the release build."""
from hashlib import sha256
from pathlib import Path
from subprocess import check_output
import sys
from zipfile import ZIP_DEFLATED, ZipFile

out = Path(sys.argv[1])
version = Path("VERSION").read_text().strip()
calculator = ("ARMACCEL.8xp", "ARMFW.8xv", "ARMACCEL.8xv")
licenses = ("LICENSE", "LICENSE-BearSSL.txt", "LICENSE-PQ.txt")


def dependency(name, url, digest):
    path = Path(".cache/release") / name
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists() or sha256(path.read_bytes()).hexdigest() != digest:
        data = check_output(["curl", "-fsSL", "--retry", "3", url])
        if sha256(data).hexdigest() != digest:
            sys.exit(f"Unexpected checksum for {name}")
        path.write_bytes(data)
    return path


clibs = dependency("clibs.8xg", "https://github.com/CE-Programming/libraries/releases/download/v16.0/clibs.8xg",
                   "b1d158ca6b031bcda16739dcd04a240680d62b72dcd8cae932aff5196b55d578")
license_file = dependency("LICENSE-CE.txt", "https://raw.githubusercontent.com/CE-Programming/libraries/v16.0/license",
                          "8873672f0600ee0db35962f3d15b599f80bd9058d3290306c3d1bc9bcf954af2")


def install_files(archive):
    archive.write("tools/release/INSTALL.txt", "INSTALL.txt")
    for name in calculator:
        archive.write(out / name, "calculator/" + name)
    archive.write(clibs, "calculator/clibs.8xg")
    archive.write(license_file, "licenses/LICENSE-CE.txt")
    for name in licenses:
        archive.write(out / name, "licenses/" + name)


with ZipFile(out / f"ARMAccel-{version}-install.zip", "w", ZIP_DEFLATED) as archive:
    install_files(archive)

with ZipFile(out / f"ARMAccel-{version}-developer.zip", "w", ZIP_DEFLATED) as archive:
    install_files(archive)
    archive.write("tools/release/DEVELOP.txt", "DEVELOP.txt")
    archive.write(out / "ARMACCEL.lib", "CEdev/lib/libload/ARMACCEL.lib")
    for name in ("armaccel.h", "armaccel_proto.h"):
        archive.write(out / name, "CEdev/include/" + name)
    for name in ("ARMDEMO.8xp", "ARMKERN.8xp", "ARMRAY.8xp", "ARMSAFE.8xp"):
        archive.write(out / name, "examples/" + name)
    archive.write("fw/build/firmware.bin", "firmware/firmware.bin")
    # Include project sources, docs and build rules, excluding generated files and vendor downloads.
    sources = check_output(["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard", "--",
                            "VERSION", "LICENSE", "*.md", "*.toml", ".clang-format", ".gitignore",
                            "benchmark", "calc", "docs", "example", "fw", "kernel", "kernels", "lib", "test", "tools"])
    for name in sorted(sources.decode().split("\0")):
        path = Path(name)
        if path.is_file() and not path.is_symlink():
            archive.write(path, "source/" + name)
