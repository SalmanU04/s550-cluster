/*
 * s550_config.h - Settings you may need to change for your setup.
 */
#ifndef S550_CONFIG_H_
#define S550_CONFIG_H_

// Board address. The PC must be on the same network, e.g. 192.168.1.200 with
// netmask 255.255.255.0 when it is plugged straight into the board.
#define BOARD_IP        ((192UL << 24) | (168UL << 16) | (1UL << 8) | 50UL)
#define BOARD_NETMASK   ((255UL << 24) | (255UL << 16) | (255UL << 8) | 0UL)
#define BOARD_GATEWAY   ((192UL << 24) | (168UL << 16) | (1UL << 8) | 1UL)

#define UDP_RX_PORT     1234    // simulator -> board
#define UDP_TX_PORT     5678    // board -> simulator
#define UDP_TIMEOUT_MS  1000    // gauges drop to zero after this long without data

#define CAN_BITRATE     500000
#define CONSOLE_BAUD    115200

#endif /* S550_CONFIG_H_ */
