/* Air bonus beeper: native reconstruction of Manic Miner Z80 37044..37096.
 * https://www.skoolkit.ca/disassemblies/manic_miner/asm/36904.html
 * Original four periods per point, pitch derived from the air-bar cell.
 * Inter-burst bookkeeping time is nominal, not a cycle-accurate emulator.
 * Requires cavern.h and willy_sfx.h. No BMDS dependency.
 */
#ifndef AIR_SFX_H
#define AIR_SFX_H
#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#define AB_GAP_CYCLES 3200u /* Approx. Z80 air update, score increment and 6 glyph redraw. */
#define AB_PERIODS 4u

typedef struct { uint32_t cycles[CV_AIR+1]; } ab_timeline_t;

/* Map the original clock ticks to the 28 air-bar cells (36..63).
 * air is the count before spending a point. D=0 means DJNZ wraps to 256. */
static unsigned ab_delay(unsigned air)
{
    if(air>CV_AIR)air=CV_AIR;
    unsigned cell=air?((air-1u)/64u):0u;
    unsigned d=2u*(27u-cell);
    return d?d:256u;
}
static unsigned ab_low_cycles(unsigned air){return 13u*ab_delay(air)+17u;}
static unsigned ab_high_cycles(unsigned air){return 13u*ab_delay(air)+33u;}
static unsigned ab_unit_cycles(unsigned air)
{
    return AB_PERIODS*(ab_low_cycles(air)+ab_high_cycles(air))+AB_GAP_CYCLES;
}
static void ab_init(ab_timeline_t *t)
{
    t->cycles[0]=0;
    for(unsigned a=1;a<=CV_AIR;a++)t->cycles[a]=t->cycles[a-1]+ab_unit_cycles(a);
}
/* Remaining score/air at an elapsed time. The same timeline is used for PCM. */
static unsigned ab_air_at(const ab_timeline_t *t,unsigned start,uint64_t elapsed_ms)
{
    if(start>CV_AIR)start=CV_AIR;
    uint32_t total=t->cycles[start];
    if(elapsed_ms>=((uint64_t)total*1000u+WS_CLOCK-1u)/WS_CLOCK)return 0;
    uint32_t target=total-(uint32_t)(elapsed_ms*WS_CLOCK/1000u);
    unsigned lo=0,hi=start;
    while(lo<hi){unsigned mid=(lo+hi)/2u;if(t->cycles[mid]<target)lo=mid+1u;else hi=mid;}
    return lo;
}
static uint32_t ab_offset(const ab_timeline_t *t,unsigned air,uint32_t rate)
{
    if(air>CV_AIR)air=CV_AIR;
    return (uint32_t)(((uint64_t)(t->cycles[CV_AIR]-t->cycles[air])*rate+WS_CLOCK-1u)/WS_CLOCK);
}
/* Compute the sample area occupied by the LOW portions of four 1-bit pulses.
 * High state and inter-note gap are held at the same electrical level. */
static uint64_t ab_low_area(uint64_t lo,uint64_t hi,uint64_t low,uint64_t high)
{
    uint64_t area=0,period=low+high;
    for(unsigned k=0;k<AB_PERIODS;k++){
        uint64_t begin=k*period,end=begin+low;
        uint64_t a=lo>begin?lo:begin,b=hi<end?hi:end;
        if(b>a)area+=b-a;
    }
    return area;
}
/* One immutable full-length PCM bank; every shorter bonus plays a suffix.
 * Integrate the beeper over each sample to reduce aliasing, then emulate
 * AC coupling (roughly 38 Hz high-pass) to remove the high-state DC bias.
 * All cumulative offsets are rounded once, avoiding per-note drift. */
static int16_t *ab_make(const ab_timeline_t *t,uint32_t rate,uint32_t *frames)
{
    *frames=0;
    if(rate<8000u||rate>192000u)return NULL;
    uint32_t count=ab_offset(t,0,rate);
    int16_t *pcm=calloc(count,sizeof *pcm);
    if(!pcm)return NULL;
    /* Absolute boundaries in cycles*rate allow even sub-sample pulses.
     * Add the fractional area of each burst, including a sample that straddles
     * its start; the high state and the gap have zero relative amplitude. */
    for(unsigned air=CV_AIR;air;air--){
        uint64_t begin=(uint64_t)(t->cycles[CV_AIR]-t->cycles[air])*rate;
        uint64_t low=(uint64_t)ab_low_cycles(air)*rate,high=(uint64_t)ab_high_cycles(air)*rate;
        uint32_t first=(uint32_t)(begin/WS_CLOCK);
        uint32_t last=(uint32_t)((begin+AB_PERIODS*(low+high)+WS_CLOCK-1u)/WS_CLOCK);
        if(last>count)last=count;
        for(uint32_t n=first;n<last;n++){
            uint64_t at=(uint64_t)n*WS_CLOCK;
            uint64_t lo=at>begin?at-begin:0u,hi=at+WS_CLOCK-begin;
            uint64_t area=ab_low_area(lo,hi,low,high);
            pcm[n]=(int16_t)(pcm[n]-(int32_t)((uint64_t)WS_AMPLITUDE*area/WS_CLOCK));
        }
    }
    float previous=0.0f,filtered=0.0f;
    const float alpha=(float)rate/((float)rate+240.0f);
    for(uint32_t n=0;n<count;n++){
        float input=(float)pcm[n];
        filtered=alpha*(filtered+input-previous);previous=input;
        float v=filtered;
        if(v>32767.0f)v=32767.0f;else if(v< -32768.0f)v= -32768.0f;
        pcm[n]=(int16_t)v;
    }
    *frames=count;
    return pcm;
}
#endif
