# Install

!!! danger "This can brick the Python chip"
    Read the warnings in the app. Do not do this on a calculator that you need for an exam.

## You need

- A TI-84 Plus CE Python, or another CE with the Python chip. ARMAccel was written for OS 5.8.3.0048, and also recognizes OS 5.4.0.0034. It refuses an OS that it does not know.
- A way to run C programs on that OS, and the [CE C libraries](https://github.com/CE-Programming/libraries/releases/latest).
- TI's Python app on the calculator. There is no other copy of TI's firmware, so ARMAccel writes nothing without it.
- A charged battery.

## Send the files

| File | What it is |
| --- | --- |
| `ARMACCEL.8xv` | The library. Programs need it |
| `ARMACCEL.8xp`, `ARMACC0.8xv` | The app and its installer |

Run `ARMACCEL`. It puts the app in the apps menu, and replaces an older version.

## Install the firmware

1. Unplug the USB cable.
2. Open **ARMAccel** in the apps menu, and choose **Install ARMAccel**.
3. Read both warnings. Each one is locked for 3 seconds.
4. Wait. Do not press reset, do not turn the calculator off, and do not touch the battery.

<div class="screens" markdown>
![Start screen of the app](../assets/screens/app.png)
![First warning](../assets/screens/warning.png)
![Installation finished](../assets/screens/installed.png)
</div>

The first time, the app writes TI's own firmware as a rehearsal. ARMAccel follows only when the chip comes back from that. Afterwards it reads the firmware back and compares it.

## Check it

Choose **Check chip**. Every line has to say OK.

![Check chip with every line OK](../assets/screens/check.png){ .screen }

## Go back to Python

Choose **Restore Python**. It writes the firmware from TI's Python app. Python works again after that.

## When something goes wrong

| The app says | What to do |
| --- | --- |
| No supported chip or OS found | This calculator has no Python chip, or an OS that ARMAccel does not know |
| The chip does not answer | Close the app, press reset on the back, and try again |
| Install TI's Python app first | Send the Python app from TI's OS bundle |
| Charge the battery first | Charge it. Nothing was written |
| Unknown bootloader. Nothing changed | This chip is different from the ones ARMAccel knows. Do not try to force it |
| Writing stopped. Run it again | The chip waits in its bootloader. Run the same choice again |
| The chip did not start. Run it again | Run it again. If it stays like this, choose Restore Python |
| Not the same. Run Restore Python | The chip holds something else than what was sent. Restore, then install again |
