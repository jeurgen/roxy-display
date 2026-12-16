// wifi_config.example.h – Vorlage.
// Diese Datei kopieren, die Kopie in "wifi_config.h" umbenennen und dort die WLAN-Daten eintragen.
// wifi_config.h steht in .gitignore und landet nicht im Repository.
//
// Der ESP32 kann nur 2,4 GHz. Bei einem Router/AP mit 2,4 und 5 GHz unter
// demselben Namen verbindet er sich automatisch mit dem 2,4-GHz-Teil.
// WIFI_SSID leer lassen ("") = ohne WLAN (dann nur Tasten).

#pragma once

#define WIFI_SSID     "MEIN-WLAN"
#define WIFI_PASSWORD "MEIN-PASSWORT"

// Name im Netzwerk: Webseite unter http://roxy-display.local
#define HOSTNAME      "roxy-display"
