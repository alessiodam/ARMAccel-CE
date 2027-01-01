"""Run ARMCHECK, with the crash test, against an emulated chip with the current firmware."""
import re
from pathlib import Path
from tempfile import TemporaryDirectory
from emulator import ROOT, Emulator, chip_image

CLIBS = ROOT / ".cache/release/clibs.8xg"  # fetched by tools/release/package.py
DEVICE = ROOT / "test/device/bin"
MAP = (DEVICE / "ARMCHECK.map").read_text()


def number(emu, name, index=0):
    address = int(re.search(rf"\.bss\._{name}\s+0x([0-9a-f]+)", MAP)[1], 16)
    return int.from_bytes(emu.peek(address + 3 * index, 3), "little")


def name(emu, test):
    return emu.peek(number(emu, "names", test), 32).split(b"\0")[0].decode()


def wait_for(emu, last, seconds):
    for _ in range(seconds):
        emu.run(1)
        tests = number(emu, "tests")
        if tests and name(emu, tests - 1) == last:
            return tests
    raise SystemExit(f"{last!r} did not finish. Last test: {name(emu, tests - 1) if tests else None}")


def main():
    with TemporaryDirectory() as tmp:
        chip = chip_image((ROOT / "fw/build/firmware.bin").read_bytes(), Path(tmp) / "chip.bin")
        with Emulator(chip=chip) as emu:
            emu.boot()
            emu.send(ROOT / "lib/bin/ARMACCEL.8xv", CLIBS, DEVICE / "ARMCHECK.8xp")
            emu.launch("ARMCHECK")
            wait_for(emu, "Temp sensor", 400)
            emu.run(1)
            emu.key("enter")
            tests = wait_for(emu, "Crash recovery", 60)
            address = int(re.search(r"\.bss\._passed\s+0x([0-9a-f]+)", MAP)[1], 16)
            passed = emu.peek(address, tests)
            for test in range(tests):
                if not passed[test]:
                    print("FAIL", name(emu, test))
            print(f"{sum(passed)} of {tests} passed")
            assert all(passed)


if __name__ == "__main__":
    main()
