# ARMAccel

**Runs crypto and your own code on the ARM chip inside the TI-84 Plus CE Python.**

That calculator has a second processor, a 48 MHz Cortex-M0+ that TI only uses for Python. ARMAccel replaces its firmware, so that every program can use it. An X25519 key exchange takes about 0.1 seconds there and 2 seconds on the eZ80.

!!! danger "This can brick the Python chip"
    Installing and restoring rewrite the chip's firmware. If that goes wrong, Python may never work again on that calculator. There are [safety checks](reference/protocol.md#what-keeps-the-chip-safe), but no guarantee. You do it at your own risk.

!!! note "Tested on one calculator"
    This version runs on a real calculator with OS 5.8.3.0048. Other OS versions were only tested in emulators, or not at all.

## Where to go next

<div class="grid cards" markdown>

-   **Install**

    ---

    Put ARMAccel on a calculator, check it and go back to Python.

    [Install](getting-started/install.md)

-   **Built-in crypto**

    ---

    Hashes, AES, key exchange, signatures and post-quantum crypto, without writing ARM code.

    [Built-in crypto](crypto/index.md)

-   **Your own kernels**

    ---

    Write a C function, and run it on the ARM chip from your program.

    [Write a kernel](kernels/index.md)

-   **Examples**

    ---

    Three programs to copy from, from 50 lines to a complete showcase.

    [Examples](getting-started/examples.md)

-   **Benchmark**

    ---

    38 crypto jobs on both processors.

    [Benchmark](crypto/benchmark.md)

-   **lwIP-CE**

    ---

    Faster TLS, without changing your program.

    [lwIP-CE](lwip-ce.md)

</div>

## What you get

| Part | What it is |
| --- | --- |
| ARMAccel app | Installs the firmware, checks the chip and restores Python |
| `ARMACCEL` library | What programs call, from C |
| Built-in crypto | SHA-2, SHA-3, HMAC, PBKDF2, AES, RSA, X25519, P-256, P-384, ML-KEM and ML-DSA |
| Kernels | Your own ARM code, sent to 16 KB of RAM. Nothing is flashed |

Python does not work while ARMAccel is installed.
