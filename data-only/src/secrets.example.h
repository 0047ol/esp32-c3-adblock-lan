#pragma once
// Copy to secrets.h and replace passwords, or run tools/setup_secrets.py
// from the repository root to generate unique passwords automatically.
// This template contains no real configuration. Never commit secrets.h.
// Empty Wi-Fi values allow hotspot provisioning; saved Wi-Fi takes priority.
static const char* WIFI_SSID = "";
static const char* WIFI_PASS = "";

// This edition uses password-only tab login; authenticated scripts can still
// use WEB_USER with Basic Auth. Replace the public WEB_PASS placeholder.
static const char* WEB_USER = "admin";
static const char* WEB_PASS = "CHANGE_ME_WEB_PASSWORD";

// ArduinoOTA password only; USB does not use it and web OTA uses WEB_PASS.
// Replace this public placeholder with an independent strong password.
static const char* OTA_PASS = "CHANGE_ME_OTA_PASSWORD";
