#!/usr/bin/env python3
"""Synk nøyaktig tid til en TamaPoke-klokke over USB-serial (rett etter flashing).

  python3 tools/sync_time.py              # finner porten selv
  python3 tools/sync_time.py -p /dev/ttyACM0

Sender "TIME <unix-epoch>" (UTC). Klokka viser norsk tid fordi tidssonen
Europe/Oslo (CET-1CEST,M3.5.0,M10.5.0/3) er standard i firmwaren. Skriver så ut
klokkas svar på "TIME" (rtc, lokal tid, tidssone) så du kan kontrollere.
"""
import argparse
import glob
import sys
import time

import serial


def find_port():
    for pat in ("/dev/ttyACM*", "/dev/cu.usbmodem*", "/dev/ttyUSB*", "COM*"):
        hits = sorted(glob.glob(pat))
        if hits:
            return hits[0]
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-p", "--port", default=None)
    a = ap.parse_args()
    port = a.port or find_port()
    if not port:
        sys.exit("Fant ingen serieport. Bruk -p.")
    with serial.Serial(port, 115200, timeout=1) as s:
        time.sleep(0.5)
        s.reset_input_buffer()
        # vent til et helt sekund slik at tiden blir så nøyaktig som mulig
        time.sleep(1 - (time.time() % 1))
        s.write(("TIME %d\n" % int(time.time())).encode())
        time.sleep(0.6)
        s.write(b"TIME\n")
        end = time.time() + 3
        while time.time() < end:
            line = s.readline().decode(errors="replace").strip()
            if line:
                print(line)
                if line.startswith("rtc=") and "local=" in line:
                    break
    print("Ferdig:", port)


if __name__ == "__main__":
    main()
