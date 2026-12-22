param(
    [Parameter(Mandatory)][string]$Installer,
    [Parameter(Mandatory)][string]$TempDirectory
)
$ErrorActionPreference = 'Stop'
$installerPath = (Resolve-Path -LiteralPath $Installer).Path
$testDirectory = Join-Path $TempDirectory "lume-installer-upgrade-$([Guid]::NewGuid().ToString('N'))"
$destination = Join-Path $testDirectory 'Lume test installation'
New-Item -ItemType Directory -Path $destination -Force | Out-Null

function Install-Lume([string]$name) {
    $logPath = Join-Path $testDirectory "$name.log"
    $arguments = @(
        '/SP-', '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/RESTARTEXITCODE=3010', '/NOICONS',
        ('/DIR="{0}"' -f $destination), ('/LOG="{0}"' -f $logPath)
    )
    $setup = Start-Process -FilePath $installerPath -ArgumentList $arguments -WindowStyle Hidden -PassThru -Wait
    if ($setup.ExitCode -ne 0) {
        if (Test-Path -LiteralPath $logPath -PathType Leaf) {
            Get-Content -LiteralPath $logPath -Tail 40 | Write-Host
        }
        throw "$name failed with installer exit code $($setup.ExitCode)."
    }
}

function Get-InstalledGeneration {
    $manifest = Join-Path $destination 'minimize-animation.ini'
    $generationLine = [regex]::Match((Get-Content -LiteralPath $manifest -Raw), '(?m)^\[payload\]\r?\ngeneration=([0-9a-f]{64})\r?$')
    if (!$generationLine.Success) {
        throw 'The installed animation manifest does not identify a valid generation.'
    }
    $generation = $generationLine.Groups[1].Value
    $bundle = Join-Path $destination "minimize-animation\$generation"
    foreach ($bits in 32, 64) {
        $companions = @("LumeMinimizeHost$bits.exe", "LumeMinimizeHook$bits-$generation.dll")
        foreach ($companion in $companions) {
            if (!(Test-Path -LiteralPath (Join-Path $bundle $companion) -PathType Leaf)) {
                throw "The installed animation bundle is missing $companion."
            }
        }
    }
    return $generation
}

$legacyHook = Join-Path $destination 'LumeMinimizeHook64.dll'
Set-Content -LiteralPath $legacyHook -Value 'Legacy animation hook lock fixture.'
$legacyHash = (Get-FileHash -LiteralPath $legacyHook).Hash
$legacyLock = [IO.File]::Open($legacyHook, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::Read)
try {
    Install-Lume 'upgrade'
    if ((Get-FileHash -LiteralPath $legacyHook).Hash -ne $legacyHash) {
        throw 'The upgrade changed the locked legacy animation hook.'
    }

    $generation = Get-InstalledGeneration
    $hook = Join-Path $destination "minimize-animation\$generation\LumeMinimizeHook64-$generation.dll"
    $hookHash = (Get-FileHash -LiteralPath $hook).Hash
    $hookLock = [IO.File]::Open($hook, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::Read)
    try {
        Install-Lume 'reinstall'
        if ((Get-InstalledGeneration) -cne $generation -or (Get-FileHash -LiteralPath $hook).Hash -ne $hookHash) {
            throw 'The reinstall changed the installed generation or its locked animation hook.'
        }
        if ((Get-FileHash -LiteralPath $legacyHook).Hash -ne $legacyHash) {
            throw 'The reinstall changed the locked legacy animation hook.'
        }
    } finally {
        $hookLock.Dispose()
    }
} finally {
    $legacyLock.Dispose()
}
Write-Host 'Upgrade and reinstall passed with locked animation hooks.'
