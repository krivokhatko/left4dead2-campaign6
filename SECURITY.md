# Security policy

Report a security problem through [GitHub's private reporting form](https://github.com/krivokhatko/left4dead2-campaign6/security/advisories/new)
or email **krivokhatko@gmail.com**. Include the Campaign6 version, game build,
component, impact and steps to reproduce without real credentials. Do not
post an unresolved security problem in the public tracker.

Use the latest release or `main` with the [supported Steam builds](docs/testing.md#supported-builds).
Do not bypass version checks or disable antivirus to make a plugin load.

## Private games

- Play with people you trust. Campaign6 starts sessions with VAC off. LAN games have no password.
- Share Internet invites privately. A code can appear in command lines, console history, the clipboard and logs. Use a fresh game code, never a personal password.
- Quit L4D2 before connecting to another server. If an invite leaks, close the host game and start a new session. **Copy invite** does not change the code.
- Remove names, Steam IDs, addresses and invite codes from reports. Do not attach raw logs, dumps or private server settings.

## Verify a release

Download your file and `SHA256SUMS` from the same [Left 4 Dead 2 release](https://github.com/krivokhatko/left4dead2-campaign6/releases/latest).
The original game's files have similar names. In PowerShell, run:

```powershell
Get-FileHash .\Campaign6-Windows.zip -Algorithm SHA256
```

Compare the result with the line for that filename in `SHA256SUMS`.
On Linux, run `sha256sum campaign6_server.so`. Stop if the digest differs.

GitHub Actions also attests the two project ZIPs and three plugins. To
verify the origin with GitHub CLI, substitute your file and release tag:

```powershell
gh attestation verify .\Campaign6-Windows.zip --repo krivokhatko/left4dead2-campaign6 `
  --signer-workflow krivokhatko/left4dead2-campaign6/.github/workflows/build.yml `
  --source-ref refs/tags/v1.0.0
```

This checks where the file was built. It is not an Authenticode signature
or a guarantee of safety. See the [code signing policy](docs/code-signing.md).
