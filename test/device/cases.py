"""Pack the successful host suite's actual inputs and reference responses."""
import hashlib
import hmac
from collections import Counter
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
counts = Counter()
AES, RANDOM = 7, 26
MOST = {AES: 24, 13: 4, 14: 2, 15: 1, 16: 7}


def pack(data):
    for start in range(0, len(data), 32):
        block = data[start:start + 32].ljust(32, b"\0")
        indices.append(blocks.setdefault(block, len(blocks)))


while requests:
    function, size = struct.unpack_from("<II", requests)
    status, length, *_ = struct.unpack_from("<IIII", responses)
    assert len(requests) >= 8 + size and len(responses) >= 16 + length
    whole_gcm = function == AES and requests[8] in (7, 8)
    if function != RANDOM and (size <= 420 and requests[9] == 16 if whole_gcm else counts[function] < MOST.get(function, 9)):
        counts[function] += 1
        cases.append((function, status, size, length))
        pack(requests[8:8 + size])
        pack(responses[16:16 + length])
    requests = requests[8 + size:]
    responses = responses[16 + length:]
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
