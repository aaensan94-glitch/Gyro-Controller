"""PPHB – Laptop-Seite: Befehle an den ESP32 schicken und Messdaten als CSV speichern.

Installieren:  pip install pyserial
Starten:       python pphb_log.py COM5           (Windows)
               python pphb_log.py /dev/ttyUSB0   (Linux, macOS: /dev/cu.usbserial-…)
Dann Befehle eintippen, z. B.  thr 1150  ·  rpm 2000  ·  ramp 20 1  ·  x
Ctrl+C beendet und schickt vorher «x» (Stopp).
"""
import datetime
import sys
import threading
import time

import serial

BAUD = 460800


def reader(ser: serial.Serial, out) -> None:
    """Liest Zeilen vom ESP32: D,... kommt in die CSV, alles andere auf den Bildschirm."""
    while True:
        line = ser.readline().decode(errors="ignore").strip()
        if not line:
            continue
        if line.startswith("D,"):
            out.write(line[2:] + "\n")
        else:
            print(line)


def main() -> None:
    port = sys.argv[1] if len(sys.argv) > 1 else "COM5"
    ser = serial.Serial()
    ser.port, ser.baudrate, ser.timeout = port, BAUD, 0.2
    ser.dtr = False                           # sonst startet der ESP32 beim Öffnen neu
    ser.rts = False
    ser.open()

    name = datetime.datetime.now().strftime("messung_%Y%m%d_%H%M%S.csv")
    with open(name, "w", buffering=1, encoding="utf-8") as out:
        out.write("t_ms,mode,rpm_set,rpm1,rpm2,thr1,thr2,d_set,d1,d2,F_N,T_meas,T_exp,"
                  "roll,roll_rate,yaw_rate,ubat\n")
        threading.Thread(target=reader, args=(ser, out), daemon=True).start()
        print(f"Messdaten gehen nach {name}. «x» = Stopp, Ctrl+C = Ende.")
        try:
            while True:
                ser.write((input("> ").strip() + "\n").encode())
        except (KeyboardInterrupt, EOFError):
            ser.write(b"x\n")
            time.sleep(0.3)
            print("\nGestoppt und gespeichert.")


if __name__ == "__main__":
    main()
