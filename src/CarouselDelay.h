// Carousel delay (kitt44). Two units with the same pages and dwell rotate in lock-step if they booted together, so
// both show the same page at the same time. This puts the carousel position on the shared wall clock (SNTP) plus a
// per-unit delay: two units with delays D1 and D2 are always |D1-D2| seconds apart in the cycle, whenever they booted.
// Pure function, tested on the host by scripts/test_carousel_delay.py.
#pragma once
#include <stddef.h>
#include <stdint.h>

// dwellSec[0..n) = dwell of each page that qualifies right now, in carousel order. Writes the slot index and the
// milliseconds already spent in it for the cycle position (epochSec + delaySec) mod (sum of dwells).
// Returns false (outputs untouched) when there is nothing to position (no pages, or a zero-length cycle):
// the caller then keeps its own timer.
static inline bool carouselPos(uint32_t epochSec, uint32_t delaySec, const uint32_t* dwellSec, size_t n,
                               size_t* idx, uint32_t* msInto) {
  uint32_t cycle = 0;
  for (size_t i = 0; i < n; i++) cycle += dwellSec[i];
  if (n == 0 || cycle == 0) return false;
  uint32_t pos = (uint32_t)(((uint64_t)epochSec + delaySec) % cycle);
  for (size_t i = 0; i < n; i++) {
    if (pos < dwellSec[i]) { *idx = i; *msInto = pos * 1000UL; return true; }
    pos -= dwellSec[i];
  }
  return false;   // unreachable: pos < cycle
}
