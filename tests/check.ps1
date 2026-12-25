# Run from an x64 Visual Studio Developer PowerShell.
$ErrorActionPreference = 'Stop'
Push-Location (Split-Path $PSScriptRoot)
try {
    $flags = @('/nologo', '/std:c++20', '/permissive-', '/EHsc', '/DUNICODE', '/D_UNICODE', '/Iinclude')

    # Compile each header as a separate translation unit to catch missing includes.
    $headers = (Get-ChildItem include\qui -Recurse -Filter *.hpp).FullName
    $headers += (Get-ChildItem demo -Filter *.hpp).FullName
    cl.exe @flags /Zs /TP /MP4 @headers qui.hpp
    if ($LASTEXITCODE) { throw 'Standalone header check failed.' }

    New-Item -ItemType Directory -Force x64\tests | Out-Null
    cl.exe @flags /MD /c /Fox64\tests\backend.obj qui.cpp
    if ($LASTEXITCODE) { throw 'Backend build failed.' }
    cl.exe @flags /MD /Fox64\tests\ /Fex64\tests\smoke.exe tests\smoke.cpp tests\modules.cpp x64\tests\backend.obj
    if ($LASTEXITCODE) { throw 'Smoke test build failed.' }
    & .\x64\tests\smoke.exe
    if ($LASTEXITCODE) { throw 'Smoke test failed.' }

    cl.exe @flags /MD /Fox64\tests\ /Fex64\tests\context_menu.exe tests\context_menu.cpp x64\tests\backend.obj
    if ($LASTEXITCODE) { throw 'Context menu test build failed.' }
    & .\x64\tests\context_menu.exe
    if ($LASTEXITCODE) { throw 'Context menu test failed.' }
    Write-Host "Passed $($headers.Count) standalone headers, qui.hpp, smoke and context menu tests."
}
finally {
    Pop-Location
}
