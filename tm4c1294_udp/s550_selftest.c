/*
 * s550_selftest.c
 */
#include "s550_selftest.h"
#include "s550_can.h"
#include <string.h>
#include "utils/uartstdio.h"

#define TEST_MS     5000
#define SETTLE_MS   20      // time for frames still in the controller to come back

typedef struct {
    uint16_t sent, received, wrong;
    uint8_t  last[8];
} Result_t;

static Result_t results[CLUSTER_SLOTS];
static enum { IDLE, FLUSHING, RUNNING, SETTLING, REPORTING } state;
static uint32_t startedAt;
static uint32_t reportSlot, failures;

void selftestStart(uint32_t nowMs) {
    if (state != IDLE) return;
    memset(results, 0, sizeof(results));
    startedAt = nowMs;
    failures = 0;
    reportSlot = 0;
    canSetLoopback(true);
    state = FLUSHING;           // old unsent frames would spoil the counts
    UARTprintf("Self-test: 5 s in loopback...\n");
}

bool selftestHoldSending(void) {
    return state == FLUSHING || state == SETTLING;
}

void selftestSent(const ClusterFrame_t *frame) {
    if (state != RUNNING) return;
    results[frame->slot].sent++;
    memcpy(results[frame->slot].last, frame->data, 8);
}

void selftestReceived(uint32_t id, const uint8_t data[8]) {
    uint32_t i;
    if (state != RUNNING && state != SETTLING) return;
    for (i = 0; i < CLUSTER_SLOTS; i++) {
        if (clusterSlotID(i) != id) continue;
        results[i].received++;
        if (memcmp(results[i].last, data, 8) != 0) results[i].wrong++;
        return;
    }
}

void selftestService(uint32_t nowMs) {
    if (state == FLUSHING && nowMs - startedAt >= SETTLE_MS) {
        startedAt = nowMs;
        state = RUNNING;
    } else if (state == RUNNING && nowMs - startedAt >= TEST_MS) {
        state = SETTLING;
    } else if (state == SETTLING && nowMs - startedAt >= TEST_MS + SETTLE_MS) {
        canSetLoopback(false);
        state = REPORTING;
    } else if (state == REPORTING && UARTTxBytesFree() > 128) {
        // One line per call so the output buffer never overflows
        if (reportSlot < CLUSTER_SLOTS) {
            Result_t *r = &results[reportSlot];
            bool ok = r->sent > 0 && r->received == r->sent && r->wrong == 0;
            if (!ok) failures++;
            UARTprintf("  0x%03x sent %d received %d wrong %d %s\n",
                       clusterSlotID(reportSlot), r->sent, r->received,
                       r->wrong, ok ? "ok" : "FAIL");
            reportSlot++;
        } else {
            if (failures) UARTprintf("Self-test: FAIL (%d IDs)\n", failures);
            else UARTprintf("Self-test: PASS\n");
            state = IDLE;
        }
    }
}
