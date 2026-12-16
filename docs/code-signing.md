# Code signing policy

Campaign6 for Left 4 Dead 2 does not currently sign Windows executables
or DLLs with Authenticode. Windows may show an unknown publisher. You can
[verify the download](../SECURITY.md#verify-a-release) or
[build from source](../README.md#build-and-host).

The [release workflow](../.github/workflows/build.yml) compiles the programs
from a tagged commit. It checks the plugin inside the Windows ZIP against
the standalone DLL, checks the Linux plugin against the reviewed digest,
then produces checksums and verifies GitHub build provenance before publishing.
No Valve game binaries are included.

## Privacy

The launcher has no telemetry or automatic updater. The host chooses the
address for the invite. The launcher can put the invite on the clipboard
and pass it to the game. The [Windows server setup](../README.md#windows)
downloads SteamCMD and server files from Valve when you run it.

Steam and Left 4 Dead 2 connect to Valve services and other players.
See the [Steam privacy policy](https://store.steampowered.com/privacy_agreement/).
Use the [security policy](../SECURITY.md) to report a concern privately.
