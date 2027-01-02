"""Pack the successful host suite's actual inputs and reference responses."""
import hashlib
import hmac
from pathlib import Path
import struct
import sys

from cryptography.hazmat.primitives.ciphers.aead import AESGCM

build = Path("../firmware/build")
requests = (build / "requests.bin").read_bytes()
responses = (build / "responses.bin").read_bytes()
blocks = {}
indices = []
cases = []
RANDOM = 26


def pack(data):
    for start in range(0, len(data), 32):
        block = data[start:start + 32].ljust(32, b"\0")
        indices.append(blocks.setdefault(block, len(blocks)))


while requests:
    function, size = struct.unpack_from("<II", requests)
    status, length, _ = struct.unpack_from("<III", responses)
    assert len(requests) >= 8 + size and len(responses) >= 12 + length
    assert max(size, length) <= 4096
    if function != RANDOM:
        cases.append((function, status, size, length))
        pack(requests[8:8 + size])
        pack(responses[12:12 + length])
    requests = requests[8 + size:]
    responses = responses[12 + length:]
assert not responses and set(c[0] for c in cases) == set(range(1, 26))

message = bytes(i % 256 for i in range(513))
key = bytes(range(32))
hashes = ("sha256", "sha384", "sha512", "sha3_256", "sha3_512")
with Path(sys.argv[1]).open("w") as out:
    def array(name, values, kind="uint8_t"):
        print(f"static const {kind} {name}[] = {{", file=out)
        for i in range(0, len(values), 32):
            print(",".join(map(str, values[i:i + 32])) + ",", file=out)
        print("};", file=out)

    array("blocks", b"".join(blocks))
    array("indices", indices, "uint16_t")
    array("expected_version", bytes(map(int, Path("../../VERSION").read_text().split("."))))
    array("digest_lengths", [hashlib.new(h).digest_size for h in hashes])
    array("digests", b"".join(hashlib.new(h, message).digest() for h in hashes))
    array("macs", b"".join(hmac.digest(key, message, h) for h in hashes))
    array("sealed", b"".join(AESGCM(key[:n]).encrypt(bytes(12), message, b"ARMAccel") for n in (16, 24, 32)))
    print("static const case_t cases[] = {", file=out)
    for case in cases:
        print("{%d,%d,%d,%d}," % case, file=out)
    print("};", file=out)
