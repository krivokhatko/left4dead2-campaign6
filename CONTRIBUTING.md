# Contributing to Campaign6 for Left 4 Dead 2

[![Build](https://github.com/krivokhatko/left4dead2-campaign6/actions/workflows/build.yml/badge.svg)](https://github.com/krivokhatko/left4dead2-campaign6/actions/workflows/build.yml)

## Playtests and bug reports

[Report a game](https://github.com/krivokhatko/left4dead2-campaign6/issues/new/choose)
with the game build, Campaign6 version, map, host platform and numbers of
human players and bots. For a finale, tell us who boarded and whether the
game reached the credits. The four names shown for a statistic are not
the rescue roster. Please remove identifying details and invite codes.
Report vulnerabilities [privately](SECURITY.md).

## Pull requests

Start from `main`. Explain what players will see, include a regression test
where practical and say what you tested. Submit your own changes under the
[MIT license](LICENSE). Don't commit Valve files, binaries, private settings,
logs, credentials or screenshots containing player details.

| Area | Checks from the repository root |
| --- | --- |
| Windows plugins, launcher and player ZIP | [Build on Windows](docs/building.md#windows), including the independent package and Python tests. |
| Linux i386 server | `bash eng/build-linux.sh` and `bash -n tests/integration/linux-smoke.sh` on Ubuntu 24.04 with `g++-multilib`. |
| Documentation | `python tests/check_links.py` from a Git checkout. |
| Game behavior | [Integration tests](docs/testing.md#reproduce) with a separate game copy. Record the team size and distinguish bot tests from independent Steam clients. |

For a new game build, [revalidate the interfaces](docs/how-it-works.md#updating-a-build)
before changing the pins. The first game's plugins are not compatible.

## Publishing a release

1. Set the four-part version in `src/launcher/Launcher.cs` and `src/launcher/app.manifest`. Both Windows DLLs take their version from the launcher. Update the [release notes](docs/release.md) and verification example.
2. Check the `main` build on both platforms. Independently hash the reviewed `linux-server` artifact and test it on SRCDS. Record the digest in [eng/linux-release.sha256](eng/linux-release.sha256) and confirm the final build matches it.
3. Tag the reviewed commit with `vMAJOR.MINOR.PATCH`. Pushing a new tag starts the [release workflow](.github/workflows/build.yml). It checks the version and Linux digest, archives tracked files and verifies provenance for all five downloads.
4. Check the public download links and [verify the release](SECURITY.md#verify-a-release).
