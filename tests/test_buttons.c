#include <assert.h>
#include <stdio.h>
#include "../sender/main/ptt_buttons.h"
#include "../main/ptt_protocol.h"

int main(void) {
 ptt_buttons_t p={0};
 ptt_buttons_tick(&p,2,1);ptt_buttons_tick(&p,2,15);assert(p.stable==0);
 ptt_buttons_tick(&p,2,16);assert(p.winner==2 && p.stable==2);
 ptt_buttons_tick(&p,3,20);ptt_buttons_tick(&p,3,35);assert(p.winner==2 && p.stable==3);
 ptt_buttons_tick(&p,1,40);ptt_buttons_tick(&p,1,55);assert(p.winner==2 && p.stable==1);
 ptt_buttons_tick(&p,0,60);ptt_buttons_tick(&p,0,75);assert(!p.winner && !p.stable);
 ptt_buttons_tick(&p,3,80);ptt_buttons_tick(&p,3,95);assert(p.winner==1 && p.stable==3);
 ptt_buttons_tick(&p,0,100);ptt_buttons_tick(&p,0,115);
 ptt_buttons_tick(&p,1,120);ptt_buttons_tick(&p,0,125);ptt_buttons_tick(&p,0,140);assert(!p.stable);
 /* Independent debounce: activity on PTT1 cannot delay PTT2. */
 ptt_buttons_tick(&p,2,150);ptt_buttons_tick(&p,3,160);ptt_buttons_tick(&p,2,165);
 assert(p.stable==2 && p.winner==2);
 for(unsigned version=0;version<4;version++)for(unsigned flags=0;flags<256;flags++) {
   bool expected=(version==1 && flags<=1) || (version==2 && (flags==4 || flags==5 || flags==7));
   assert(fp_ptt_flags_valid(version,flags)==expected);
 }
 assert(fp_ptt_button(1,1)==1 && fp_ptt_button(2,7)==2);
 puts("PASS: debounce, first-button latch, overlap/release, simultaneous tie, protocol flags");
 return 0;
}
