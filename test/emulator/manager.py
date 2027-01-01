"""Run the standalone firmware manager against disposable emulated chips."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory
from emulator import APP_START, ROOT, Emulator, chip_image

PROGRAM = ROOT / "calc/bin/ARMACCEL.8xp"
APPVAR = ROOT / "calc/bin/ARMFW.8xv"
FIRMWARE = (ROOT / "fw/build/firmware.bin").read_bytes()
SYMBOLS_END, SYMBOLS_START = 0xD0259A, 0xD40000


def has_firmware(emu):
    # The symbol table grows down and stores names backwards.
    end = int.from_bytes(emu.peek(SYMBOLS_END, 3), "little")
    return b"ARMFW"[::-1] in emu.peek(end, SYMBOLS_START - end)


def run(folder, name, initial, appvar, install, delete=False):
    folder = folder / name
    folder.mkdir()
    chip = chip_image(initial, folder / "chip.bin")
    boot = chip.read_bytes()[:APP_START]
    with Emulator(chip=chip) as emu:
        emu.boot()
        emu.send(PROGRAM)
        if appvar:
            emu.send(appvar)
        emu.launch("ARMACCEL")
        emu.run(13)
        assert not emu.done()
        emu.key("1", 3.3)
        if install:
            emu.key("2nd", 3.3)
            emu.key("enter", 6)
            assert has_firmware(emu), name
            if delete:
                emu.key("1", 1)
                assert not emu.done(), name
        # When installation is unavailable, 1 must leave us on the info screen.
        # Otherwise CLEAR would cancel a warning instead of exiting.
        emu.key("clear")
        assert emu.done(), name
        assert has_firmware(emu) == (appvar is not None and not delete), name
        state = folder / "result.img"
        emu.do(f"save-state {state}")
        expected = FIRMWARE if install else initial
        assert boot + expected in state.read_bytes(), name
        print("PASS", name, flush=True)


def main():
    with TemporaryDirectory() as tmp:
        folder = Path(tmp)
        # The release is the final three bytes in the chip image. Change only
        # those bytes to simulate older and newer installed releases.
        other = FIRMWARE.replace(b"ARMACCEL", b"TESTBOOT")
        cases = [
            ("first install", other, APPVAR, True),
            ("install and delete ARMFW", other, APPVAR, True, True),
            ("bootloader", b"", APPVAR, True),
            ("legacy update", FIRMWARE[:-3] + bytes(3), APPVAR, True),
            ("up to date", FIRMWARE, APPVAR, False),
            ("no downgrade", FIRMWARE[:-3] + b"\xff" * 3, APPVAR, False),
            ("missing AppVar", other, None, False),
        ]
        data = bytearray(APPVAR.read_bytes())
        # Damage the expected CRC, then repair the TI transfer checksum.
        data[data.index(b"AFW1") + 8] ^= 1
        data[-2:] = (sum(data[55:-2]) & 0xffff).to_bytes(2, "little")
        bad = folder / "ARMFW.8xv"
        bad.write_bytes(data)
        cases.append(("damaged AppVar", other, bad, False))
        with ThreadPoolExecutor(4) as pool:
            list(pool.map(lambda case: run(folder, *case), cases))


if __name__ == "__main__":
    main()
