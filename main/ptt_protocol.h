#pragma once
#include <stdint.h>
#include <stdbool.h>

/* Operational v2: bit0 held, bit1 winning button is PTT2, bit2 dual capable.
 * Raw button bits deliberately remain sender-local. Pairing always uses v1. */
static inline bool fp_ptt_flags_valid(uint8_t version,uint8_t flags) {
 if(version==1)return !(flags&~1u);
 return version==2 && !(flags&~7u) && (flags&4) && (!(flags&2) || (flags&1));
}
static inline unsigned fp_ptt_button(uint8_t version,uint8_t flags) {
 return version==2 && (flags&2)?2:1;
}
