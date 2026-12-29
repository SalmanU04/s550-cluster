# S550 cluster controller (EK-TM4C1294XL)

Receives speed, RPM, gear and warnings from a simulator over Ethernet (UDP) and
drives a 2015-17 Ford Mustang instrument cluster over CAN at 500 kbps.

**Status:** builds, and the message contents and timing pass the PC test in
`tools/test_cluster.c`. Not yet run on the board or with a real cluster.

## Wiring

Move jumpers **JP4 and JP5 to vertical** (CAN position). Use a 3.3 V CAN
transceiver such as the SN65HVD230.

| Board, BoosterPack 2 | Transceiver | Cluster pin |
|---|---|---|
| A2 pin 1 (3.3 V) | 3V3 | |
| D2 pin 1 (GND) | GND | 3, shared with the 12 V supply's ground |
| A2 pin 5 (PA0) | CRX | |
| A2 pin 6 (PA1) | CTX | |
| | CANH | 12 |
| | CANL | 13 |

Cluster pin 8 gets +12 V. Never connect 12 V to the board or the transceiver.

## Build

Open this folder in Code Composer Studio with TivaWare 2.2.0.295 installed.

## Try it without a cluster

1. Open the USB serial port at 115200 baud and press `t`. The board sends every
   CAN message to itself for 5 seconds and prints PASS or FAIL.
2. Give your PC the address 192.168.1.200 (netmask 255.255.255.0), connect it to
   the board with an Ethernet cable and run `python3 tools/udp_sender.py`.
   Press `p` to see the packets arrive.

Press `h` for the other keys. Network addresses are in `s550_config.h`.

## Files

| File | Job |
|---|---|
| `enet_lwip.c` | Start-up and main loop |
| `s550_cluster.c` | What each CAN message contains and how often it is sent |
| `s550_can.c` | CAN controller |
| `s550_udp.c` | Data from the simulator |
| `s550_uart.c` | Debug console |
| `s550_selftest.c` | CAN loopback test |

## Credits

Based on TI's `enet_lwip` example. CAN message layouts were checked against
[EricTurner3/s550-canbus](https://github.com/EricTurner3/s550-canbus).
