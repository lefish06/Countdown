#pragma once
#if __has_include("secrets.h")
#include "secrets.h"
#else
#define WIFI_SSID ""
#define WIFI_PASSWORD ""
#endif
#ifndef TVSPORTS_DEMO
#define TVSPORTS_DEMO 0
#endif
#ifndef CYD_ST7789
#define CYD_ST7789 1
#endif
// Following variants share the same LCD pins. Other screen sizes are unsupported.
#define SCREEN_ROTATION 1
#define SCREEN_BRIGHTNESS 180
#define SCREEN_INVERT false // true if colors are negative
#define SCREEN_RGB_ORDER false // true if red and blue are swapped
#define DATA_REFRESH_MS (15UL * 60UL * 1000UL)
#define RETRY_MS (60UL * 1000UL)
#define PARIS_TZ "CET-1CEST,M3.5.0,M10.5.0/3"
