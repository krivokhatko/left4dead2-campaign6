# Query only public host settings, never secrets or the player's client configuration.
function New-Campaign6ProfileProbe([string]$Path) {
    $queries = (Get-Campaign6HostFlags) | Where-Object { $_.StartsWith('+') } |
        ForEach-Object { $_.Substring(1) }
    Set-Content -LiteralPath $Path -Value ($queries + @('sv_lan')) -Encoding Ascii
}

function Assert-Campaign6HostProfile([string]$Log, [int]$Samples = 2) {
    $lines = Get-Content -LiteralPath $Log
    $settings = @(Get-Campaign6HostFlags) + @('+sv_lan','1')
    for ($i = 0; $i -lt $settings.Count; $i += 2) {
        $expected = '"{0}" = "{1}"' -f $settings[$i].Substring(1),$settings[$i+1]
        # The threaded game console can print the default-value annotation
        # before the quoted name. Match the complete assignment, not column 1.
        if (@($lines -cmatch [regex]::Escape($expected)).Count -lt $Samples) {
            throw "Missing host setting: $expected ($Samples samples required)"
        }
    }
    Write-Host 'Campaign host settings verified in the engine.'
}
