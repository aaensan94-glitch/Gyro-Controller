"""Interactive, guarded commissioning macros for the PPHB ESP32."""
import argparse
import threading
import time

import serial

BAUD = 460800
THR_MIN_US = 1000
THR_MAX_US = 1400
MAX_MOTOR_TEST_S = 10


def read_serial(ser: serial.Serial, stop: threading.Event) -> None:
    last_data_line = 0.0
    while not stop.is_set():
        try:
            line = ser.readline().decode(errors="ignore").strip()
        except serial.SerialException:
            return
        if not line:
            continue
        if line.startswith("D,"):
            now = time.monotonic()
            if now - last_data_line < 0.5:
                continue
            last_data_line = now
        print(line, flush=True)


def send(ser: serial.Serial, command: str) -> None:
    print(f"> {command}", flush=True)
    ser.write((command + "\n").encode("ascii"))


def confirm(message: str, expected: str) -> bool:
    answer = input(f"{message}\nZum Fortfahren {expected} eingeben: ")
    return answer.strip() == expected


def sensor_macro(ser: serial.Serial) -> None:
    print("\n--- IMU / Sensoren ---")
    send(ser, "x")
    time.sleep(0.15)
    send(ser, "log 0")
    send(ser, "scan")
    send(ser, "?")
    input("ESCs stromlos: Rotoren von Hand drehen und Hall-Impulse pruefen; Enter weiter: ")
    time.sleep(0.15)
    send(ser, "?")
    if confirm("Beide Gimbals waagrecht ausgerichtet, Motoren gestoppt.", "NULL"):
        send(ser, "zero")
        time.sleep(0.15)
        send(ser, "?")
    if confirm("BNO055 angeschlossen? Wippe ist mechanisch gesichert.", "IMU"):
        send(ser, "log 1")
        input("Wippe 10 Sekunden langsam kippen, Roll und Rollrate im Log prüfen; Enter beendet: ")
        send(ser, "log 0")
        send(ser, "?")


def servo_macro(ser: serial.Serial) -> None:
    print("\n--- Servos / Gimbal (Motoren bleiben auf STOPP) ---")
    if not confirm(
        "Rotoren mechanisch gesichert und ESC-Motorleitungen abgezogen; Servo-Versorgung geprüft.",
        "SERVO",
    ):
        return
    send(ser, "x")
    time.sleep(0.15)
    send(ser, "log 1")
    send(ser, "d 0")
    time.sleep(1)
    for angle in (5, -5, 0):
        send(ser, f"d {angle}")
        time.sleep(1)
    send(ser, "x")
    time.sleep(0.15)
    send(ser, "log 0")
    print("Gimbalweg und Gegensinn visuell prüfen; bei falscher Richtung sofort Strom trennen.")


def motor_macro(ser: serial.Serial, module: int) -> None:
    label = "vorne / A1" if module == 1 else "hinten / A2"
    print(f"\n--- Motor {label} ---")
    if not confirm(
        "Schutzhaube montiert, Not-Aus geprüft und erreichbar, Prüfbereich frei.",
        "MOTOR",
    ):
        return
    try:
        throttle = int(input(f"Gas in µs ({THR_MIN_US}–{THR_MAX_US}, Startwert 1100): ") or "1100")
        duration = float(input(f"Laufzeit in Sekunden (1–{MAX_MOTOR_TEST_S}): ") or "3")
    except ValueError:
        print("Ungültige Eingabe; Motor-Makro übersprungen.")
        return
    if not THR_MIN_US <= throttle <= THR_MAX_US:
        print(f"Gas muss zwischen {THR_MIN_US} und {THR_MAX_US} liegen.")
        return
    if not 1 <= duration <= MAX_MOTOR_TEST_S:
        print(f"Laufzeit muss zwischen 1 und {MAX_MOTOR_TEST_S} Sekunden liegen.")
        return

    try:
        send(ser, "x")
        time.sleep(0.15)
        send(ser, f"mod {module}")
        send(ser, f"thr {throttle}")
        print(f"Test läuft maximal {duration:g} s. Ctrl+C sendet STOPP.")
        time.sleep(duration)
    finally:
        send(ser, "x")


def both_macro(ser: serial.Serial) -> None:
    print("\n--- Beide Motoren ---")
    if not confirm(
        "Beide Rotoren eingehaust, Not-Aus geprüft und erreichbar, alle Personen ausserhalb der Gefahrenzone.",
        "BEIDE",
    ):
        return
    try:
        throttle = int(input(f"Gas in µs ({THR_MIN_US}–{THR_MAX_US}, Startwert 1100): ") or "1100")
        duration = float(input(f"Laufzeit in Sekunden (1–{MAX_MOTOR_TEST_S}): ") or "3")
    except ValueError:
        print("Ungültige Eingabe; Makro übersprungen.")
        return
    if not THR_MIN_US <= throttle <= THR_MAX_US or not 1 <= duration <= MAX_MOTOR_TEST_S:
        print("Gas oder Laufzeit ausserhalb der erlaubten Grenzen.")
        return
    try:
        send(ser, "x")
        time.sleep(0.15)
        send(ser, "mod 12")
        send(ser, f"thr {throttle}")
        print(f"Beide Motoren laufen maximal {duration:g} s. Ctrl+C sendet STOPP.")
        time.sleep(duration)
    finally:
        send(ser, "x")


def all_macro(ser: serial.Serial) -> None:
    print("\n--- Gesamtablauf; jedes Makro verlangt eigene Sicherheitsfreigabe ---")
    sensor_macro(ser)
    servo_macro(ser)
    motor_macro(ser, 1)
    motor_macro(ser, 2)
    both_macro(ser)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", nargs="?", help="Serieller Port, z. B. COM5")
    args = parser.parse_args()
    port = args.port or input("COM-Port (z. B. COM5): ").strip()
    if not port:
        raise SystemExit("Kein COM-Port angegeben.")

    ser = serial.Serial()
    ser.port = port
    ser.baudrate = BAUD
    ser.timeout = 0.2
    ser.dtr = False
    ser.rts = False
    ser.open()

    stop_reader = threading.Event()
    reader = threading.Thread(target=read_serial, args=(ser, stop_reader), daemon=True)
    reader.start()
    try:
        time.sleep(2)
        send(ser, "x")
        send(ser, "log 0")
        while True:
            print(
                "\n1 Sensoren/IMU | 2 Servos | 3 Motor vorne | 4 Motor hinten"
                " | 5 beide Motoren | 6 kompletter Ablauf | q Ende"
            )
            choice = input("Makro: ").strip().lower()
            if choice == "q":
                break
            if choice == "1":
                sensor_macro(ser)
            elif choice == "2":
                servo_macro(ser)
            elif choice == "3":
                motor_macro(ser, 1)
            elif choice == "4":
                motor_macro(ser, 2)
            elif choice == "5":
                both_macro(ser)
            elif choice == "6":
                all_macro(ser)
            else:
                print("Bitte 1–6 oder q wählen.")
    except (KeyboardInterrupt, EOFError):
        print("\nAbbruch; sende STOPP.", flush=True)
    finally:
        try:
            send(ser, "x")
            time.sleep(0.2)
        except serial.SerialException:
            pass
        stop_reader.set()
        ser.close()
        reader.join(timeout=1)


if __name__ == "__main__":
    main()
