# Regression checks for the Windows launcher. No game files or saves are used.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$lab = Join-Path ([IO.Path]::GetTempPath()) ("Footballito build " + [guid]::NewGuid().ToString("N"))
$launcher = Join-Path $lab 'build.bat'
$priorSkip = $env:FM_SKIP_RUN
$priorForce = $env:FM_FORCE_FALLBACK
$priorCheck = $env:FM_TEST_FAILURE
$env:FM_SKIP_RUN = $env:FM_FORCE_FALLBACK = $env:FM_TEST_FAILURE = $null

function Assert-Check($condition, $message) {
    if (!$condition) { throw $message }
    Write-Host "OK - $message"
}

function Invoke-TestBuild([int]$expected, [string[]]$options) {
    $log = & $launcher @options
    $actual = $LASTEXITCODE
    if ($expected -ne $actual) {
        throw "build.bat $options => $actual (expected $expected): $log"
    }
    if ($actual -ne 0 -and $log -match 'Verificacion completa exitosa') {
        throw "Reported success on failure: $log"
    }
    Write-Host "OK - build.bat $options => $actual"
}

try {
    [IO.Directory]::CreateDirectory("$lab\tools") | Out-Null
    Copy-Item -LiteralPath "$root\build.bat" -Destination $lab
    Copy-Item -LiteralPath "$root\tools\build.ps1" -Destination "$lab\tools"
    @'
cmake_minimum_required(VERSION 3.16)
project(BuildSmoke LANGUAGES CXX)
include(CTest)
if(FM_COPY_TO_ROOT OR NOT BUILD_TESTING)
    message(FATAL_ERROR "The launcher must stage builds with tests enabled")
endif()
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
foreach(target FootballManager FootballManagerTests FootballManagerCLI)
    add_executable(${target} main.cpp)
    target_compile_definitions(${target} PRIVATE ${target})
endforeach()
add_test(NAME Smoke COMMAND FootballManagerTests)
'@ | Set-Content -LiteralPath "$lab\CMakeLists.txt" -Encoding ASCII
    @'
#include <cstdlib>
#include <cstring>
int main(int argc, char** argv) {
    const char* failure = std::getenv("FM_TEST_FAILURE");
#ifdef FootballManagerTests
    return failure && !std::strcmp(failure,"test") ? 7 : 0;
#elif defined(FootballManagerCLI)
    if (argc != 2 || std::strcmp(argv[1],"--validate")) return 11;
    return failure && !std::strcmp(failure,"validation") ? 9 : 0;
#else
    return 0;
#endif
}
'@ | Set-Content -LiteralPath "$lab\main.cpp" -Encoding ASCII

    # A preconfigured tree must keep its generator even when Ninja is installed.
    & cmake.exe -S $lab -B "$lab\build-ci" -G 'MinGW Makefiles' -DCMAKE_CXX_COMPILER=g++ | Out-Null
    if ($LASTEXITCODE) { throw 'Could not configure the fixture.' }
    Invoke-TestBuild 0 @('--help')
    $exe = Join-Path $lab 'FootballManager.exe'
    Set-Content -LiteralPath $exe -Value 'previous version' -Encoding ASCII
    $original = (Get-FileHash -LiteralPath $exe).Hash
    $env:FM_TEST_FAILURE = 'test'
    Invoke-TestBuild 8 @('--verify')
    Assert-Check (!(Test-Path -LiteralPath "$lab\FootballManagerCLI.exe")) 'Tests stop installation'
    $env:FM_TEST_FAILURE = 'validation'
    Invoke-TestBuild 9 @('--verify')
    Invoke-TestBuild 9 @('--run-tests','--validate')
    Assert-Check ((Get-FileHash -LiteralPath $exe).Hash -eq $original) 'Failed verification preserves the game'
    $env:FM_TEST_FAILURE = $null
    Invoke-TestBuild 0 @('--tests')
    Assert-Check ((Get-FileHash -LiteralPath $exe).Hash -eq $original) 'Tests do not install a stale game'
    $locked = [IO.File]::Open($exe, 'Open', 'Read', 'Read')
    try {
        Invoke-TestBuild 1 @('--gui','--no-run')
    } finally {
        $locked.Dispose()
    }
    Assert-Check ((Get-FileHash -LiteralPath $exe).Hash -eq $original) 'Locked game remains untouched'
    Invoke-TestBuild 0 @('--verify')
    $copy = Get-ChildItem -LiteralPath "$lab\build-ci\backups" -Recurse -Filter 'FootballManager.exe'
    Assert-Check ((Get-FileHash -LiteralPath $copy.FullName).Hash -eq $original) 'Backup preserves the original bytes'
    Assert-Check ((Get-FileHash -LiteralPath $exe).Hash -eq (Get-FileHash -LiteralPath "$lab\build-ci\bin\FootballManager.exe").Hash) 'Verified game installed'
    $env:FM_TEST_FAILURE = 'test'
    Invoke-TestBuild 0 @('--all','--no-run')
    Assert-Check (@(Get-ChildItem -LiteralPath "$lab\build-ci\backups" -Directory).Count -eq 1) 'No duplicate backup'

    # The direct path must use the console definition and return native exit codes.
    [IO.Directory]::CreateDirectory("$lab\src") | Out-Null
    [IO.Directory]::CreateDirectory("$lab\tests") | Out-Null
    Set-Content -LiteralPath "$lab\src\a.cpp","$lab\src\b.cpp" -Value '// shared' -Encoding ASCII
    Set-Content -LiteralPath "$lab\tests\team_ai_momentum_tests.cpp","$lab\tests\match_center_tests.cpp" -Value '// suite' -Encoding ASCII
    @'
#if !FM_CONSOLE_DEFAULT
#error Missing console flag
#endif
#define FootballManagerCLI
#include "../main.cpp"
'@ | Set-Content -LiteralPath "$lab\src\main.cpp" -Encoding ASCII
    @'
#define FootballManagerTests
#include "../main.cpp"
'@ | Set-Content -LiteralPath "$lab\tests\project_tests.cpp" -Encoding ASCII
    $env:FM_FORCE_FALLBACK = '1'
    Invoke-TestBuild 7 @('--tests')
    $env:FM_TEST_FAILURE = 'validation'
    Invoke-TestBuild 9 @('--validate')
    $env:FM_TEST_FAILURE = $null
    Invoke-TestBuild 0 @('--validate','--run-tests')
} finally {
    $env:FM_SKIP_RUN = $priorSkip
    $env:FM_FORCE_FALLBACK = $priorForce
    $env:FM_TEST_FAILURE = $priorCheck
    Write-Host "Fixture: $lab"
}
