# Examples

Copy the one that is closest to what you want.

| Folder | Program | Shows |
| --- | --- | --- |
| `example/kernel` | `ARMKERN` | The smallest program with its own kernel. It counts primes |
| `example/raytrace` | `ARMRAY` | The same raytracer on both processors, with the time of each |
| `example/crypto` | `ARMSAFE` | The built-in crypto. No kernel needed |
| `example/all` | `ARMDEMO` | Everything, with a user interface made with CEUI |

All of them need the `ARMACCEL` library, and ARMAccel on the chip.

## ARMKERN

The kernel is in `src/accelkernel/primes.c`, and the program in `src/main.c`. [Write a kernel](../kernels/index.md) explains it step by step.

## ARMRAY

Draws chrome, gold and glass spheres with three colored lights, soft shadows, reflections and refraction. Both chips compile the same fixed-point code in `src/accelkernel/scene.h`. The ARM draws the whole picture first. Press a key, and the eZ80 gets the same time to draw it in blocks that get smaller. The result shows how far it came, how long all pixels would take, and how many pixels differ. Press **Clear** to stop the eZ80.

## ARMSAFE

Each step is one function in `src/crypto_steps.c`: hash a message, agree on a key, seal and open a message, sign and verify, and share a post-quantum key.

!!! danger "Replace the random function"
    The example calls `demo_random_not_secure`. Put a cryptographic generator there before you protect anything real. See [Use it safely](../crypto/safety.md).

## ARMDEMO

<div class="screens" markdown>
![Key exchange](../assets/screens/demo-exchange.png)
![Signatures](../assets/screens/demo-sign.png)
</div>

| Demo | Shows | File in `src` |
| --- | --- | --- |
| Chip | Firmware version, supply voltages, temperature | `chip_demo.c` |
| Hash | SHA-2 and SHA-3 while you type | `hash_demo.c` |
| Seal | AES-GCM, and what happens when somebody changes a message | `seal_demo.c` |
| Exchange | X25519, P-256 and ML-KEM | `exchange_demo.c` |
| Sign | P-256 and ML-DSA | `sign_demo.c` |
| Fractal | A kernel that runs while the program keeps drawing | `fractal_demo.c` |
| Sort | The same C code on both processors | `sort_demo.c` |
| Recovery | A kernel that crashes, and one that never ends | `recovery_demo.c` |

Its three kernels are in `src/accelkernel`.
