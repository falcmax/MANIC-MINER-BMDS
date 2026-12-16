/* Death effect: ZX attribute loop 35080..35137, SkoolKit Manic Miner.
 * Original pitches; intentionally stretched for a 50 Hz display.
 * Shared audio and visual timeline, independent of the physics divider. */
#ifndef DEATH_ANIM_H
#define DEATH_ANIM_H
#include "willy_sfx.h"
#define DEATH_SLOWDOWN 5u
#define DEATH_FRAME_MS 20u
#define DEATH_MIN_MS 40u
static unsigned death_phase_ms(unsigned color)
{
    const unsigned d=63u-8u*color, toggles=8u+32u*color;
    const uint64_t cycles=(uint64_t)ws_half_cycles(d)*toggles*DEATH_SLOWDOWN;
    const unsigned ticks=(unsigned)((cycles*1000u+WS_CLOCK*DEATH_FRAME_MS-1u)/(WS_CLOCK*DEATH_FRAME_MS));
    const unsigned ms=ticks*DEATH_FRAME_MS;
    return ms<DEATH_MIN_MS?DEATH_MIN_MS:ms;
}
static unsigned death_duration_ms(void)
{
    unsigned ms=0; for(unsigned e=0;e<8;e++)ms+=death_phase_ms(e); return ms;
}
static unsigned death_color_at(uint64_t ms)
{
    for(int e=7;e>=0;e--){unsigned t=death_phase_ms((unsigned)e);if(ms<t)return (unsigned)e;ms-=t;}return 0;
}
/* Preserve each pitch, extending the square-wave train to the common phase
 * boundary. Area-average samples, padding the last partial half-wave. */
static int16_t *death_make_sound(uint32_t rate,uint32_t *frames)
{
    *frames=0;
    if(rate<8000u||rate>192000u)return NULL;
    const uint32_t count=(uint32_t)((uint64_t)death_duration_ms()*rate/1000u);
    int16_t *pcm=calloc(count,sizeof *pcm); if(!pcm)return NULL;
    unsigned ms=0;
    for(int e=7;e>=0;e--){
        uint32_t begin=(uint32_t)((uint64_t)ms*rate/1000u);
        ms+=death_phase_ms((unsigned)e);
        uint32_t end=(uint32_t)((uint64_t)ms*rate/1000u);
        unsigned d=63u-8u*(unsigned)e;
        uint64_t half=(uint64_t)ws_half_cycles(d)*rate;
        unsigned toggles=(unsigned)((uint64_t)(end-begin)*WS_CLOCK/half)&~1u;
        if(toggles)ws_render(pcm+begin,d,toggles,rate);
    }
    *frames=count;return pcm;
}
#endif
