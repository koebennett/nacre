# Installs Nacre.vst3 and Nacre Tune.vst3 (whichever sit next to this script) into the standard Windows VST3
# folder, where FL Studio looks by default. Right-click > "Run with PowerShell" (it asks for administrator rights).
# The Setup .exe from the same release does the same thing with an uninstaller; use either.
$ErrorActionPreference = "Stop"
if (-not ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Start-Process powershell "-ExecutionPolicy Bypass -File `"$PSCommandPath`"" -Verb RunAs
    exit
}
$dst = Join-Path $env:CommonProgramFiles "VST3"
New-Item -ItemType Directory -Force -Path $dst | Out-Null
$installed = 0
foreach ($name in @("Nacre", "Nacre Tune")) {
    $src = Join-Path $PSScriptRoot "$name.vst3"
    if (-not (Test-Path (Join-Path $src "Contents\x86_64-win\$name.vst3"))) { continue }
    Remove-Item -Recurse -Force (Join-Path $dst "$name.vst3") -ErrorAction SilentlyContinue
    Copy-Item -Recurse -Force $src $dst
    Get-ChildItem -Recurse (Join-Path $dst "$name.vst3") | Unblock-File   # removes the "downloaded from the internet" block
    Write-Host "Installed $dst\$name.vst3"
    $installed++
}
if ($installed -eq 0) { Write-Host "No plug-in found: Nacre.vst3 / Nacre Tune.vst3 must sit next to this script." -ForegroundColor Red; Read-Host "Press Enter"; exit 1 }
Write-Host "In FL Studio: Options > Manage plugins > Find installed plugins (tick 'Verify plugins' if one does not appear)."
Write-Host "If a plug-in still does not load, send me the file $env:TEMP\Nacre-log.txt"
Read-Host "Press Enter to close"
