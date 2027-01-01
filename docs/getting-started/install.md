# Install

!!! danger "This can brick the Python chip"
    Writing firmware can permanently damage the coprocessor. Read both warnings. Do not do this on a calculator you need for an exam.

## You need

- A TI-84 Plus CE Python or another CE with the Python chip. ARMAccel recognizes OS 5.8.3.0048 and 5.4.0.0034.
- A way to run C programs on that OS.
- A charged battery.

TI's Python app is optional. Opening it reinstalls TI's firmware and replaces ARMAccel.

## Send the files

Get ARMAccel from one of these:

- **[CEagle](https://ceagle.cc/p/armaccel)**: download the files and send them to the calculator. The [CE libraries](https://github.com/CE-Programming/libraries/releases/latest) are separate.
- **[GitHub](https://github.com/alessiodam/ARMAccel-CE/releases/latest)**: download the **install ZIP**, extract it and send the files from the `calculator` folder.

| File | Purpose |
| --- | --- |
| `ARMACCEL.8xp` | Standalone program that shows chip information and installs updates |
| `ARMFW.8xv` | Compressed firmware for installation or updates |
| `ARMACCEL.8xv` | Runtime library for programs that use ARMAccel |
| `clibs.8xg` | CE libraries for those programs, only in the install ZIP. Skip if already installed |

The firmware manager itself needs only the first two files. You can run it without `ARMFW` to see chip information.

## Install or update

1. Unplug USB and run the **ARMACCEL** program from the program menu.
2. Compare the installed and available versions. Press **1** when offered to install or update. Older builds without a release number appear as **unversioned**. If the chip already runs this version or a newer one, press **Clear** to exit.
3. Read both warnings. Each is locked for 3 seconds. Press **2nd** to continue, then **Enter** to write. **Clear** cancels either warning.
4. Wait for the program to write the firmware and verify it by reading it back. Do not press reset, turn the calculator off or touch the battery.

<div class="screens" markdown>
![Update available](../assets/screens/manager.png)
![First warning](../assets/screens/warning.png)
![Completed installation and read-back](../assets/screens/installed.png)
</div>

When you see **ARMAccel is running**, the program asks whether to delete the `ARMFW` AppVar. Press **1** to delete it and free 42 KB, or **Clear** to keep it and exit. You can also delete the `ARMACCEL` program yourself. Keep the `ARMACCEL` library AppVar. Send the program and firmware again to update.

## When something goes wrong

| Message | What to do |
| --- | --- |
| Unsupported chip or OS | Check the calculator model and OS version |
| Cannot identify chip | Exit the program and try again |
| ARMFW missing | Send `ARMFW.8xv` to install or update |
| Invalid, damaged or incompatible firmware | Send the program and firmware from the same trusted release |
| Free more RAM for ARMFW | Archive large variables and try again |
| Charge the battery first | Charge the calculator before trying again |
| Unknown bootloader | The program refused to write. Do not try to force it |
| Write failed or chip did not restart | Run the program again. A chip left in its bootloader can accept another installation |
| Verification failed | Do not rely on the firmware. Check the release files and report the failure |
