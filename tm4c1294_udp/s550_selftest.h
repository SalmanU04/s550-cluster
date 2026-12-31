/*
 * s550_selftest.h - Checks every CAN message using the controller's loopback
 * mode. Needs only the board and a USB cable.
 */
#ifndef S550_SELFTEST_H_
#define S550_SELFTEST_H_
#include <stdbool.h>
#include <stdint.h>
#include "s550_cluster.h"

void selftestStart(uint32_t nowMs);
bool selftestHoldSending(void);         // true: don't send right now
void selftestSent(const ClusterFrame_t *frame);
void selftestReceived(uint32_t id, const uint8_t data[8]);
void selftestService(uint32_t nowMs);   // ends the test and prints the result

#endif /* S550_SELFTEST_H_ */
