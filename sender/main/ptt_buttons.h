#pragma once
#include <stdint.h>
#include <stdbool.h>

/* Per-button debounce; the winner stays latched until BOTH buttons are up. */
typedef struct {
 uint8_t raw,stable,winner;
 int64_t changed[2];
} ptt_buttons_t;
static inline void ptt_buttons_tick(ptt_buttons_t *p,uint8_t raw,int64_t now) {
 for(unsigned i=0;i<2;i++) {
   uint8_t bit=1u<<i;
   if((raw^p->raw)&bit) {p->raw^=bit;p->changed[i]=now;}
   if(now-p->changed[i]>=15) {
     if(raw&bit)p->stable|=bit;else p->stable&=~bit;
   }
 }
 if(!p->stable)p->winner=0;
 else if(!p->winner)p->winner=(p->stable&1)?1:2;
}
