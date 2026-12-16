// Private: ignored by git.
#pragma once
// Home network the robot joins (2.4 GHz only). Leave empty to skip.
constexpr const char* HOME_SSID = "";
constexpr const char* HOME_PASS = "";
// Network the robot creates when it cannot join the home one (password 8+ chars).
constexpr const char* AP_SSID = "MIP-Robot";
constexpr const char* AP_PASS = "bacee12225d3";
// Password for uploading firmware. Put the same one in secrets.ini.
constexpr const char* OTA_PASS = "b8418a5dc8187258";
