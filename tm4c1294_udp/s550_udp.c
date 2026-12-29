
#include "s550_udp.h"
#include "utils/uartstdio.h"
#include <string.h>
#include "third_party/lwip-1.4.1/src/include/lwip/udp.h"
#include "third_party/lwip-1.4.1/src/include/lwip/pbuf.h"
#include "third_party/lwip-1.4.1/src/include/ipv4/lwip/ip_addr.h"

//IP and port - Static values TODO: Get correct values
#define SIM_IP_A    192
#define SIM_IP_B    168
#define SIM_IP_C    1
#define SIM_IP_D    200

#define SIM_TX_PORT 5678   // port we SEND to
#define SIM_RX_PORT 1234   // port we LISTEN on

SimData_t simData = {0};            // Simulator Data Recv
ClusterState_t clusterState = {0};  // Data from Cluster to send (should just be start but can add more later)
volatile bool udpDataReady = false;     // Check if Data Recv
struct udp_pcb *udpPCB = NULL;

// Init UDP
void udpInit(void) {
    udpPCB = udp_new();
    if (udpPCB == NULL) {
        UARTprintf("UDP: failed to create PCB\n");  // Won't work cuz UART is failing
        return;
    }
    udp_bind(udpPCB, IP_ADDR_ANY, SIM_RX_PORT);
    udp_recv(udpPCB, udpReceiveCallback, NULL);
    UARTprintf("UDP: listening on port %d\n", SIM_RX_PORT);
}

// Should fire automatically when a packet arrives
void udpReceiveCallback(void *arg, struct udp_pcb *pcb, struct pbuf *p, ip_addr_t *addr, u16_t port) {
    if (p == NULL) return;

    if (p->len >= sizeof(SimData_t)) {
        memcpy(&simData, p->payload, sizeof(SimData_t));
        udpDataReady = true;
        UARTprintf("UDP RX: speed=%d rpm=%d gear=%d\n",
                   simData.speed, simData.rpm, simData.gear);
    } else {
        UARTprintf("UDP RX: packet too small (%d bytes)\n", p->len);
    }

    pbuf_free(p);
}

// Sending func
void udpSendClusterState(void) {
    if (udpPCB == NULL) return;
    struct pbuf *p = pbuf_alloc(PBUF_TRANSPORT, sizeof(ClusterState_t), PBUF_RAM);
    if (p == NULL) return;
    memcpy(p->payload, &clusterState, sizeof(ClusterState_t));
    ip_addr_t destIP;
    IP4_ADDR(&destIP, SIM_IP_A, SIM_IP_B, SIM_IP_C, SIM_IP_D);
    udp_sendto(udpPCB, p, &destIP, SIM_TX_PORT);

    pbuf_free(p);
}

