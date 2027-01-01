"""Generate the ARMFW prefix before convbin appends the ZX7 stream."""
import struct
import sys
import zlib
from pathlib import Path

firmware = Path(sys.argv[1]).read_bytes()
version = bytes(map(int, Path("../VERSION").read_text().strip().split(".")))
if len(version) != 3 or not any(version):
    sys.exit("VERSION must contain three bytes and cannot be 0.0.0")
if firmware[-8:-4] != b"ARMF" or firmware[-3:] != version:
    sys.exit("Firmware release mismatch. Rebuild fw first.")
Path(sys.argv[2]).write_bytes(struct.pack("<4sII", b"AFW1", len(firmware), zlib.crc32(firmware)))
