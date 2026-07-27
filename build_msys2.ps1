$ErrorActionPreference = "Stop"
$projectRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$buildDir = Join-Path $projectRoot "build"

cmake -S $projectRoot -B $buildDir -G Ninja `
    -DCMAKE_BUILD_TYPE=Release `
    -DCMAKE_CXX_COMPILER="C:/msys64/ucrt64/bin/g++.exe"
if ($LASTEXITCODE -ne 0) { throw "Falló la configuración de CMake." }
cmake --build $buildDir --parallel
if ($LASTEXITCODE -ne 0) { throw "Falló la compilación." }
ctest --test-dir $buildDir --output-on-failure
if ($LASTEXITCODE -ne 0) { throw "Fallaron las pruebas." }

Copy-Item -Force (Join-Path $buildDir "Shining3DStudio.exe") $projectRoot
Copy-Item -Force (Join-Path $buildDir "scan_reconstruct.exe") $projectRoot
if (Test-Path "C:/msys64/ucrt64/bin/libfreeglut.dll") {
    Copy-Item -Force "C:/msys64/ucrt64/bin/libfreeglut.dll" $projectRoot
}
Write-Host "Compilación terminada. Ejecute .\Shining3DStudio.exe"
