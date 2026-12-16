#requires -Version 5.1
# Run from a checkout with VS 2022 C++ tools and MSBuild. No game required.
[CmdletBinding()]
param(
    # Build compiles and tests the plugins and the launcher. Package writes the ZIP
    # from that output. A code-signing step can fit between them.
    [ValidateSet('Build', 'Package')][string[]]$Step = @('Build', 'Package')
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
. (Join-Path $PSScriptRoot 'Common.ps1')
$root = Split-Path -Parent $PSScriptRoot
$launcher = Join-Path $root 'src\launcher'
$out = Join-Path $root 'build\windows-release'
Push-Location -LiteralPath $root
try {
    if ($Step -contains 'Build') {
        & (Join-Path $PSScriptRoot 'build.cmd')
        if ($LASTEXITCODE) { throw 'Plugin build failed.' }

        $finder = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
        $csc = & $finder -latest -products '*' -find 'MSBuild\Current\Bin\Roslyn\csc.exe' | Select-Object -First 1
        if (!$csc) { throw 'Install MSBuild with the .NET desktop build tools in Visual Studio 2022.' }
        [void][IO.Directory]::CreateDirectory($out)

        # The launcher and the native plugin must accept the same Steam build.
        $pins = Get-Content -LiteralPath .\src\plugin\build.hpp -Raw
        $dll = (Get-FileHash -LiteralPath .\build\campaign6.dll -Algorithm SHA256).Hash
        $catalog = @(Get-Campaign6Catalog)
        $titles = ($catalog | ForEach-Object { '"' + $_.Title + '"' }) -join ', '
        $maps = ($catalog | ForEach-Object { '"' + $_.Maps[0] + '"' }) -join ', '
        $hostFlags = (Get-Campaign6HostFlags) -join ' '
        $modules = [ordered]@{
            engine = 'bin\engine.dll'
            server = 'left4dead2\bin\server.dll'
            cvar = 'bin\vstdlib.dll'
            client = 'left4dead2\bin\client.dll'
            vgui = 'bin\vgui2.dll'
        }
        $rows = foreach ($name in $modules.Keys) {
            if ($pins -cnotmatch ($name + 'Hash\[\]\s*=\s*"([A-F0-9]{64})"')) { throw "Missing pin: $name" }
            '            { @"' + $modules[$name] + '", "' + $Matches[1] + '" },'
        }
        @"
namespace Campaign6 {
    internal static class Pins {
        internal static readonly string[] Campaigns = { $titles };
        internal static readonly string[] Maps = { $maps };
        internal const string Plugin = "$dll";
        internal const string HostFlags = "$hostFlags";
        internal static readonly System.Collections.Generic.Dictionary<string,string> Steam =
            new System.Collections.Generic.Dictionary<string,string> {
$($rows -join [Environment]::NewLine)
        };
    }
}
"@ | Set-Content -Encoding Ascii -LiteralPath "$out\Pins.cs"

        $compiler = @('/nologo','/deterministic+','/optimize+','/platform:x86','/warnaserror+',
                      '/debug-','/codepage:65001','/r:System.Drawing.dll','/r:System.Windows.Forms.dll')
        & $csc @compiler "/out:$out\Badge.exe" "$launcher\Icon.cs"
        if ($LASTEXITCODE) { throw 'Icon build failed.' }
        & "$out\Badge.exe" "$out\Campaign6.ico"
        if ($LASTEXITCODE) { throw 'Icon rendering failed.' }

        $sources = @("$launcher\Game.cs","$launcher\Launcher.cs","$out\Pins.cs")
        $compiler += @("/win32icon:$out\Campaign6.ico","/win32manifest:$launcher\app.manifest")
        & $csc @compiler /target:winexe "/out:$out\Campaign6.exe" @sources
        if ($LASTEXITCODE) { throw 'Launcher build failed.' }
        & $csc @compiler /target:exe /main:LauncherTests "/out:$out\LauncherTests.exe" @sources .\tests\LauncherTests.cs
        if ($LASTEXITCODE) { throw 'Launcher test build failed.' }
        & "$out\LauncherTests.exe" "$root\build\campaign6.dll"
        if ($LASTEXITCODE) { throw 'Launcher tests failed.' }
    }

    if ($Step -contains 'Package') {
        # Explicit file list: no logs, local settings, game data or extra compiled files.
        Add-Type -AssemblyName System.IO.Compression
        $files = [ordered]@{
            'Campaign6.exe' = "$out\Campaign6.exe"
            'plugin/campaign6.dll' = "$root\build\campaign6.dll"
            'README.txt' = "$launcher\README.txt"
            'LICENSE' = "$root\LICENSE"
        }
        foreach ($file in $files.Values) {
            if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing $file. Run the Build step first." }
        }
        $zip = Join-Path $root 'build\Campaign6-Windows.zip'
        $stream = [IO.File]::Create($zip)
        try {
            $archive = [IO.Compression.ZipArchive]::new($stream, [IO.Compression.ZipArchiveMode]::Create)
            try {
                foreach ($file in $files.Keys) {
                    $entry = $archive.CreateEntry("Campaign6-Windows/$file")
                    $entry.LastWriteTime = [DateTimeOffset]::new(2000, 1, 1, 0, 0, 0, [TimeSpan]::Zero)
                    $source = [IO.File]::OpenRead($files[$file])
                    try {
                        $dest = $entry.Open()
                        try { $source.CopyTo($dest) } finally { $dest.Dispose() }
                    } finally { $source.Dispose() }
                }
            } finally { $archive.Dispose() }
        } finally { $stream.Dispose() }
        Get-FileHash -LiteralPath $zip
    }
} finally { Pop-Location }
