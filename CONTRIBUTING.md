# Contributing

1. [Build ARMAccel](https://armaccel-ce.alessiodam.dev/getting-started/build/).
2. Make one change per pull request.
3. Format C files with `clang-format`, using the version in `.github/workflows/ci.yml`.
4. Run `make -C test/firmware` when you change the firmware or the cryptography.
5. Write commit messages as [Conventional Commits](https://www.conventionalcommits.org/), like `fix: answer while the watchdog stops`.

[Development](https://armaccel-ce.alessiodam.dev/development/) describes the folders and the tests. Say in the pull request whether you tested on a calculator or only in the emulator, because their timing differs.

Report vulnerabilities as described in [SECURITY.md](SECURITY.md), not in an issue.
