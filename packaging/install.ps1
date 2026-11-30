[CmdletBinding()]
param(
    [ValidatePattern('^\d+\.\d+\.\d+$')]
    [string]$Version = '0.4.0',
    [string]$InstallRoot = (Join-Path $env:LOCALAPPDATA 'Flecha'),
    [string]$ArchivePath,
    [string]$ChecksumsPath,
    [switch]$NoPathUpdate
)

$ErrorActionPreference = 'Stop'
$repository = 'segfaultcafe/flecha'
$platform = 'windows-x86_64'
$asset = "flecha-$Version-$platform.zip"
$temporaryDirectory = Join-Path ([IO.Path]::GetTempPath()) ("flecha-install-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $temporaryDirectory | Out-Null

try {
    if (-not $ArchivePath) {
        $releaseUrl = "https://github.com/$repository/releases/download/v$Version"
        $ArchivePath = Join-Path $temporaryDirectory $asset
        $ChecksumsPath = Join-Path $temporaryDirectory 'SHA256SUMS'
        Write-Host "Downloading Flecha $Version for $platform..."
        Invoke-WebRequest -UseBasicParsing -Uri "$releaseUrl/$asset" -OutFile $ArchivePath
        Invoke-WebRequest -UseBasicParsing -Uri "$releaseUrl/SHA256SUMS" -OutFile $ChecksumsPath
    }

    if ($ChecksumsPath) {
        $checksumLine = Get-Content $ChecksumsPath | Where-Object {
            $_ -match "^[0-9a-fA-F]{64}\s+\*?$([regex]::Escape($asset))$"
        } | Select-Object -First 1
        if (-not $checksumLine) {
            throw "No checksum for $asset in $ChecksumsPath"
        }
        $expected = ($checksumLine -split '\s+')[0]
        $actual = (Get-FileHash -Algorithm SHA256 -Path $ArchivePath).Hash
        if ($actual -ne $expected) {
            throw "Checksum verification failed for $asset"
        }
    }

    $unpacked = Join-Path $temporaryDirectory 'unpacked'
    Expand-Archive -LiteralPath $ArchivePath -DestinationPath $unpacked
    $bundle = Join-Path $unpacked "flecha-$Version-$platform"
    foreach ($tool in @('flecha.exe', 'longbow.exe', 'flecha-lsp.exe')) {
        if (-not (Test-Path (Join-Path $bundle "bin\$tool"))) {
            throw "Release archive is missing bin/$tool"
        }
    }

    $versions = Join-Path $InstallRoot 'versions'
    $versionRoot = Join-Path $versions $Version
    if (Test-Path $versionRoot) {
        throw "Flecha $Version is already installed at $versionRoot"
    }
    New-Item -ItemType Directory -Force -Path $versions | Out-Null
    Move-Item -LiteralPath $bundle -Destination $versionRoot

    $current = Join-Path $InstallRoot 'current'
    if (Test-Path $current) {
        [IO.Directory]::Delete($current)
    }
    New-Item -ItemType Junction -Path $current -Target $versionRoot | Out-Null
    $binDirectory = Join-Path $current 'bin'

    if (-not $NoPathUpdate) {
        $userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
        $entries = @($userPath -split ';' | Where-Object { $_ })
        if ($entries -notcontains $binDirectory) {
            $newPath = (@($binDirectory) + $entries) -join ';'
            [Environment]::SetEnvironmentVariable('Path', $newPath, 'User')
        }
    }

    Write-Host "Installed Flecha $Version, Longbow, and flecha-lsp in $versionRoot"
    Write-Host "Open a new terminal so that $binDirectory is available on PATH."
}
finally {
    Remove-Item -LiteralPath $temporaryDirectory -Recurse -Force -ErrorAction SilentlyContinue
}
