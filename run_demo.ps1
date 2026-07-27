$ErrorActionPreference = "Stop"
$projectRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $projectRoot
if (-not (Test-Path ".\Shining3DStudio.exe")) {
    & ".\build_msys2.ps1"
}
& ".\Shining3DStudio.exe"

