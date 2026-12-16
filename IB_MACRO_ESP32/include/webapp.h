// webapp.h – App im Browser: der ESP32 spannt ein eigenes WLAN auf und zeigt unter http://192.168.4.1 eine Bedienseite.
// Die App schickt dieselben Befehle wie der Serielle Monitor. Der Not-Aus bleibt Hardware.
#pragma once
#include <Arduino.h>

using AppCmdFn    = void (*)(const String &line, Print &out);  // führt einen Befehl aus, Antwort nach out
using AppStatusFn = void (*)(String &json);                    // aktueller Stand als JSON

void appBegin(AppCmdFn cmd, AppStatusFn status);
void appLoop();                 // in loop() aufrufen
uint32_t appLastSeenMs();       // Zeitpunkt der letzten Anfrage der App (millis)
