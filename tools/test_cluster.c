/*
 * Checks the message contents and timing on a PC, no board needed:
 *   cc -Wall -Itm4c1294_udp tools/test_cluster.c tm4c1294_udp/s550_cluster.c -o /tmp/test_cluster && /tmp/test_cluster
 */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "s550_cluster.h"

static ClusterFrame_t last[CLUSTER_SLOTS];
static int count[CLUSTER_SLOTS];
static int maxBurst;

static void run(uint32_t from, uint32_t length, ClusterInput_t in) {
    memset(count, 0, sizeof(count));
    maxBurst = 0;
    for (uint32_t t = 0; t < length; t++) {
        ClusterFrame_t f;
        int burst = 0;
        while (clusterNextFrame(from + t, &in, &f)) {
            last[f.slot] = f;
            count[f.slot]++;
            burst++;
            assert(burst <= CLUSTER_SLOTS);
        }
        if (burst > maxBurst) maxBurst = burst;
    }
}

static int slotOf(uint16_t id) {
    for (int i = 0; i < CLUSTER_SLOTS; i++) if (clusterSlotID(i) == id) return i;
    assert(!"ID not sent");
    return -1;
}
static const uint8_t *data(uint16_t id) { return last[slotOf(id)].data; }

int main(void) {
    ClusterInput_t in = { 650, 5000, GEAR_D, 0, 0, true };

    // IDs are unique and fit in 11 bits
    for (int i = 0; i < CLUSTER_SLOTS; i++) {
        assert(clusterSlotID(i) > 0 && clusterSlotID(i) <= 0x7FF);
        for (int j = 0; j < i; j++) assert(clusterSlotID(i) != clusterSlotID(j));
    }

    // Start-up: key off first, then on. Also crosses the counter wrap-around.
    uint32_t t0 = 0xFFFFFC00u;
    clusterInit(t0);
    run(t0, 1400, in);
    assert(data(0x3B3)[0] == 0x10);
    run(t0 + 1400, 1000, in);
    assert(data(0x3B3)[0] == 0x40);

    // Rates over 10 s
    run(t0 + 2400, 10000, in);
    assert(count[slotOf(0x204)] == 1000);
    assert(count[slotOf(0x202)] == 500);
    assert(count[slotOf(0x3B3)] == 25);
    assert(count[slotOf(0x581)] == 10);
    int total = 0;
    for (int i = 0; i < CLUSTER_SLOTS; i++) total += count[i];
    // 135 bits is the longest an 8-byte standard frame can get, plus the gap
    printf("%d frames/s, bus load at most %.1f%%, most in one ms: %d\n",
           total / 10, total / 10 * 135 / 5000.0, maxBurst);

    // Contents
    assert(((data(0x202)[6] << 8) | data(0x202)[7]) == 65 * 175);
    assert((data(0x202)[4] & 0xF0) == 0x60);
    assert(((data(0x204)[3] << 8) | data(0x204)[4]) == 2500);
    assert(data(0x171)[1] == 0x60);
    assert(data(0x421)[0] == 0 && data(0x416)[6] == 0 && data(0x081)[1] == 0);

    // Extremes are limited, not wrapped
    in = (ClusterInput_t){ 0xFFFF, 0xFFFF, 200, WARN_CHECK_ENGINE | WARN_ABS, BTN_OK, true };
    run(t0 + 12400, 1000, in);
    assert(data(0x202)[6] == 0xFF && data(0x202)[7] == 0xFF);
    assert(((data(0x204)[3] << 8) | data(0x204)[4]) == 4000);
    assert(data(0x421)[0] == 0x04 && data(0x416)[6] == 0x40);
    assert(data(0x081)[0] == 0 && data(0x081)[1] == BTN_OK);

    // Ignition off, and the delay when it comes back
    in.ignition = false;
    run(t0 + 13400, 500, in);
    assert(data(0x3B3)[0] == 0x10);
    in.ignition = true;
    run(t0 + 13900, 1300, in);
    assert(data(0x3B3)[0] == 0x10);
    run(t0 + 15200, 800, in);
    assert(data(0x3B3)[0] == 0x40);

    // A long stall doesn't cause a burst: at most one frame per ID
    run(t0 + 60000, 1, in);
    assert(maxBurst == CLUSTER_SLOTS);

    // Demo stays in range
    for (uint32_t t = 0; t < 20000; t++) {
        clusterDemo(t, &in);
        assert(in.speed <= 600 && in.rpm >= 800 && in.rpm <= 3000);
    }
    puts("All checks passed");
    return 0;
}
