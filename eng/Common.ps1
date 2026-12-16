function Find-Campaign6Game {
    $steam = (Get-ItemProperty -LiteralPath 'HKCU:\Software\Valve\Steam').SteamPath
    $libraries = @($steam)
    $vdf = Join-Path $steam 'steamapps\libraryfolders.vdf'
    if (Test-Path -LiteralPath $vdf) {
        foreach ($line in Get-Content -LiteralPath $vdf) {
            if ($line -match '^\s*"path"\s+"([^"]+)"') {
                $libraries += $Matches[1].Replace('\\','\')
            }
        }
    }
    foreach ($library in $libraries) {
        # Steam keeps a library on a disconnected drive in its list. Join-Path fails there.
        if (!(Test-Path -LiteralPath $library)) { continue }
        $manifest = Join-Path $library 'steamapps\appmanifest_550.acf'
        if (!(Test-Path -LiteralPath $manifest)) { continue }
        $acf = Get-Content -LiteralPath $manifest -Raw
        if ($acf -match '"installdir"\s+"([^"\\/]+)"') {
            $path = Join-Path $library ('steamapps\common\' + $Matches[1])
            if (Test-Path -LiteralPath (Join-Path $path 'left4dead2.exe')) { return $path }
        }
    }
    throw 'Steam app 550 not found. Set -GameRoot to the folder containing left4dead2.exe.'
}

function Assert-Campaign6Build([string]$GameRoot, [switch]$Dedicated) {
    $pins = Get-Content -LiteralPath (Join-Path $PSScriptRoot '..\src\plugin\build.hpp') -Raw
    $modules = @{
        engine = 'bin\engine.dll'
        server = 'left4dead2\bin\server.dll'
        cvar = 'bin\vstdlib.dll'
    }
    if ($Dedicated) {
        $modules.dedicated = 'bin\dedicated.dll'
        $modules.srcds = 'srcds.exe'
        $modules.steamApi = 'bin\steam_api.dll'
    } else {
        $modules.client = 'left4dead2\bin\client.dll'
        $modules.vgui = 'bin\vgui2.dll'
    }
    foreach ($key in $modules.Keys) {
        $pattern = $key + 'Hash\[\]\s*=\s*"([A-F0-9]{64})"'
        if ($pins -notmatch $pattern) { throw "Missing version pin: $key" }
        $file = Join-Path $GameRoot $modules[$key]
        if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $Matches[1]) {
            throw "Unsupported $file. Expected L4D2 client 26770911 or SRCDS 26770943. Do not replace the hashes without checking the game interfaces."
        }
    }
}

function Write-Campaign6Addresses([int]$Port, [string]$Prefix = '') {
    foreach ($adapter in [Net.NetworkInformation.NetworkInterface]::GetAllNetworkInterfaces()) {
        if ($adapter.OperationalStatus -ne 'Up' -or $adapter.NetworkInterfaceType -eq 'Loopback') { continue }
        foreach ($entry in $adapter.GetIPProperties().UnicastAddresses) {
            if ($entry.Address.AddressFamily -ne 'InterNetwork') { continue }
            if ($entry.Address.IPAddressToString -like '169.254.*') { continue }
            Write-Host ('  {0}:  {1}connect {2}:{3}' -f $adapter.Name, $Prefix, $entry.Address, $Port)
        }
    }
}


function Confirm-Campaign6Plugin([string]$GameRoot, [string]$Action, [switch]$Dedicated) {
    $build = Join-Path $PSScriptRoot '..\build'
    $game = Join-Path $GameRoot 'left4dead2'
    if ($Dedicated) {
        $dll = 'campaign6_server.dll'
        $receipt = Join-Path $build 'server-installed.sha256'
        $version = 'SRCDS build 26770943'
        $scriptName = 'Dedicated.ps1'
    } else {
        $dll = 'campaign6.dll'
        $receipt = Join-Path $build 'installed.sha256'
        $version = 'L4D2 build 26770911'
        $scriptName = 'Campaign6.ps1'
    }
    $local = Join-Path $build $dll
    $target = Join-Path $game "addons\$dll"
    $installedHash = if (Test-Path -LiteralPath $target) { (Get-FileHash -LiteralPath $target).Hash }
    $localHash = if (Test-Path -LiteralPath $local) { (Get-FileHash -LiteralPath $local).Hash }
    $lastHash = if (Test-Path -LiteralPath $receipt) { (Get-Content -LiteralPath $receipt -Raw).Trim() }
    if ($installedHash -and $installedHash -ne $localHash -and $installedHash -ne $lastHash) {
        throw "Unrecognized file at $target. Not loading, replacing, or deleting it."
    }

    if ($Action -eq 'Uninstall') {
        if ($installedHash) { Remove-Item -LiteralPath $target }
        if ($lastHash) { Remove-Item -LiteralPath $receipt }
        Write-Host "Removed $dll. Valve files left in place."
        return
    }
    Assert-Campaign6Build -GameRoot $GameRoot -Dedicated:$Dedicated
    if (!$localHash) { throw "Run .\eng\build.cmd and then .\eng\$scriptName -Action Install first." }
    if ($Action -eq 'Install') {
        if ($localHash -ne $installedHash) {
            if (!(Test-Path -LiteralPath (Join-Path $game 'addons'))) {
                New-Item -ItemType Directory -Path (Join-Path $game 'addons') | Out-Null
            }
            Copy-Item -LiteralPath $local -Destination $target
            $installedHash = (Get-FileHash -LiteralPath $target).Hash
        }
        if ($localHash -ne $installedHash) { throw 'Installed DLL failed verification.' }
        Set-Content -LiteralPath $receipt -Value $installedHash -Encoding Ascii
    }
    if ($localHash -ne $installedHash) { throw "Run .\$scriptName -Action Install to install this local build." }
    if ($Action -in 'Check','Install') {
        Write-Host "Verified $version and $target"
        Write-Host "SHA-256: $installedHash"
        return
    }
}

function Get-Campaign6Catalog {
    $path = Join-Path $PSScriptRoot '..\server\campaigns.txt'
    foreach ($line in Get-Content -LiteralPath $path) {
        if ($line -cnotmatch '^([A-Za-z ]+)\|(c[1-9][0-9]?m[1-5]_[a-z_]+(?: c[1-9][0-9]?m[1-5]_[a-z_]+)*)$') {
            throw "Invalid campaign record: $line"
        }
        [pscustomobject]@{ Title=$Matches[1]; Maps=$Matches[2].Split(' ') }
    }
}

function Assert-Campaign6Map([string]$Root, [string]$Map) {
    if ($Map -cnotin (Get-Campaign6Catalog).Maps) { throw "Unknown campaign chapter: $Map" }
    foreach ($mod in 'update','left4dead2_dlc3','left4dead2_dlc2','left4dead2_dlc1','left4dead2') {
        if (Test-Path -LiteralPath (Join-Path $Root "$mod\maps\$Map.bsp") -PathType Leaf) { return }
    }
    throw "Map not found: $Map"
}

function Read-Campaign6Menu {
    $campaigns = @(Get-Campaign6Catalog)
    for ($i = 0; $i -lt $campaigns.Count; $i++) {
        Write-Host ('  {0,2}   {1}' -f ($i+1),$campaigns[$i].Title)
    }
    do { $choice = Read-Host 'Campaign number [1]' } until (!$choice -or $choice -in (1..$campaigns.Count))
    if (!$choice) { $choice = 1 }
    $Map = $campaigns[[int]$choice - 1].Maps[0]
    do { $count = Read-Host 'Total survivors: 3, 5 or 6 [6]' } until (!$count -or $count -in '3','5','6')
    if (!$count) { $count = 6 }
    return @{Map=$Map; Players=[int]$count}
}

# Either three or four stock HUD rows can be assigned after switching
# maps. Validate the actual distinct entity IDs, not just a row count.
function Test-Campaign6Hud([string]$Line, [int]$Players) {
    if ($Players -notin 5,6) { return $false }
    $layout = if ($Players -eq 6) { '5 teammates, 3 columns' } else { '4 teammates, 2 columns' }
    if ($Line -notmatch "HUD 800x600: $layout, stock=(-?\d+,-?\d+,-?\d+,-?\d+) extra=(\d+,\d+)") {
        return $false
    }
    $ids = @(($Matches[1]+','+$Matches[2]).Split(',') | Where-Object { [int]$_ -gt 0 })
    return $ids.Count -eq ($Players-1) -and @($ids | Sort-Object -Unique).Count -eq $ids.Count
}

function Get-Campaign6LocalClient([int]$Port) {
    # 127.0.0.1 is special to Source: packets can stay in the client's own
    # in-process loopback queue. Use two different IPv4 loopback addresses.
    $listenPort = if ($Port -eq 27015) { 27016 } else { 27015 }
    return @('-steam','-insecure','-campaign6','-c6hudonly','-novid','-nomaster',
        '-ip','127.0.0.3','-port',"$listenPort",'+plugin_load','left4dead2/addons/campaign6',
        '+connect',"127.0.0.2:$Port")
}

function Get-Campaign6HostFlags {
    # Use the shared profile without installing anything into a player's cfg
    # folder. Only simple, unquoted host options go on the command line.
    $profilePath = Join-Path $PSScriptRoot '..\server\campaign6.cfg'
    foreach ($line in Get-Content -LiteralPath $profilePath) {
        if (!$line -or $line.StartsWith('//')) { continue }
        if ($line -cnotmatch '^(sv_[a-z_]+|net_splitpacket_maxrate|motd_enabled) (coop|[0-9]+)$') {
            throw "Invalid Campaign6 host setting: $line"
        }
        '+' + $Matches[1]
        $Matches[2]
    }
}

function Get-Campaign6ServerFlags(
    [ValidateSet('Local','LAN')][string]$Network,
    [ValidateSet(3,5,6)][int]$Players, [int]$Port, [string]$Map, [string[]]$Welcome
) {
    $flags = @('-game','left4dead2','-console','-insecure','-nomaster','-campaign6',
               '-c6players',"$Players",'-port',"$Port")
    if ($Network -eq 'Local') { $flags += @('-ip','127.0.0.2') }
    $flags += @(Get-Campaign6HostFlags)
    $flags += @('+sv_lan','1','+sv_voiceenable','1','+plugin_load','left4dead2/addons/campaign6_server')
    return $flags + $Welcome + @('+map',$Map,'coop')
}
