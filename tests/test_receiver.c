#include <stdio.h>
#include "../main/receiver.c"
uint32_t usb_diagnostics[8];

static void packet(uint8_t version,uint8_t flags,uint32_t id,uint32_t sequence) {
 rx_item_t item={0};item.len=40;memcpy(item.mac,pair.mac,6);
 fp_header_t h={.magic=FP_MAGIC,.version=version,.type=FP_PTT,.flags=flags,.session=id,.sequence=sequence};
 memcpy(item.data,&h,24);process(&item);
}
static void keyboard(unsigned key) {
 uint8_t modifier,keys[6];receiver_keyboard(&modifier,keys);
 assert(modifier==0 && keys[0]==key);
 for(unsigned i=1;i<6;i++)assert(!keys[i]);
}
int main(void) {
 /* Upgrade migration keeps a saved PTT1; no write required on startup. */
 uint8_t before[9]={1,1,0,104};memcpy(saved_first,before,9);has_first=true;
 receiver_init();assert(!memcmp(shortcut,before,9));assert(shortcut2[3]==105 && !has_second);
 paired=true;memset(pair.mac,3,6);
 packet(1,1,10,1);assert(receiver_ptt() && sender_buttons==1);keyboard(104);
 uint8_t config[32]={1,1,0,106};receiver_config2_set(config,32);assert(config2_result==2);
 test_time=401;receiver_tick();assert(!receiver_ptt());keyboard(0);
 receiver_config2_set(config,32);assert(config2_result==0 && saved_second[3]==106);
 packet(2,7,11,1);assert(receiver_ptt() && sender_buttons==2);keyboard(106);
 packet(2,5,11,2);keyboard(106); /* Winner cannot switch inside a session. */
 packet(2,4,11,3);receiver_tick();assert(!receiver_ptt());keyboard(0);
 packet(2,5,12,1);keyboard(104);receiver_usb_reset();keyboard(0);
 packet(2,7,13,1);keyboard(106);receiver_pair();keyboard(0);pair_until=0;
 /* A restarted receiver recovers from the next periodic control packet. */
 session=0;packet(2,7,13,2);keyboard(106);
 test_time+=401;receiver_tick();keyboard(0);
 config[10]=1;receiver_config2_set(config,32);assert(config2_result==1);
 config[10]=0;nvs_fail=true;receiver_config2_set(config,32);assert(config2_result==3);nvs_fail=false;
 packet(2,3,14,1);assert(!receiver_ptt()); /* malformed operational flags */
 packet(1,1,15,1);keyboard(104);receiver_test(5);keyboard(0);
 puts("PASS: NVS migration, legacy/dual PTT, busy/invalid writes, timeout, reset, pairing, restart recovery");
 return 0;
}
