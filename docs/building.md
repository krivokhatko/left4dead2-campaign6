# Build from source

Just want to play? [Download the Windows launcher](playing.md). To build Campaign6,
clone this repository or extract the source ZIP from the
[release page](https://github.com/krivokhatko/left4dead2-campaign6/releases/latest).
Run commands from the source root. The builds and offline tests don't require
a Steam installation.

## Windows

Install Visual Studio 2022 or Build Tools with the C++ x86 tools,
Windows SDK and .NET Framework desktop build tools. Use PowerShell 5.1
or later. The independent package checks use Python 3.

```powershell
.\eng\Package-Windows.ps1
python tests/check_package.py build/Campaign6-Windows.zip --compare-build --plugins
python -m unittest discover
```

The first command runs the native and launcher tests and builds:

| Output under `build\` | Use |
| --- | --- |
| `Campaign6-Windows.zip` | Portable launcher, matching plugin, instructions and license |
| `campaign6.dll` | Windows client and listen server |
| `campaign6_server.dll` | Windows dedicated server |

For just the C++ tests and DLLs, use `.\eng\build.cmd`. The launcher embeds
the hash of its client DLL. Repackage after changing the plugin rather
than swapping a DLL into an existing player ZIP.

## Linux

On x86-64 Ubuntu 24.04 with `g++-multilib` installed, run:

```bash
bash eng/build-linux.sh
```

This runs the native tests and produces `build/campaign6_server.so`, an
i386 shared library for Linux SRCDS. Different compiler builds can produce
different digests. For a published binary, [verify the release](../SECURITY.md#verify-a-release).

## Run a specific chapter on Windows

This is a persistent test install, **not** the portable launcher. Use a
separate game copy with Steam running and the game closed. After building
the DLLs, set `$client` to the directory containing `left4dead2.exe`.

```powershell
$client = 'D:\Tests\Left 4 Dead 2'
.\eng\Campaign6.ps1 -Action Install -GameRoot $client
.\eng\Campaign6.ps1 -Action Check -GameRoot $client
.\eng\Campaign6.ps1 -Action Play -Map c14m2_lighthouse -Players 5 -Preview -GameRoot $client
.\eng\Campaign6.ps1 -Action Menu -GameRoot $client
```

`-Preview` prints the command without starting the game. Omit it to play
the [selected chapter](../server/campaigns.txt). Choose 3, 5 or 6 players.
Once the game exits, remove the test plugin from the same copy:

```powershell
.\eng\Campaign6.ps1 -Action Uninstall -GameRoot $client
```

[Dedicated servers](dedicated-server.md) · [Run game tests](testing.md#reproduce) · [How it works](how-it-works.md) · [Contributing](../CONTRIBUTING.md)
