#requires -Version 5.1
# Provision Valve app 222860 in the ignored build tree, not in Steam's game library.
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$build = Join-Path (Split-Path -Parent $PSScriptRoot) 'build'
$tools = Join-Path $build 'steamcmd'
$steamcmd = Join-Path $tools 'steamcmd.exe'
$root = Join-Path $build 'dedicated'
$manifest = Join-Path $root 'steamapps\appmanifest_222860.acf'

function Assert-ValveSteamCmd {
    $signature = Get-AuthenticodeSignature -LiteralPath $steamcmd
    if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch '(^|, )O=Valve( Corp\.)?(,|$)') {
        throw 'Valve SteamCMD signature could not be verified.'
    }
}

if (Get-Process -Name srcds,steamcmd -ErrorAction SilentlyContinue |
        Where-Object { $_.Path -in $steamcmd,(Join-Path $root 'srcds.exe') }) {
    throw 'Close this Campaign6 server or wait for SteamCMD to finish before updating.'
}
if ((Test-Path -LiteralPath (Join-Path $root 'srcds.exe')) -and !(Test-Path -LiteralPath $manifest)) {
    throw "Unrecognized server installation at $root."
}
if (!(Test-Path -LiteralPath $steamcmd)) {
    New-Item -ItemType Directory -Force -Path $tools | Out-Null
    $zip = Join-Path $tools 'steamcmd.zip'
    Invoke-WebRequest -UseBasicParsing -Uri 'https://steamcdn-a.akamaihd.net/client/installer/steamcmd.zip' -OutFile $zip
    Expand-Archive -LiteralPath $zip -DestinationPath $tools
}

# The first SteamCMD invocation bootstraps Steam and can restart itself.
# Wait for its process tree, then request the actual app, anonymously.
foreach ($argsLine in @('+quit', "+force_install_dir ""$root"" +login anonymous +app_info_update 1 +app_update 222860 validate +quit")) {
    Assert-ValveSteamCmd
    Write-Host "Valve SteamCMD $argsLine"
    Write-Host "Progress: $tools\logs\console_log.txt"
    $p = Start-Process -FilePath $steamcmd -WorkingDirectory $tools -ArgumentList $argsLine -WindowStyle Hidden -Wait -PassThru
    # On a cold Windows install the old bootstrap may report 7 after
    # self-update. The first anonymous app query can also report missing
    # configuration (8) while populating appinfo.vdf. Retry that step once,
    # verifying the executable again and requiring a clean exit.
    if (($argsLine -eq '+quit' -and $p.ExitCode -eq 7) -or
        ($argsLine -ne '+quit' -and $p.ExitCode -eq 8 -and
         (Select-String -LiteralPath "$tools\logs\console_log.txt" -SimpleMatch "Failed to install app '222860' (Missing configuration)" -Quiet))) {
        Assert-ValveSteamCmd
        $p = Start-Process -FilePath $steamcmd -WorkingDirectory $tools -ArgumentList $argsLine -WindowStyle Hidden -Wait -PassThru
    }
    if ($p.ExitCode -ne 0) { throw "SteamCMD returned $($p.ExitCode). See $tools\logs\console_log.txt" }
}
if (!(Test-Path -LiteralPath (Join-Path $root 'srcds.exe')) -or
    !(Test-Path -LiteralPath $manifest) -or
    !((Get-Content -LiteralPath $manifest) -match '^\s*"StateFlags"\s+"4"')) {
    throw "SteamCMD did not finish installing app 222860. See $tools\logs\content_log.txt"
}
Write-Host "Valve Left 4 Dead 2 dedicated server installed at $root."
