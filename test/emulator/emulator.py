import os
import re
import subprocess
from functools import cache
from pathlib import Path
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
CEMU = Path(os.environ.get("CEMU_HEADLESS", "cemu-headless"))
ROM = os.environ.get("CALCULATOR_ROM", "")
CEMU_SOURCE = Path(os.environ.get("CEMU_SOURCE", ""))
CEDEV = Path(os.environ.get("CEDEV", Path.home() / "CEdev"))
FLASH_SIZE, APP_START = 0x40000, 0x2000
LAUNCHER = 0xD03200
PROTECTED_PROGRAM = 6


@cache
def launcher():
    tool = CEDEV / "binutils/bin/z80-none-elf"
    with TemporaryDirectory() as folder:
        build = Path(folder)
        subprocess.run([f"{tool}-as", "-march=ez80+full", Path(__file__).with_name("launch.s"), "-o", build / "launch.o"], check=True)
        subprocess.run([f"{tool}-ld", "--no-warn-execstack", "-e", "0", f"-Ttext={LAUNCHER:#x}", build / "launch.o", "-o", build / "launch.elf"], check=True)
        subprocess.run([f"{tool}-objcopy", "-O", "binary", build / "launch.elf", build / "launch.bin"], check=True)
        return (build / "launch.bin").read_bytes()


def chip_image(app, path):
    text = (CEMU_SOURCE / "core/arm/free_bootloader_image.h").read_text()
    bootloader = bytes(int(value, 16) for value in re.findall(r"0x([0-9a-f]{2}),", text))
    path.write_bytes((bootloader.ljust(APP_START, b"\xff") + app).ljust(FLASH_SIZE, b"\xff"))
    return path


class Emulator:
    def __init__(self, chip=None, image=None):
        source = ["--image", image] if image else ["--rom", ROM]
        self.process = subprocess.Popen([CEMU, *source, *(["--arm-rom", chip] if chip else [])], text=True,
                                        stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        while not self.process.stdout.readline().startswith("CEMU_HEADLESS_READY"):
            if self.process.poll() is not None:
                raise RuntimeError("the emulator did not start")

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.process.stdin.close()
        self.process.wait()

    def do(self, command):
        self.process.stdin.write(command + "\n")
        self.process.stdin.flush()
        for line in self.process.stdout:
            if line.startswith("OK"):
                return line.strip()
            if line.startswith("ERR"):
                raise RuntimeError(f"{command}: {line.strip()}")
        raise RuntimeError(f"{command}: the emulator stopped")

    def run(self, seconds):
        self.do(f"run {int(seconds * 1000)}")

    def boot(self):
        self.run(6)
        self.key("clear")
        self.key("clear")

    def key(self, name, after=0.4):
        self.do(f"key {name}")
        self.run(after)

    def send(self, *paths):
        for path in paths:
            self.do(f"send-file archive {path}")
            self.run(0.5)

    def launch(self, program):
        code = launcher()
        self.finished = LAUNCHER + len(code) - 1
        stub = code + bytes([PROTECTED_PROGRAM]) + program.encode().ljust(8, b"\0")
        self.do(f"poke {LAUNCHER:X} {stub.hex()}")
        self.do(f"jump {LAUNCHER:X}")

    def done(self):
        return self.peek(self.finished, 1) == b"\1"

    def wait(self, seconds, step=1):
        for _ in range(int(seconds / step)):
            if self.done():
                return True
            self.run(step)
        return self.done()

    def peek(self, address, size):
        data = b""
        while len(data) < size:
            part = min(4096, size - len(data))
            data += bytes.fromhex(self.do(f"peek {address + len(data):X} {part}").split()[-1])
        return data

    def screenshot(self, path):
        raw = Path(path).with_suffix(".bmp")
        self.do(f"screenshot {raw}")
        subprocess.run(["magick", raw, path], check=True)
        raw.unlink()
