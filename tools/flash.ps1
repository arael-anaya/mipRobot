# AI-GENERATED FILE (Claude, Anthropic), at Ari Anaya's request.
# Puts one of the two firmwares on the robot, over WiFi unless -Usb is given.
#   tools\flash.ps1 bringup            measurement firmware
#   tools\flash.ps1 robot              balancing firmware
#   add -Monitor to open the console afterwards, -Usb to use the cable
# The robot's network has no internet and the PlatformIO build wants it, so:
# run this while on your normal WiFi and it builds, joins MIP-Robot and uploads.
# If you are already on MIP-Robot it uploads the firmware built last time.
param(
  [Parameter(Mandatory)][ValidateSet("robot", "bringup")][string]$Firmware,
  [switch]$Usb,
  [switch]$Monitor,
  [string]$Address = "192.168.4.1"
)
$repo = Split-Path $PSScriptRoot -Parent
$project = if ($Firmware -eq "bringup") { Join-Path $repo "ai_generated\bringup" } else { $repo }
$pioHome = Join-Path $env:USERPROFILE ".platformio"
$pio = Join-Path $pioHome "penv\Scripts\pio.exe"
if (-not (Test-Path $pio)) { $pio = "pio" }

function Test-RobotNet {
  [bool](Get-NetIPAddress -AddressFamily IPv4 | Where-Object IPAddress -like "192.168.4.*")
}

if ($Usb) {
  & $pio run -d $project -e esp32dev -t upload
  if ($LASTEXITCODE -ne 0) { Write-Host "Upload failed."; exit 1 }
  if ($Monitor) { & $pio device monitor -b 115200 }
  exit
}

$bin = Join-Path $project ".pio\build\ota\firmware.bin"
if (-not (Test-RobotNet)) {
  Write-Host "Building $Firmware"
  & $pio run -d $project -e ota
  if ($LASTEXITCODE -ne 0) { Write-Host "Build failed."; exit 1 }
}
if (-not (Test-Path $bin)) { Write-Host "No built firmware. Run this once on a WiFi with internet."; exit 1 }
Write-Host "Firmware built $((Get-Item $bin).LastWriteTime)"

if ($Address -like "192.168.4.*" -and -not (Test-RobotNet)) {
  Write-Host "Joining MIP-Robot"
  netsh wlan connect name="MIP-Robot" | Out-Null
  for ($i = 0; $i -lt 30 -and -not (Test-RobotNet); $i++) { Start-Sleep 1 }
  if (-not (Test-RobotNet)) { Write-Host "Could not join MIP-Robot. Is the robot powered?"; exit 1 }
  Start-Sleep 2
}

$auth = [regex]::Match((Get-Content (Join-Path $repo "secrets.ini") -Raw), '(?m)^\s*ota_password\s*=\s*(.+?)\s*$').Groups[1].Value
if (-not $auth) { Write-Host "ota_password not found in secrets.ini"; exit 1 }
$python = Join-Path $pioHome "penv\Scripts\python.exe"
$espota = Join-Path $pioHome "packages\framework-arduinoespressif32\tools\espota.py"
Write-Host "Uploading $Firmware to $Address"
& $python $espota -i $Address -p 3232 "--auth=$auth" -f $bin -r
if ($LASTEXITCODE -ne 0) { Write-Host "Upload failed. Check the robot is powered and allow Python through the firewall."; exit 1 }
Write-Host "Upload done."

if ($Monitor) {
  Write-Host "Waiting for the robot to restart (Ctrl+C quits the console)"
  Start-Sleep -Seconds 10
  python (Join-Path $PSScriptRoot "monitor.py") "socket://${Address}:23"
}
