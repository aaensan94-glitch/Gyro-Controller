// actuators.h – Regler (ESC) und Servos über PWM 50 Hz
#pragma once

void actInit();                       // PWM starten, alles in sichere Stellung
void escWriteUs(int i, float us);     // i = 0 vorne, 1 hinten; 1000 = Stopp
void servoWriteDeg(int i, float deg); // Gimbalwinkel in Grad, auf ±DELTA_MAX begrenzt
void actSafe();                       // Regler aus, Servos Mitte
