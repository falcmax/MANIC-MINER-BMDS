/* Native reconstruction of Z80 0x903E..0x9090, no ULA contention.
 * Sprite at B2E0, and celebratory beeper loop at 36983. */
#ifndef MM_FINALE_H
#define MM_FINALE_H
#include <stdint.h>
#include <stdlib.h>
#include "willy_sfx.h"
#define FINAL_SFX (GO_SFX+1)
#define EXIT_FLASH_MS 320u
#define FINAL_FLASH_MS (CV_FLASH_EFFECTS ? EXIT_FLASH_MS : 0u)

/* Z80 B=(C+3D)&255, DJNZ with B=0 means 256 iterations.
 * Nominal 13B+57 cycles including loop overhead (terminal branch differs). */
static unsigned final_half(unsigned d,unsigned c){unsigned b=(c+3*d)&255u;return 13u*(b?b:256u)+57u;}
static uint64_t final_cycles(void){uint64_t total=0;for(unsigned d=50;d;--d)for(unsigned i=0;i<256;i++)total+=final_half(d,(0u-i)&255u);return total;}
static unsigned final_ms(void){static unsigned ms;if(!ms)ms=(unsigned)((final_cycles()*1000u+WS_CLOCK-1u)/WS_CLOCK);return ms;}
static int16_t *final_make_sound(uint32_t rate,uint32_t *frames){
    *frames=0;if(rate<8000||rate>192000)return NULL;
    uint64_t total=final_cycles();uint32_t n=(uint32_t)((total*rate+WS_CLOCK-1u)/WS_CLOCK);
    int16_t *p=calloc(n,sizeof *p);if(!p)return NULL;
    uint64_t t=0;unsigned polarity=0;
    for(unsigned d=50;d;--d)for(unsigned i=0;i<256;i++){
        uint32_t a=(uint32_t)(t*rate/WS_CLOCK);t+=final_half(d,(0u-i)&255u);
        uint32_t b=(uint32_t)(t*rate/WS_CLOCK);
        for(uint32_t j=a;j<b&&j<n;j++)p[j]=polarity?WS_AMPLITUDE:-WS_AMPLITUDE;
        polarity^=1u;
    }
    *frames=n;return p;
}
#endif
