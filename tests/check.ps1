# Run from an x64 Visual Studio Developer PowerShell after restoring NuGet packages.
$ErrorActionPreference = 'Stop'
Push-Location (Split-Path $PSScriptRoot)
try {
    $packages = [xml](Get-Content -Raw packages.config)
    $version = ($packages.packages.package | Where-Object id -eq 'raylib').version
    $native = "packages\raylib.$version\build\native"
    if (!(Test-Path "$native\include\raylib.h")) { throw 'Restore raylib from packages.config first.' }

    $flags = @('/nologo', '/std:c++20', '/permissive-', '/EHsc', '/DUNICODE', '/D_UNICODE',
               '/DPLATFORM_DESKTOP', '/DGRAPHICS_API_OPENGL_33', '/Iinclude', "/I$native\include")

    # Compile each header as a separate translation unit to catch missing includes.
    $headers = (Get-ChildItem include\qui -Recurse -Filter *.hpp).FullName
    $headers += (Get-ChildItem demo -Filter *.hpp).FullName
    cl.exe @flags /Zs /TP /MP4 @headers qui.hpp
    if ($LASTEXITCODE) { throw 'Standalone header check failed.' }

    New-Item -ItemType Directory -Force x64\tests | Out-Null
    cl.exe @flags /MD /Fox64\tests\ /Fex64\tests\smoke.exe tests\smoke.cpp tests\modules.cpp "$native\lib\x64\raylib.lib" winmm.lib shell32.lib
    if ($LASTEXITCODE) { throw 'Smoke test build failed.' }
    & .\x64\tests\smoke.exe
    if ($LASTEXITCODE) { throw 'Smoke test failed.' }

    cl.exe @flags /MD /Fox64\tests\ /Fex64\tests\context_menu.exe tests\context_menu.cpp "$native\lib\x64\raylib.lib" winmm.lib shell32.lib
    if ($LASTEXITCODE) { throw 'Context menu test build failed.' }
    & .\x64\tests\context_menu.exe
    if ($LASTEXITCODE) { throw 'Context menu test failed.' }
    Write-Host "Passed $($headers.Count) standalone headers, qui.hpp, smoke and context menu tests."
}
finally {
    Pop-Location
}
