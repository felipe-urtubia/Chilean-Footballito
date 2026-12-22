# Windows PowerShell 5.1. The batch launcher forwards the arguments unchanged.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root 'build-ci'
$gui = 'FootballManager'
$cli = 'FootballManagerCLI'
$tests = 'FootballManagerTests'
$script:exitCode = 1

function Show-BuildHelp {
    @'
Chilean Footballito - build.bat [modo] [opciones]

  --gui        Compila y abre el juego (predeterminado).
  --cli        Compila y abre la consola.
  --validate   Compila la consola y valida el proyecto y las plantillas.
  --tests      Compila y ejecuta las pruebas.
  --all        Compila todo, ejecuta las pruebas y abre el juego.
  --verify     Compila todo, ejecuta las pruebas y valida sin abrir el juego.
  --run-tests  Agrega las pruebas al modo elegido.
  --no-run     Solo compila e instala, sin pruebas, validacion ni apertura.
  --help, -h   Muestra esta ayuda.

Variables opcionales:
  CMAKE_BUILD_PARALLEL_LEVEL   Trabajos simultaneos de CMake.
  FM_SKIP_RUN=1                Equivale a --no-run.
  FM_FORCE_FALLBACK=1          Usa g++ y windres directamente.

Los ejecutables se instalan en la carpeta del juego tras las comprobaciones.
Las versiones reemplazadas se guardan en build-ci\backups.
'@
}

function Assert-BuildExit([int]$code, [string]$step) {
    if ($code -ne 0) {
        $script:exitCode = $code
        throw "$step (codigo $code)."
    }
}

function Invoke-CMakeBuild {
    $configure = @('-S', $root, '-B', $build, '-DCMAKE_BUILD_TYPE=Release',
                   '-DBUILD_TESTING=ON', '-DFM_COPY_TO_ROOT=OFF')
    if (!(Test-Path -LiteralPath "$build\CMakeCache.txt")) {
        $configure += @('-G', $generator, '-DCMAKE_CXX_COMPILER=g++')
    }
    Write-Host "CMake / $generator / Release / $jobs trabajos"
    & cmake.exe @configure | Tee-Object -FilePath "$build\cmake-config.log"
    Assert-BuildExit $LASTEXITCODE 'Fallo la configuracion de CMake'
    & cmake.exe --build $build --config Release --parallel $jobs --target @targets |
        Tee-Object -FilePath "$build\cmake-build.log"
    Assert-BuildExit $LASTEXITCODE 'Fallo la compilacion de CMake'
}

function Invoke-DirectBuild {
    # Separate output so a direct build can never satisfy a later CMake build.
    Write-Host 'Compilacion directa con g++'
    $sourceFiles = Get-ChildItem -LiteralPath "$root\src" -Recurse -Filter '*.cpp' -File |
        ForEach-Object { $_.FullName.Substring($root.Length+1).Replace('\','/') }
    $flags = @('-std=c++17','-O1','-DNDEBUG','-Iinclude','-Isrc','-I.','-static',
               '-static-libgcc','-static-libstdc++')
    $libs = @('-lcomctl32','-lgdi32','-lwinmm','-lshell32','-lole32','-luuid','-lgdiplus')
    foreach ($name in $targets) {
        Write-Host "Compilando $name..."
        $files = $sourceFiles | Where-Object { $_ -notin @('src/main.cpp','src/winmain.cpp') }
        $options = @()
        if ($name -eq $gui) {
            & windres.exe -I . -i Chilean_Footballito.rc -O coff -o "$bin\icon.o"
            Assert-BuildExit $LASTEXITCODE 'Fallo el icono de Windows'
            $files += 'src/winmain.cpp'
            $options = @('-mwindows', "$bin\icon.o")
        } elseif ($name -eq $cli) {
            $files = $files | Where-Object { $_ -notmatch '^src/gui/|^src/ui/keyboard_shortcuts\.cpp$' }
            $files += 'src/main.cpp'
            $options = @('-DFM_CONSOLE_DEFAULT=1')
        } else {
            $files = $files | Where-Object {
                $_ -ne 'src/engine/game_controller.cpp' -and
                ($_ -notlike 'src/ui/*' -or $_ -match '/(economy_fairplay|global_search|keyboard_shortcuts)\.cpp$')
            }
            $files += 'tests/project_tests.cpp','tests/team_ai_momentum_tests.cpp','tests/match_center_tests.cpp'
        }
        $rsp = Join-Path $bin "$name.rsp"
        $files | ForEach-Object { '"' + $_ + '"' } | Set-Content -LiteralPath $rsp -Encoding ASCII
        & g++.exe @flags "@$rsp" @options -o "$bin\$name.exe" @libs
        Assert-BuildExit $LASTEXITCODE "Fallo la compilacion directa de $name"
    }
}

function Install-BuildOutputs {
    # Check every destination before replacing the first file. Never terminate a running game.
    $changed = @()
    foreach ($name in $targets) {
        $dest = Join-Path $root "$name.exe"
        if (Test-Path -LiteralPath $dest) {
            if ((Get-FileHash -LiteralPath $dest).Hash -eq (Get-FileHash -LiteralPath "$bin\$name.exe").Hash) {
                continue
            }
            try {
                $handle = [IO.File]::Open($dest, 'Open', 'ReadWrite', 'None')
                $handle.Dispose()
            } catch {
                throw "No se puede actualizar $name.exe. Si esta abierto, guarda tu partida y cierralo. La compilacion queda en $bin."
            }
        }
        $changed += $name
    }
    if (!$changed.Count) { Write-Host 'Los ejecutables ya estan actualizados.'; return }
    $backup = Join-Path $build ('backups\' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
    foreach ($name in $changed) {
        $dest = Join-Path $root "$name.exe"
        if (Test-Path -LiteralPath $dest) {
            # Windows replaces the old file and keeps it as the backup in one operation.
            [IO.Directory]::CreateDirectory($backup) | Out-Null
            $candidate = Join-Path $backup "$name.new"
            [IO.File]::Copy("$bin\$name.exe", $candidate)
            [IO.File]::Replace($candidate, $dest, "$backup\$name.exe")
            Write-Host "Respaldo: $backup\$name.exe"
        } else {
            [IO.File]::Copy("$bin\$name.exe", $dest)
        }
        Write-Host "Actualizado: $dest"
    }
}

function Invoke-ReleaseMetadataCheck {
    $python = Get-Command python.exe -ErrorAction SilentlyContinue
    if (!$python) {
        Write-Warning 'No se encontro Python; se omite la comprobacion de metadatos de release.'
        return
    }
    Write-Host 'Comprobando metadatos de release...'
    & $python.Source (Join-Path $root 'tools\check_release_metadata.py')
    Assert-BuildExit $LASTEXITCODE 'Fallaron los metadatos de release'
}

try {
    Write-Host '=== Chilean Footballito ==='
    $mode = ''
    $runTests = $false
    $skipRun = $env:FM_SKIP_RUN -eq '1'
    $forward = @()
    foreach ($arg in $args) {
        switch ($arg) {
            { $_ -in '--help','-h' } { Show-BuildHelp; exit 0 }
            '--no-run'    { $skipRun = $true }
            '--run-tests' { $runTests = $true }
            { $_ -in '--gui','--cli','--validate','--tests','--all','--verify' } {
                if ($mode -and $mode -ne $_) { throw "Elige un solo modo. Usa --help para ver las opciones." }
                $mode = $_
            }
            default { $forward += $arg }
        }
    }
    if (!$mode) { $mode = '--gui' }
    $runTests = $runTests -or $mode -in '--tests','--all','--verify'
    $validate = $mode -in '--validate','--verify'
    $targets = @()
    if ($mode -in '--gui','--all','--verify') { $targets += $gui }
    if ($validate -or $mode -in '--cli','--all') { $targets += $cli }
    if ($runTests) { $targets += $tests }

    Set-Location -LiteralPath $root
    $direct = $env:FM_FORCE_FALLBACK -eq '1' -or !(Get-Command cmake.exe -ErrorAction SilentlyContinue)
    if (!$direct) {
        $cache = Join-Path $build 'CMakeCache.txt'
        if (Test-Path -LiteralPath $cache) {
            $line = Select-String -LiteralPath $cache -Pattern '^CMAKE_GENERATOR:INTERNAL=(.+)$'
            if (!$line) { throw "No se pudo leer el generador de $cache." }
            $generator = $line.Matches[0].Groups[1].Value
            if ($generator -notin 'Ninja','MinGW Makefiles') {
                throw "Generador no compatible en build-ci ($generator). Usa MinGW Makefiles o Ninja."
            }
        } elseif (Get-Command ninja.exe -ErrorAction SilentlyContinue) {
            $generator = 'Ninja'
        } elseif (Get-Command mingw32-make.exe -ErrorAction SilentlyContinue) {
            $generator = 'MinGW Makefiles'
        } else {
            $direct = $true
        }
    }
    $bin = Join-Path $build 'bin'
    if ($direct) { $bin = Join-Path $build 'fallback\bin' }
    [IO.Directory]::CreateDirectory($bin) | Out-Null
    Write-Host "Objetivos: $($targets -join ', ')"
    if ($direct) {
        Invoke-DirectBuild
    } else {
        $jobs = [Math]::Min(5, [Environment]::ProcessorCount)
        if ($env:CMAKE_BUILD_PARALLEL_LEVEL) {
            $jobs = [int]$env:CMAKE_BUILD_PARALLEL_LEVEL
            if ($jobs -lt 1) { throw 'CMAKE_BUILD_PARALLEL_LEVEL debe ser mayor que cero.' }
        }
        Invoke-CMakeBuild
    }
    foreach ($name in $targets) {
        if (!(Test-Path -LiteralPath "$bin\$name.exe" -PathType Leaf)) { throw "Falta $bin\$name.exe." }
    }
    if (!$skipRun -and $runTests) {
        Write-Host 'Ejecutando pruebas...'
        if (!$direct -and (Get-Command ctest.exe -ErrorAction SilentlyContinue)) {
            & ctest.exe --test-dir $build --output-on-failure --no-tests=error -C Release
        } else {
            & "$bin\$tests.exe"
        }
        Assert-BuildExit $LASTEXITCODE 'Fallaron las pruebas'
    }
    if (!$skipRun -and $validate) {
        Write-Host 'Validando el proyecto...'
        & "$bin\$cli.exe" --validate
        Assert-BuildExit $LASTEXITCODE 'Fallo la validacion'
    }
    if (!$skipRun -and $mode -eq '--verify') {
        Invoke-ReleaseMetadataCheck
    }
    Install-BuildOutputs
    if ($skipRun) {
        Write-Host 'Solo compilacion. Se omitieron pruebas, validacion y apertura.'
    } elseif ($mode -eq '--verify') {
        Write-Host 'Verificacion completa exitosa.'
    } elseif ($mode -eq '--cli') {
        & "$root\$cli.exe" @forward
        exit $LASTEXITCODE
    } elseif ($mode -in '--gui','--all') {
        $launch = @{FilePath = "$root\$gui.exe"; WorkingDirectory = $root}
        if ($forward.Count) { $launch.ArgumentList = $forward }
        Start-Process @launch -WindowStyle Normal
    }
    exit 0
} catch {
    [Console]::Error.WriteLine("[ERROR] $($_.Exception.Message)")
    exit $script:exitCode
}
