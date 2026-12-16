# AI-GENERATED FILE (Claude, Anthropic), at Ari Anaya's request.
# Saves the robot's own network as an auto-connect WiFi profile on this laptop.
# Undo with: netsh wlan delete profile name="MIP-Robot"
$secrets = Get-Content "$PSScriptRoot\..\src\net\wifi_secrets.h" -Raw
$ssid = [regex]::Match($secrets, 'AP_SSID = "([^"]+)"').Groups[1].Value
$pass = [regex]::Match($secrets, 'AP_PASS = "([^"]+)"').Groups[1].Value
if (-not $ssid -or -not $pass) { throw "AP_SSID / AP_PASS not found in wifi_secrets.h" }
$xml = @"
<?xml version="1.0"?>
<WLANProfile xmlns="http://www.microsoft.com/networking/WLAN/profile/v1">
  <name>$ssid</name>
  <SSIDConfig><SSID><name>$ssid</name></SSID></SSIDConfig>
  <connectionType>ESS</connectionType>
  <connectionMode>auto</connectionMode>
  <MSM><security>
    <authEncryption><authentication>WPA2PSK</authentication><encryption>AES</encryption><useOneX>false</useOneX></authEncryption>
    <sharedKey><keyType>passPhrase</keyType><protected>false</protected><keyMaterial>$pass</keyMaterial></sharedKey>
  </security></MSM>
</WLANProfile>
"@
$file = Join-Path $env:TEMP "mip-wifi-profile.xml"
Set-Content -Path $file -Value $xml -Encoding utf8
netsh wlan add profile filename="$file" user=current
Remove-Item $file
