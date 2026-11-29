$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($vsPath) {
            $vsDevCmd = Join-Path $vsPath "Common7\Tools\VsDevCmd.bat"
            if (Test-Path $vsDevCmd) {
                $envDump = cmd /c "`"$vsDevCmd`" -arch=amd64 -host_arch=amd64 -no_logo && set"
                foreach ($line in $envDump) {
                    if ($line -match "^([^=]+)=(.*)$") {
                        [System.Environment]::SetEnvironmentVariable($matches[1], $matches[2], "Process")
                    }
                }
            }
        }
    }
}

if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    Write-Error "MSVC cl.exe not found. Install Visual Studio Build Tools with C++ workload."
    exit 1
}

if (-not (Test-Path "build\CMakeCache.txt")) {
    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

cmake --build build --target mmairpg
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if ($args.Count -eq 0) {
    & .\build\mmairpg.exe --seed 1337
} else {
    & .\build\mmairpg.exe @args
}
