# Security

Report vulnerabilities privately with [Report a vulnerability](https://github.com/alessiodam/ARMAccel-CE/security/advisories/new). Do not open a public issue.

Include the ARMAccel version, the OS version of the calculator, and the steps or a program that shows the problem.

Only the latest release gets fixes. [Safety](https://armaccel-ce.alessiodam.dev/crypto/safety/) lists what the cryptography protects against and what it does not.

## Check a download

Every release file has a build attestation:

```sh
gh attestation verify ARMACCEL.8xp --repo alessiodam/ARMAccel-CE
```
