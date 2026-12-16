/* Native PCM reconstruction of the ZX Spectrum 1-bit beeper.
 * Reference: SkoolKit Manic Miner routines 35515, 35673, 35080.
 * Nominal Z80 3.5 MHz, no ULA contention or analog speaker emulation.
 * No BMDS dependency here: the PCM generator can be tested on a PC.
 */
#ifndef WILLY_SFX_H
#define WILLY_SFX_H
#include <stdint.h>
#include <stdlib.h>
#include "cavern.h"
#define WS_CLOCK 3500000u
#define WS_AMPLITUDE 12000

/* OUT/XOR/LD B/DJNZ/DEC/JR: nominal cycles per half-wave.
 * Ignore the 5-cycle difference on the last JR, and inter-note overhead. */
static unsigned ws_half_cycles(unsigned d) { return 13u*d+33u; }
static uint32_t ws_frames(unsigned d,unsigned toggles,uint32_t rate)
{
    uint64_t ticks=(uint64_t)ws_half_cycles(d)*toggles*rate;
    return (uint32_t)((ticks+WS_CLOCK-1u)/WS_CLOCK);
}
/* Area-average the 1-bit signal across each PCM sampling interval. This
 * reduces aliasing vs. sampling the square wave at a single instant.
 * A partial final sample is padded with silence. */
static void ws_render(int16_t *out,unsigned d,unsigned toggles,uint32_t rate)
{
    const uint64_t half=(uint64_t)ws_half_cycles(d)*rate;
    const uint64_t end=half*toggles;
    const uint32_t count=ws_frames(d,toggles,rate);
    for(uint32_t i=0;i<count;++i){
        uint64_t t=(uint64_t)i*WS_CLOCK;
        uint64_t limit=t+WS_CLOCK;
        if(limit>end)limit=end;
        int64_t area=0;
        while(t<limit){
            uint64_t k=t/half;
            uint64_t next=(k+1u)*half;
            if(next>limit)next=limit;
            int64_t width=(int64_t)(next-t);
            area+=(k&1u)?-width:width;
            t=next;
        }
        out[i]=(int16_t)(area*WS_AMPLITUDE/WS_CLOCK);
    }
}
/* Caller owns the malloc'd, mono PCM16 array. Build once at the actual
 * hardware sample rate, then keep the buffer alive while playing. */
static int16_t *ws_make(unsigned cue,uint32_t rate,uint32_t *frames)
{
    *frames=0;
    if(rate<8000u||rate>192000u||cue==0||cue>CV_SFX_DEATH)return NULL;
    uint32_t count=0;
    if(cue==CV_SFX_DEATH){
        for(int e=7;e>=0;--e) count+=ws_frames(63u-8u*(unsigned)e,8u+32u*(unsigned)e,rate);
    }else count=ws_frames(8u*cue,32u,rate);
    int16_t *pcm=malloc((size_t)count*sizeof *pcm);
    if(!pcm)return NULL;
    if(cue==CV_SFX_DEATH){
        uint32_t offset=0;
        for(int e=7;e>=0;--e){
            unsigned d=63u-8u*(unsigned)e,n=8u+32u*(unsigned)e;
            ws_render(pcm+offset,d,n,rate);
            offset+=ws_frames(d,n,rate);
        }
    }else ws_render(pcm,8u*cue,32u,rate);
    *frames=count;
    return pcm;
}
#endif
