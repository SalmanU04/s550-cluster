"""Send test data to the board: a speed and RPM sweep, 50 times a second.

    python3 udp_sender.py [board address]
"""
import math
import socket
import struct
import sys
import time

BOARD = sys.argv[1] if len(sys.argv) > 1 else "192.168.1.50"
PORT = 1234
DRIVE = 3


def packet(mph, rpm, gear=DRIVE, warnings=0, ignition=1):
    """Same layout as SimData_t in s550_udp.h"""
    return struct.pack("<HHBBBB", round(mph * 10), round(rpm), gear, warnings, ignition, 0)


if __name__ == "__main__":
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    print(f"Sending to {BOARD}:{PORT}, Ctrl+C to stop")
    start = time.time()
    try:
        while True:
            level = (1 - math.cos((time.time() - start) * 2 * math.pi / 10)) / 2
            sock.sendto(packet(120 * level, 800 + 6000 * level), (BOARD, PORT))
            time.sleep(0.02)
    except KeyboardInterrupt:
        pass
