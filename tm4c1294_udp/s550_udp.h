/*
 * s550_uart.h
 *
 *  Author: salmanumar
 */

#ifndef S550_UDP_H
#define S550_UDP_H_

#include <stdint.h>
#include <stdbool.h>

#include "third_party/lwip-1.4.1/src/include/lwip/udp.h"
#include "third_party/lwip-1.4.1/src/include/lwip/pbuf.h"
#include "third_party/lwip-1.4.1/src/include/ipv4/lwip/ip_addr.h"

// Data Rec from Simulator
typedef struct {
    uint16_t speed;      // mph * 10 (e.g. 650 = 65.0 mph)
    uint16_t rpm;        // actual RPM
    uint8_t  gear;       // 0=P, 1=R, 2=N, 3=D, 4=S
    uint8_t  warnings;   // bitmask: bit0=checkEngine, bit1=abs, etc.
    uint8_t  ignition;   // 0=off, 1=on
    uint8_t  reserved;   // padding to align to even bytes
} SimData_t;


// Data send to Simulator, can add more
typedef struct {
    uint8_t  ignitionBtn; // start button pressed
} ClusterState_t;

extern SimData_t simData;
extern ClusterState_t clusterState;
extern volatile bool udpDataReady;
extern struct udp_pcb *udpPCB;


void udpInit(void);
void udpSendClusterState(void);
void udpReceiveCallback(void *arg, struct udp_pcb *pcb, struct pbuf *p, ip_addr_t *addr, u16_t port);

#endif /* S550_UDP_H_ */
