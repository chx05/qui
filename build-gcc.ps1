# Examples: .\build-gcc.cmd
#           .\build-gcc.cmd Debug -Test
#           .\build-gcc.cmd -Compiler C:\mingw64\bin\g++.exe
param(
    [ValidateSet('Debug', 'Release')]
    [string] $Configuration = 'Release',
    [switch] $Test,
    [string] $Compiler
)

$ErrorActionPreference = 'Stop'
if (!$Compiler) {
    $candidates = @(
        'x86_64-w64-mingw32-g++.exe', 'g++.exe',
        "$HOME\Desktop\mingw64\bin\g++.exe", 'C:\mingw64\bin\g++.exe',
        'C:\msys64\ucrt64\bin\g++.exe', 'C:\msys64\mingw64\bin\g++.exe'
    )
    foreach ($name in $candidates) {
        $Compiler = (Get-Command $name -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1).Source
        if ($Compiler) { break }
    }
}
if (!$Compiler) { throw 'MinGW-w64 g++ not found. Pass -Compiler C:\mingw64\bin\g++.exe.' }
$Compiler = (Get-Command $Compiler -CommandType Application | Select-Object -First 1).Source

$flags = @('-std=c++20', '-I.', '-Iinclude', '-DUNICODE', '-D_UNICODE', '-D_WIN32_WINNT=0x0A00')
if ($Configuration -eq 'Debug') {
    $flags += '-O0', '-g'
} else {
    $flags += '-O2', '-DNDEBUG'
}
$link = @('-static', '-ld3d11', '-ldxgi', '-ldcomp', '-luser32')

function Invoke-QuiGcc {
    & $Compiler @flags @args
    if ($LASTEXITCODE) { throw "g++ failed (exit code $LASTEXITCODE)." }
}

$oldPath = $env:Path
Push-Location -LiteralPath $PSScriptRoot
try {
    # MinGW's helper programs need the DLLs in the compiler's bin directory.
    $env:Path = "$(Split-Path -Parent $Compiler);$oldPath"
    $target = & $Compiler -dumpmachine
    if ($LASTEXITCODE -or $target -notmatch 'mingw32') { throw "Expected MinGW-w64 g++, got '$target' from $Compiler." }
    Write-Host "Using $Compiler ($target) - $Configuration"

    $out = "build\gcc\$Configuration"
    New-Item -ItemType Directory -Force -Path $out | Out-Null
    Write-Host 'Building qui and the demo...'
    Invoke-QuiGcc -c qui.cpp -o "$out\qui.o"
    Invoke-QuiGcc Demo.cpp "$out\qui.o" @link -mwindows -o "$out\qui_demo.exe"
    Copy-Item -LiteralPath 'Regular.ttf', 'Bold.ttf', 'Lucide.ttf' -Destination $out -Force
    Write-Host "Built $PSScriptRoot\$out\qui_demo.exe"

    if ($Test) {
        # As in CMake, keep assertions enabled in the tests even for Release.
        $flags += '-UNDEBUG'
        Write-Host 'Building and running tests...'
        Invoke-QuiGcc tests\smoke.cpp tests\modules.cpp "$out\qui.o" @link -o "$out\smoke.exe"
        Invoke-QuiGcc tests\context_menu.cpp "$out\qui.o" @link -o "$out\context_menu.exe"
        foreach ($name in 'smoke', 'context_menu') {
            & ".\$out\$name.exe"
            if ($LASTEXITCODE) { throw "$name failed (exit code $LASTEXITCODE)." }
        }
        Write-Host 'Checking standalone headers...'
        $headers = Get-ChildItem include\qui, demo -Recurse -Filter *.hpp -File | Resolve-Path -Relative
        Invoke-QuiGcc -fsyntax-only -Wno-pragma-once-outside-header -x c++-header @headers qui.hpp
        Write-Host 'Standalone headers, smoke and context_menu passed.'
    }
}
finally {
    $env:Path = $oldPath
    Pop-Location
}
