#pragma once
#include <stdint.h>
#define FP_MAGIC 0x31545046u /* bytes FPT1 */
#define FP_PMK "FunkPTT-PMK-v001" /* shared protocol PMK; per-pair LMK stays random */
enum { FP_HELLO=1,FP_OFFER=2,FP_PTT=3,FP_AUDIO=4,FP_CONFIRM=5,FP_PAIRED=6,FP_ACK=7,FP_PING=8 };
#ifdef _MSC_VER
#pragma pack(push,1)
#define FP_PACKED
#else
#define FP_PACKED __attribute__((packed))
#endif
typedef struct FP_PACKED {
 uint32_t magic;
 uint8_t version,type,flags,reserved;
 uint32_t session,sequence,sample_index;
 uint16_t samples,reserved2;
} fp_header_t;
#ifdef _MSC_VER
#pragma pack(pop)
#endif
#undef FP_PACKED
_Static_assert(sizeof(fp_header_t)==24,"wire header must be 24 bytes");
/* Little endian. Audio = header + 80 signed 16-bit PCM samples (5ms/16kHz).
 * HELLO/CONFIRM/PTT have no payload. OFFER: LMK[16], receiver MAC[6], channel[1].
 * v1 PTT.flags bit0=held; v2 operational flags: see ptt_protocol.h.
 * PING (v2, no payload) returns ACK without affecting PTT/audio.
 * STOP.sample_index=end-exclusive audio sample index.
 * session is random per press; sequence increases within each session.
 * Except HELLO/OFFER, append first 16 bytes of HMAC-SHA256(LMK, header+payload).
 * Pairing OFFER is plaintext within the physical pairing window; provision in
 * a trusted environment. Subsequent CONFIRM and all operational data encrypted.
 */
