param([string]$Out = "$PSScriptRoot\..\dist\Aetherhaven", [string]$Build = "$PSScriptRoot\..\build-portable")
$ErrorActionPreference = "Stop"
$root = (Resolve-Path "$PSScriptRoot\..").Path

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$studio = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$prepare = "`"$studio\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 -no_logo"
$configure = "cmake -S `"$root`" -B `"$Build`" -G Ninja -DCMAKE_BUILD_TYPE=Release -DMM_PORTABLE=ON -DMM_BUILD_TESTS=OFF"
cmd /c "call $prepare && $configure && cmake --build `"$Build`" --target mmairpg"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

New-Item -ItemType Directory -Force $Out | Out-Null
Copy-Item "$Build\mmairpg.exe" "$Out\Aetherhaven.exe" -Force
robocopy "$root\assets" "$Out\assets" /MIR /XF *.blend *.blend1 /MT:8 /NFL /NDL /NJH /NP | Out-Host
if ($LASTEXITCODE -ge 8) { exit $LASTEXITCODE }
$fullSizeScans = "$root\build\assets\textures"
if (Test-Path "$fullSizeScans\scan_character_albedo.dds") {
    robocopy $fullSizeScans "$Out\assets\textures\scans" "scan_*" /MT:8 /NFL /NDL /NJH /NP | Out-Host
    if ($LASTEXITCODE -ge 8) { exit $LASTEXITCODE }
}
"Fertig: $Out\Aetherhaven.exe"
exit 0
