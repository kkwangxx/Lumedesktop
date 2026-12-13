param([Parameter(Mandatory=$true)][string]$OutputDirectory)
$ErrorActionPreference='Stop'
$msvc=$env:VCToolsInstallDir
if(!$msvc){throw 'Run the build from an x64 Native Tools command prompt.'}
$output=[IO.Path]::GetFullPath($OutputDirectory)
New-Item -ItemType Directory -Force $output | Out-Null
$savedInclude=$env:INCLUDE;$savedLib=$env:LIB;$savedPath=$env:PATH
try {
  $env:PATH="$msvc/bin/Hostx64/x64;$savedPath"
  & "$msvc/bin/Hostx64/x64/cl.exe" /nologo /MT /O2 /std:c++20 /EHsc /W3 /DNOMINMAX /utf-8 "/Fo$output/compile-material-shaders.obj" "/Fe$output/compile-material-shaders.exe" "$PSScriptRoot/compile-material-shaders.cpp" /link d3dcompiler.lib
  if($LASTEXITCODE){throw "MSVC material shader compiler build failed ($LASTEXITCODE)."}
  & "$output/compile-material-shaders.exe" "$output/material-shader-bytecode.h"
  if($LASTEXITCODE){throw "Material shader compilation failed ($LASTEXITCODE)."}
  & "$msvc/bin/Hostx64/x64/cl.exe" /nologo /LD /MT /O2 /std:c++20 /EHsc /W3 /DNDEBUG /DWINRT_NO_SOURCE_LOCATION /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /Zc:__cplusplus /utf-8 "/I$output" "/Fo$output/material_engine.obj" "/Fe$output/LumeGlass.dll" "$PSScriptRoot/material_engine.cpp" /link user32.lib gdi32.lib comctl32.lib dwmapi.lib windowsapp.lib runtimeobject.lib "/IMPLIB:$output/LumeGlass.lib"
  if($LASTEXITCODE){throw "MSVC material build failed ($LASTEXITCODE)."}
  Copy-Item -LiteralPath "$PSScriptRoot/LumeGlass.NOTICE" -Destination "$output/LumeGlass.NOTICE"
} finally {$env:INCLUDE=$savedInclude;$env:LIB=$savedLib;$env:PATH=$savedPath}
