param(
    [Parameter(Mandatory)][string]$Build,
    [Parameter(Mandatory)][string]$X86,
    [string]$Compiler = "ISCC.exe"
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path "$PSScriptRoot\..\..").Path
$output = Join-Path $repo 'build-artifacts\packages'
$stage = Join-Path $repo "build-artifacts\stage-$([guid]::NewGuid().ToString('N'))"
$installerName = 'Lume-1.1.8-windows-x64-setup.exe'
$installer = Join-Path $output $installerName
New-Item -ItemType Directory -Path $stage,$output -Force | Out-Null
foreach ($file in 'Lume.exe','LumeGlass.dll','LumeGlass.NOTICE','LumeIconHost.exe',
        'LumeMinimizeHost64.exe','LumeMinimizeHook64.dll','WebView2Loader.dll',
        'WebView2-LICENSE.txt','WebView2-NOTICE.txt') {
    Copy-Item -LiteralPath (Join-Path $Build $file) -Destination $stage
}
foreach ($file in 'LumeMinimizeHost32.exe','LumeMinimizeHook32.dll') {
    Copy-Item -LiteralPath (Join-Path $X86 $file) -Destination $stage
}
foreach ($file in 'NOTICE.md','SOURCES.md') {
    Copy-Item -LiteralPath "$PSScriptRoot\..\platform\windows\minimize_animation\$file" -Destination "$stage\LumeMinimize.$file"
}
Copy-Item -LiteralPath "$repo\LICENSE","$repo\THIRD-PARTY.md" -Destination $stage
Copy-Item -LiteralPath "$PSScriptRoot\..\licenses" -Destination $stage -Recurse
Copy-Item -LiteralPath "$PSScriptRoot\..\platform\windows\widget_ui\LICENSE" -Destination "$stage\licenses\widget-ui-LICENSE.txt"
Copy-Item -LiteralPath "$PSScriptRoot\..\platform\windows\widget_ui\SOURCES.md" -Destination "$stage\licenses\widget-ui-SOURCES.md"
$ui = Join-Path $Build 'ui'
$manifest = Join-Path $ui 'payload-manifest.txt'
foreach ($relative in Get-Content -LiteralPath $manifest -Encoding utf8) {
    $target = Join-Path "$stage\ui" $relative
    New-Item -ItemType Directory -Path (Split-Path $target) -Force | Out-Null
    Copy-Item -LiteralPath (Join-Path $ui $relative) -Destination $target
}
Copy-Item -LiteralPath $manifest -Destination "$stage\ui"
$privateRoots = @($repo, $env:USERPROFILE) | Where-Object { $_ } | Sort-Object -Unique
$latin1 = [Text.Encoding]::GetEncoding(28591)
$pathSignatures = foreach ($root in $privateRoots) {
    foreach ($path in $root, $root.Replace('\', '/')) {
        foreach ($encoding in [Text.Encoding]::UTF8, [Text.Encoding]::Unicode) {
            $latin1.GetString($encoding.GetBytes($path))
        }
    }
}
function Assert-NoBuildPaths($files, $base) {
    foreach ($file in $files) {
        $contents = $latin1.GetString([IO.File]::ReadAllBytes($file.FullName))
        foreach ($signature in $pathSignatures) {
            if ($contents.IndexOf($signature, [StringComparison]::OrdinalIgnoreCase) -ge 0) {
                $relative = $file.FullName.Substring($base.Length + 1)
                throw "Build machine path embedded in $relative"
            }
        }
    }
}
Assert-NoBuildPaths (Get-ChildItem -LiteralPath $stage -Recurse -File) $stage
& $Compiler /Qp "/DStage=$stage" "/O$output" "$PSScriptRoot\LumeSetup.iss"
if ($LASTEXITCODE) { throw 'Installer compilation failed' }
Assert-NoBuildPaths (Get-Item -LiteralPath $installer) $output
Write-Output "build-artifacts/packages/$installerName"
