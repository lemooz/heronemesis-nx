# Marvel Nemesis NX — Windows 11 Build Wrapper
# Compiles the Nintendo Switch NRO (deko3d, ARM64, stock clocks) using devkitPro MSYS2.
param(
    [ValidateSet("dk", "gl", "soft")]
    [string]$Renderer = "dk",
    [switch]$LTO,
    [switch]$HostOnly,
    [int]$Jobs = 8
)
$ErrorActionPreference = "Stop"
$bash = "C:\devkitPro\msys2\usr\bin\bash.exe"
if (-not (Test-Path $bash)) {
    throw "devkitPro MSYS2 not found at $bash. Install devkitPro with devkitA64, libnx, and deko3d."
}
$root = (Resolve-Path (Split-Path -Parent $PSScriptRoot)).Path
$msysRoot = "/" + $root.Substring(0, 1).ToLower() + $root.Substring(2).Replace("\", "/")
$extra = if ($LTO) { "-DPORT_LTO=ON" } else { "" }
$target = if ($HostOnly) { "host_check" } else { "" }
$buildDir = "$msysRoot/build/switch-$Renderer" + $(if ($LTO) { "-lto" } else { "" })

$cmd = "cd '$msysRoot' && PORT_RENDERER=$Renderer BUILD_DIR='$buildDir' JOBS=$Jobs TARGET='$target' CMAKE_EXTRA='$extra' ./scripts/build_switch.sh"
Write-Host "Running: $cmd"
& $bash -lc $cmd
if ($LASTEXITCODE -ne 0) { throw "Switch build failed with exit code $LASTEXITCODE" }

if (-not $HostOnly) {
    $nro = Join-Path $root ("build\switch-$Renderer" + $(if ($LTO) { "-lto" } else { "" }) + "\MarvelNemesisNX.nro")
    $dst = Join-Path $root "switch\MarvelNemesisNX\MarvelNemesisNX.nro"
    if (Test-Path $nro) {
        Copy-Item $nro $dst -Force
        Write-Host "Staged NRO -> $dst ($((Get-Item $dst).Length) bytes)"
    }
}
