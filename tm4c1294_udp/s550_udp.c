/*
 * s550_udp.c
 */
#include "s550_udp.h"
#include "s550_config.h"
#include <string.h>

#include "driverlib/interrupt.h"
#include "utils/lwiplib.h"
#include "lwip/udp.h"

volatile uint32_t udpPackets;
volatile uint32_t udpBadPackets;

static struct udp_pcb *udpPCB;
static ip_addr_t simAddr;           // last sender
static SimData_t latest;
static volatile bool fresh;

// Runs in the Ethernet interrupt when a packet arrives
static void receiveCallback(void *arg, struct udp_pcb *pcb, struct pbuf *p,
                            ip_addr_t *addr, u16_t port) {
    if (p == NULL) return;

    if (pbuf_copy_partial(p, &latest, sizeof(latest), 0) == sizeof(latest)) {
        simAddr = *addr;
        fresh = true;
        udpPackets++;
    } else {
        udpBadPackets++;
    }
    pbuf_free(p);
}

bool udpInit(void) {
    udpPCB = udp_new();
    if (udpPCB == NULL) return false;
    if (udp_bind(udpPCB, IP_ADDR_ANY, UDP_RX_PORT) != ERR_OK) return false;
    udp_recv(udpPCB, receiveCallback, NULL);
    return true;
}

bool udpGetData(SimData_t *out) {
    bool wasDisabled = IntMasterDisable();  // no new packet while copying
    bool got = fresh;
    if (got) {
        *out = latest;
        fresh = false;
    }
    if (!wasDisabled) IntMasterEnable();
    return got;
}

void udpSendClusterState(const ClusterState_t *state) {
    struct pbuf *p;

    if (udpPCB == NULL || udpPackets == 0) return;
    p = pbuf_alloc(PBUF_TRANSPORT, sizeof(*state), PBUF_RAM);
    if (p == NULL) return;
    memcpy(p->payload, state, sizeof(*state));
    udp_sendto(udpPCB, p, &simAddr, UDP_TX_PORT);
    pbuf_free(p);
}
