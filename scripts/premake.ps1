# Runs the premake pinned in premake.lock, downloading and checking it on first use
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$Lock = @{}
foreach ($Line in Get-Content (Join-Path $PSScriptRoot 'premake.lock')) {
    $Fields = @($Line.Trim() -split '\s+')
    if ($Fields[0] -eq '' -or $Fields[0].StartsWith('#')) {
        continue
    }
    $Lock[$Fields[0]] = @($Fields | Select-Object -Skip 1)
}

# Windows on ARM runs the x64 build
$Version = $Lock['version'][0]
$Asset = $Lock['windows-x64'][0]
$Sha256 = $Lock['windows-x64'][1]

$CacheDir = Join-Path $PSScriptRoot ".cache/premake-$Version"
$Binary = Join-Path $CacheDir 'premake5.exe'

if (-not (Test-Path $Binary)) {
    $Temp = Join-Path $PSScriptRoot ".cache/download.$PID"
    New-Item -ItemType Directory -Force $Temp | Out-Null

    try {
        [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
        $Archive = Join-Path $Temp $Asset
        Write-Host "premake.ps1: downloading $Asset"
        Invoke-WebRequest -UseBasicParsing -Uri "https://github.com/premake/premake-core/releases/download/v$Version/$Asset" -OutFile $Archive

        $Actual = (Get-FileHash -Algorithm SHA256 $Archive).Hash.ToLower()
        if ($Actual -ne $Sha256) {
            throw "premake.ps1: checksum mismatch for $Asset (got $Actual)"
        }

        Expand-Archive -Force $Archive -DestinationPath $Temp
        New-Item -ItemType Directory -Force $CacheDir | Out-Null
        Move-Item (Join-Path $Temp 'premake5.exe') $Binary
    } finally {
        Remove-Item -Recurse -Force $Temp -ErrorAction SilentlyContinue
    }
}

& $Binary @args
exit $LASTEXITCODE
