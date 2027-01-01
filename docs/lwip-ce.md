# lwIP-CE

[lwIP-CE](https://github.com/cagscalclabs/lwip-ce) is the network stack for the CE. With ARMAccel support it runs its crypto on the chip, which makes TLS connections faster. Your program does not change.

| Your program | What to do |
| --- | --- |
| Uses the network | Nothing. lwIP-CE looks for the chip when the network starts |
| Uses only the crypto | Call `lwip_use_armaccel(true)`. It returns `true` when the chip is in use |
| Must not use the chip | Call `lwip_use_armaccel(false)` |

The calculator needs the `ARMACCEL` library and ARMAccel on the chip. Without them, lwIP-CE computes on the eZ80 as before. The user can also turn it off in the lwIP app.

Random numbers always come from the calculator. AES data below 256 bytes, single hash blocks, P-384 public keys and P-384 signing stay on the eZ80, which is faster there.

Your program and lwIP-CE can use the chip at the same time. Each job has a ticket, so they cannot get each other's results.

!!! note "From version 4.1.0"
    ARMAccel support comes with lwIP-CE 4.1.0. Until that is released, build it from the `feature/armaccel` branch.
