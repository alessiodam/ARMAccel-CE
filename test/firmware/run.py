import hashlib
import os
import struct
import subprocess
import sys

from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec, mldsa, mlkem, padding, rsa, utils, x25519
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
from cryptography.hazmat.primitives.ciphers.aead import AESCCM, AESGCM

NAMES = """none X25519 SHA256_BLOCKS SHA512_BLOCKS KECCAK_ABSORB KECCAK_SQUEEZE PBKDF2 AES RSA_PUBLIC
P256_PUBLIC P256_SECRET P256_SIGN P256_VERIFY P384_PUBLIC P384_SECRET P384_SIGN P384_VERIFY
MLKEM512_KEYGEN MLKEM512_ENCAPS MLKEM512_DECAPS MLKEM768_KEYGEN MLKEM768_ENCAPS MLKEM768_DECAPS
MLDSA44_KEYGEN MLDSA44_SIGN MLDSA44_VERIFY RANDOM""".split()
OK, REJECTED, TIMEOUT = 1, 2, 3
CBC_ENCRYPT, CBC_DECRYPT, CTR, GCM_ENCRYPT, GHASH, CCM_ENCRYPT, CCM_VERIFY, GCM_SEAL, GCM_OPEN = range(9)
STACK_BUDGET = 0xFF8 - 128
PUBLIC_TICKS = 5
CONSTANT_TIME = ("X25519", "P256_PUBLIC", "P256_SECRET", "P256_SIGN", "P384_PUBLIC", "P384_SECRET", "P384_SIGN")
SHA256_START = struct.pack(">8I", 0x6A09E667, 0xBB67AE85, 0x3C6EF372, 0xA54FF53A, 0x510E527F, 0x9B05688C, 0x1F83D9AB, 0x5BE0CD19)
SHA512_START = struct.pack(">8Q", 0x6A09E667F3BCC908, 0xBB67AE8584CAA73B, 0x3C6EF372FE94F82B, 0xA54FF53A5F1D36F1,
                           0x510E527FADE682D1, 0x9B05688C2B3E6C1F, 0x1F83D9ABFB41BD6B, 0x5BE0CD19137E2179)
ORDERS = {"P256": 2**256 - 2**224 + 2**192 - 0x4319055258E8617B0C46353D039CDAAF,
          "P384": 2**384 - 0x389CB27E0BC8D220A7E5F24DB74F58851313E695333AD68D}


def run(requests):
    with open("requests.bin", "wb") as file:
        for name, data in requests:
            file.write(struct.pack("<II", NAMES.index(name), len(data)) + data)
    subprocess.run(["qemu-system-arm", "-M", "mps2-an385", "-nographic", "-icount", "shift=6", "-semihosting", "-kernel", "crypto.elf"],
                   check=True, timeout=120, stdin=subprocess.DEVNULL)
    raw, at, responses = open("responses.bin", "rb").read(), 0, []
    while at < len(raw):
        status, size, stack, ticks = struct.unpack_from("<IIII", raw, at)
        responses.append((status, raw[at + 16:at + 16 + size], stack, ticks))
        at += 16 + size
    return responses


tests = []


def expect(name, data, output=b"", status=OK, label=""):
    tests.append((name, data, output, status, label))


def pad(message, block, length_size):
    zeros = -(len(message) + 1 + length_size) % block
    return message + b"\x80" + bytes(zeros) + (8 * len(message)).to_bytes(length_size, "big")


def aes_request(mode, key, iv=bytes(16), h=bytes(16), mac=bytes(16), data=b""):
    return bytes([mode, len(key), 0, 0]) + key.ljust(32, b"\0") + iv + h + mac + data


def block_cipher(key, mode, data, decrypt=False):
    cipher = Cipher(algorithms.AES(key), mode)
    worker = cipher.decryptor() if decrypt else cipher.encryptor()
    return worker.update(data) + worker.finalize()


def point(key):
    return key.public_bytes(serialization.Encoding.X962, serialization.PublicFormat.UncompressedPoint)


def hash_tests():
    message = os.urandom(1000)
    expect("SHA256_BLOCKS", SHA256_START + pad(message, 64, 8), hashlib.sha256(message).digest())
    expect("SHA512_BLOCKS", SHA512_START + pad(message, 128, 16), hashlib.sha512(message).digest())
    expect("SHA256_BLOCKS", SHA256_START + b"short", status=REJECTED, label="partial block")
    rate = 136
    padded = bytearray(message + bytes(-(len(message) + 1) % rate + 1))
    padded[len(message)] ^= 0x1F
    padded[-1] ^= 0x80
    stream = hashlib.shake_256(message).digest(rate * 4)
    state = keccak_state(bytes(padded), rate)
    expect("KECCAK_ABSORB", bytes(200) + bytes([rate, 0, 0, 0]) + bytes(padded), state)
    squeezed = keccak_squeeze(state, rate, 3)
    assert squeezed[200:] == stream[rate:]
    expect("KECCAK_SQUEEZE", state + bytes([rate, 3, 0, 0]), squeezed)
    for number, name in enumerate(("sha256", "sha384", "sha512")):
        password, salt = b"correct horse battery staple", os.urandom(16)
        first = hashlib.pbkdf2_hmac(name, password, salt, 1)
        expect("PBKDF2", struct.pack("<BBH", number, 0, 49) + first + first + password,
               lambda out, total=hashlib.pbkdf2_hmac(name, password, salt, 50): out[len(total):] == total, label=name)


def permute(state):
    lanes = [[int.from_bytes(state[8 * (x + 5 * y):8 * (x + 5 * y) + 8], "little") for y in range(5)] for x in range(5)]
    rotate = lambda value, by: (value << by | value >> (64 - by)) & (1 << 64) - 1 if by else value
    register = 1
    for _ in range(24):
        c = [lanes[x][0] ^ lanes[x][1] ^ lanes[x][2] ^ lanes[x][3] ^ lanes[x][4] for x in range(5)]
        d = [c[x - 1] ^ rotate(c[(x + 1) % 5], 1) for x in range(5)]
        lanes = [[lanes[x][y] ^ d[x] for y in range(5)] for x in range(5)]
        x, y, current = 1, 0, lanes[1][0]
        for t in range(24):
            x, y = y, (2 * x + 3 * y) % 5
            current, lanes[x][y] = lanes[x][y], rotate(current, (t + 1) * (t + 2) // 2 % 64)
        for y in range(5):
            row = [lanes[x][y] for x in range(5)]
            for x in range(5):
                lanes[x][y] = row[x] ^ (~row[(x + 1) % 5] & row[(x + 2) % 5])
        for j in range(7):
            register = (register << 1 ^ (register >> 7) * 0x71) % 256
            if register & 2:
                lanes[0][0] ^= 1 << (1 << j) - 1
    return b"".join(lanes[x][y].to_bytes(8, "little") for y in range(5) for x in range(5))


def keccak_state(padded, rate):
    state = bytes(200)
    for at in range(0, len(padded), rate):
        state = permute(bytes(a ^ b for a, b in zip(state, padded[at:at + rate])) + state[rate:])
    return state


def keccak_squeeze(state, rate, count):
    blocks = b""
    for _ in range(count):
        state = permute(state)
        blocks += state[:rate]
    return state + blocks


def aes_tests():
    for length in (16, 24, 32):
        key, iv, data = os.urandom(length), os.urandom(12) + b"\xff\xff\xff\xfe", os.urandom(16 * 20)
        label = f"{8 * length} bit"
        cbc = block_cipher(key, modes.CBC(iv), data)
        expect("AES", aes_request(CBC_ENCRYPT, key, iv, data=data), bytes(16) + cbc, label=f"CBC encrypt {label}")
        expect("AES", aes_request(CBC_DECRYPT, key, iv, data=cbc), bytes(16) + data, label=f"CBC decrypt {label}")
        wrapped = block_cipher(key, modes.ECB(), b"".join(iv[:12] + ((0xFFFFFFFE + i) % 2**32).to_bytes(4, "big") for i in range(20)))
        expect("AES", aes_request(CTR, key, iv, data=data), bytes(16) + bytes(a ^ b for a, b in zip(data, wrapped)),
               label=f"CTR wrap {label}")
        nonce, h = os.urandom(12), block_cipher(key, modes.ECB(), bytes(16))
        sealed = AESGCM(key).encrypt(nonce, data, None)
        j0 = block_cipher(key, modes.ECB(), nonce + b"\0\0\0\1")
        lengths = bytes(8) + (8 * len(data)).to_bytes(8, "big")
        tag = bytes(a ^ b for a, b in zip(sealed[-16:], j0))
        expect("AES", aes_request(GHASH, key, h=h, data=sealed[:-16] + lengths), tag, label=f"GHASH {label}")
        gcm = aes_request(GCM_ENCRYPT, key, nonce + b"\0\0\0\2", h, data=data)
        expect("AES", gcm, lambda out, data=sealed[:-16]: out[16:] == data, label=f"GCM encrypt {label}")
        nonce = os.urandom(13)
        sealed = AESCCM(key, 16).encrypt(nonce, data, None)
        b0 = block_cipher(key, modes.ECB(), bytes([7 << 3 | 1]) + nonce + len(data).to_bytes(2, "big"))
        s0 = block_cipher(key, modes.ECB(), b"\1" + nonce + b"\0\0")
        mac = bytes(a ^ b for a, b in zip(sealed[-16:], s0))
        counter = b"\1" + nonce + b"\0\1"
        expect("AES", aes_request(CCM_ENCRYPT, key, counter, mac=b0, data=data), mac + sealed[:-16], label=f"CCM encrypt {label}")
        expect("AES", aes_request(CCM_VERIFY, key, counter, mac=b0, data=sealed[:-16]), mac, label=f"CCM verify {label}")
        for size, aad_size in ((0, 0), (1, 0), (16, 16), (0, 20), (333, 21), (2048, 2048), (4096, 0), (0, 4096)):
            nonce, text, aad = os.urandom(12), os.urandom(size), os.urandom(aad_size)
            sealed = AESGCM(key).encrypt(nonce, text, aad)
            sizes = struct.pack("<HH", size, aad_size) + bytes(12)
            whole = lambda data: data.ljust(-(-len(data) // 16) * 16, b"\0")
            name = f"{label}, {size} bytes, {aad_size} extra"
            expect("AES", aes_request(GCM_SEAL, key, nonce + bytes(4), sizes, data=whole(text) + whole(aad)),
                   sealed[-16:] + whole(sealed[:-16]), label=f"GCM seal {name}")
            opening = lambda tag: aes_request(GCM_OPEN, key, nonce + bytes(4), sizes, tag, whole(sealed[:-16]) + whole(aad))
            expect("AES", opening(sealed[-16:]), sealed[-16:] + whole(text), label=f"GCM open {name}")
            bad = sealed[-16:-1] + bytes([sealed[-1] ^ 1])
            expect("AES", opening(bad), status=REJECTED, label=f"GCM bad tag {name}")
    wrong = struct.pack("<HH", 65535, 1) + bytes(12)
    expect("AES", aes_request(GCM_SEAL, bytes(16), h=wrong, data=bytes(16)), status=REJECTED, label="GCM wrong size")
    expect("AES", aes_request(CTR, bytes(20)), status=REJECTED, label="bad key length")
    expect("AES", aes_request(9, bytes(16)), status=REJECTED, label="bad mode")


def rsa_tests():
    for bits in (2048, 3072, 4096):
        key = rsa.generate_private_key(65537, bits)
        n, size = key.public_key().public_numbers().n, bits // 8
        signature = key.sign(b"message", padding.PKCS1v15(), hashes.SHA256())
        header = struct.pack("<HBB", size, 3, 0) + b"\1\0\1\0" + n.to_bytes(size, "big")
        expect("RSA_PUBLIC", header + signature, pow(int.from_bytes(signature, "big"), 65537, n).to_bytes(size, "big"), label=f"{bits} bit")
        expect("RSA_PUBLIC", header + b"\xff" * size, status=REJECTED, label=f"{bits} bit, too large")


def curve_tests(name, curve, digest):
    size = curve.key_size // 8
    ours, peer = ec.generate_private_key(curve), ec.generate_private_key(curve)
    scalar = ours.private_numbers().private_value.to_bytes(size, "big")
    hashed = hashlib.new(digest.name, b"message").digest()
    expect(f"{name}_PUBLIC", scalar, point(ours.public_key()))
    expect(f"{name}_SECRET", scalar + point(peer.public_key()), ours.exchange(ec.ECDH(), peer.public_key()))
    signature = ours.sign(hashed, ec.ECDSA(utils.Prehashed(digest), deterministic_signing=True))
    raw = b"".join(value.to_bytes(size, "big") for value in utils.decode_dss_signature(signature))
    expect(f"{name}_SIGN", hashed + scalar, raw)
    expect(f"{name}_VERIFY", raw + hashed + point(ours.public_key()))
    expect(f"{name}_VERIFY", raw + bytes(size) + point(ours.public_key()), status=REJECTED, label="wrong digest")
    expect(f"{name}_VERIFY", raw + hashed + point(peer.public_key()), status=REJECTED, label="wrong key")
    off_curve = bytearray(point(peer.public_key()))
    off_curve[-1] ^= 1
    expect(f"{name}_SECRET", scalar + bytes(off_curve), status=REJECTED, label="point off the curve")
    expect(f"{name}_PUBLIC", bytes(size), status=REJECTED, label="zero scalar")
    expect(f"{name}_PUBLIC", b"\xff" * size, status=REJECTED, label="scalar above the order")
    expect(f"{name}_PUBLIC", ORDERS[name].to_bytes(size, "big"), status=REJECTED, label="scalar is the order")
    zero, public = bytes(size), point(ours.public_key())
    r, s = utils.decode_dss_signature(ours.sign(zero, ec.ECDSA(utils.Prehashed(digest))))
    expect(f"{name}_VERIFY", r.to_bytes(size) + s.to_bytes(size) + zero + public, label="all-zero digest")
    expect(f"{name}_VERIFY", zero + s.to_bytes(size) + zero + public, status=REJECTED, label="r = 0, all-zero digest")
    expect(f"{name}_VERIFY", zero + s.to_bytes(size) + hashed + public, status=REJECTED, label="r = 0")
    expect(f"{name}_VERIFY", r.to_bytes(size) + zero + zero + public, status=REJECTED, label="s = 0")


def scalar_tests(name, curve, digest):
    size, order = curve.key_size // 8, ORDERS[name]
    hashed = hashlib.new(digest.name, b"message").digest()
    for scalar in (1, 2, 15, 16, 2**64, 2**192 + 2**128 + 2**64 + 1, order - 2, order - 1):
        key, peer = ec.derive_private_key(scalar, curve), ec.generate_private_key(curve)
        raw, label = scalar.to_bytes(size, "big"), f"scalar {scalar:#x}"
        signature = key.sign(hashed, ec.ECDSA(utils.Prehashed(digest), deterministic_signing=True))
        signed = b"".join(value.to_bytes(size, "big") for value in utils.decode_dss_signature(signature))
        expect(f"{name}_PUBLIC", raw, point(key.public_key()), label=label)
        expect(f"{name}_SECRET", raw + point(peer.public_key()), key.exchange(ec.ECDH(), peer.public_key()), label=label)
        if scalar < order // 2:
            expect(f"{name}_SIGN", hashed + raw, signed, label=label)
        expect(f"{name}_VERIFY", signed + hashed + point(key.public_key()), label=label)


def x25519_tests():
    for scalar in (bytes(32), b"\xff" * 32, os.urandom(32), os.urandom(32)):
        ours, peer = x25519.X25519PrivateKey.from_private_bytes(scalar), x25519.X25519PrivateKey.generate()
        expect("X25519", scalar + peer.public_key().public_bytes_raw(), ours.exchange(peer.public_key()))
    expect("X25519", scalar + bytes(32), status=REJECTED, label="zero point")


def signed_by(key, mu):
    def check(signature):
        try:
            key.verify_mu(signature, mu)
            return True
        except InvalidSignature:
            return False
    return check


def mldsa_tests():
    key = mldsa.MLDSA44PrivateKey.generate()
    public, seed = key.public_key().public_bytes_raw(), key.private_bytes_raw()
    tr = hashlib.shake_256(public).digest(64)
    message = b"message"
    mu = hashlib.shake_256(tr + b"\0\0" + message).digest(64)
    signature = key.sign(message)
    expect("MLDSA44_KEYGEN", seed, lambda out: out[:1312] == public and len(out) == 1312 + 2560)
    expect("MLDSA44_VERIFY", mu + public + signature)
    expect("MLDSA44_VERIFY", bytes(64) + public + signature, status=REJECTED, label="wrong message")
    secret = run([("MLDSA44_KEYGEN", seed)])[0][1][1312:]

    def verifies(out):
        try:
            key.public_key().verify(out, message)
            return True
        except InvalidSignature:
            return False

    for number in range(6):
        expect("MLDSA44_SIGN", os.urandom(32) + mu + secret, verifies, label=f"key {number}")


def mlkem_tests():
    key = mlkem.MLKEM768PrivateKey.generate()
    seed, public = key.private_bytes_raw(), key.public_key().public_bytes_raw()
    secret = run([("MLKEM768_KEYGEN", seed)])[0][1][1184:]
    shared, ciphertext = key.public_key().encapsulate()
    expect("MLKEM768_KEYGEN", seed, lambda out: out[:1184] == public)
    expect("MLKEM768_ENCAPS", os.urandom(32) + public, lambda out: key.decapsulate(out[:1088]) == out[1088:])
    expect("MLKEM768_DECAPS", ciphertext + secret, shared)
    broken = bytes([ciphertext[0] ^ 1]) + ciphertext[1:]
    expect("MLKEM768_DECAPS", broken + secret, key.decapsulate(broken), label="implicit rejection")
    expect("MLKEM768_ENCAPS", bytes(32) + b"\xff" * 1184, status=REJECTED, label="invalid key")
    keys = run([("MLKEM512_KEYGEN", seed)])[0][1]
    sent = run([("MLKEM512_ENCAPS", bytes(32) + keys[:800])])[0][1]
    expect("MLKEM512_KEYGEN", seed, keys)
    expect("MLKEM512_ENCAPS", bytes(32) + keys[:800], sent)
    expect("MLKEM512_DECAPS", sent[:768] + keys[800:], sent[768:], label="round trip")


def random_tests():
    noise, samples = 1, b""
    for _ in range(1024):
        noise = (noise * 1664525 + 1013904223) % 2**32
        samples += struct.pack("<H", 19572 + (noise >> 28))
    for length, extra in ((1, b"\0"), (32, b"\0"), (32, b"\0" + os.urandom(32)), (4096, b"\0"), (4096, bytes(4094))):
        expect("RANDOM", struct.pack("<H", length) + extra, hashlib.shake_256(samples + extra).digest(length),
               label=f"{length} bytes, {len(extra)} extra")
    for way, label in enumerate(("stuck", "sawtooth", "periodic", "lopsided"), 1):
        expect("RANDOM", struct.pack("<HB", 32, way), status=REJECTED, label=f"{label} sensor")
    for way, label in ((6, "drifting"), (7, "alternating")):
        expect("RANDOM", struct.pack("<HB", 32, way), status=REJECTED, label=f"{label} sensor")
    expect("RANDOM", struct.pack("<HB", 32, 5), status=TIMEOUT, label="silent sensor")
    expect("RANDOM", struct.pack("<HB", 0, 0), status=REJECTED, label="no length")
    expect("RANDOM", struct.pack("<HB", 4097, 0), status=REJECTED, label="too long")
    expect("RANDOM", b"\1", status=REJECTED, label="short request")


def main():
    hash_tests()
    aes_tests()
    rsa_tests()
    curve_tests("P256", ec.SECP256R1(), hashes.SHA256())
    curve_tests("P384", ec.SECP384R1(), hashes.SHA384())
    x25519_tests()
    mldsa_tests()
    mlkem_tests()
    random_tests()
    scalar_tests("P256", ec.SECP256R1(), hashes.SHA256())
    scalar_tests("P384", ec.SECP384R1(), hashes.SHA384())
    responses = run([(name, data) for name, data, *_ in tests])
    failed = len(tests) != len(responses)
    for (name, _, output, status, label), (got_status, got, stack, _) in zip(tests, responses):
        ok = got_status == status and stack <= STACK_BUDGET and (output(got) if callable(output) else got == output)
        failed |= not ok
        print(f"{'ok  ' if ok else 'FAIL'} {name} {label} (stack {stack}{', over budget' if stack > STACK_BUDGET else ''})")
    for name in CONSTANT_TIME:
        ticks = {t for (n, *_), (status, _, _, t) in zip(tests, responses) if n == name and status == OK}
        ok = max(ticks) - min(ticks) <= PUBLIC_TICKS
        failed |= not ok
        print(f"{'ok  ' if ok else 'FAIL'} {name} takes the same time for every key {'' if ok else sorted(ticks)}")
    print("FAILED" if failed else f"all {len(tests)} passed")
    sys.exit(failed)


main()
