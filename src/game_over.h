/* Native Game Over sequence, inspired by Z80 routine 35140 (0x8944).
 * Boot (0xBAE0) and plinth (0xB6E0) bitmap data: Manic Miner / Bug-Byte.
 * Reference: https://skoolkid.github.io/manicminer/dec/asm/35140.html
 * Requires title_data.h, cavern.h, cavern_draw.h and willy_sfx.h.
 */
#ifndef GAME_OVER_H
#define GAME_OVER_H
#define GO_SFX (CV_SFX_DEATH + 1)
#define GO_STEPS 49u
#ifndef GO_HOLD_MS
#define GO_HOLD_MS 5000u
#endif
/* Set to 0 for a black background and fixed message color (no flashing). */
#ifndef GO_COLOR_CYCLE
#define GO_COLOR_CYCLE 1
#endif
static const uint16_t go_boot[16] = {
    0x2ac0,0x3540,0x3fc0,0x0900,0x0900,0x1f80,0x1080,0x1080,
    0x1180,0x2240,0x20b8,0x5924,0x4442,0x4402,0x4402,0xffff
};
static const uint16_t go_plinth[16] = {
    0xffff,0x724e,0x8a51,0xaa55,0x4a52,0x1248,0x2244,0x2a54,
    0x2a54,0x2a54,0x2a54,0x2a54,0x2a54,0x2a54,0x2a54,0x2a54
};
static unsigned go_delay(unsigned step) { return 255u-4u*step; }
static uint64_t go_cycles(unsigned steps)
{
    uint64_t sum=0;
    for(unsigned i=0;i<steps;i++)sum+=64u*ws_half_cycles(go_delay(i));
    return sum;
}
static uint32_t go_descent_ms(void)
{
    return (uint32_t)((go_cycles(GO_STEPS)*1000u+WS_CLOCK-1u)/WS_CLOCK);
}
static unsigned go_step_at(uint64_t ms)
{
    if(ms>=go_descent_ms())return GO_STEPS-1u;
    const uint64_t ticks=ms*WS_CLOCK/1000u;
    uint64_t end=0;
    for(unsigned i=0;i<GO_STEPS;i++){
        end+=64u*ws_half_cycles(go_delay(i));
        if(ticks<end)return i;
    }
    return GO_STEPS-1u;
}
/* One continuous PCM voice. The same Z80 delays drive the graphics timeline. */
static int16_t *go_make_sound(uint32_t rate,uint32_t *frames)
{
    *frames=0;
    if(rate<8000u||rate>192000u)return NULL;
    uint32_t count=0;
    for(unsigned i=0;i<GO_STEPS;i++)count+=ws_frames(go_delay(i),64,rate);
    int16_t *pcm=malloc((size_t)count*sizeof *pcm);
    if(!pcm)return NULL;
    uint32_t pos=0;
    for(unsigned i=0;i<GO_STEPS;i++){
        unsigned d=go_delay(i);
        ws_render(pcm+pos,d,64,rate);
        pos+=ws_frames(d,64,rate);
    }
    *frames=count;
    return pcm;
}
static void go_render(const cavern_t *c,uint64_t elapsed)
{
    /* Preserve the port's lower HUD; replace only the 256x128 playfield. */
    cv_render(c);
    const bool landed=elapsed>=go_descent_ms();
    const unsigned step=go_step_at(elapsed);
    const uint16_t white=cv_color(7,true);
    const uint16_t paper=cv_color(GO_COLOR_CYCLE?(step&3u):0u,true);
    cv_fill(0,0,256,128,paper);
    cv_sprite(120,96,cv_willy_raw[2],white,false,0);
    cv_sprite(120,112,go_plinth,white,false,0);
    /* Overwrite, not alpha-blend: the boot erases Willy at contact, and
     * preceding rows remain to form the long trouser leg. Rebuild all steps
     * so rendering is correct even when a 50 Hz frame skips a cue. */
    for(unsigned i=0;i<=step;i++){
        cv_fill(120,(int)i*2,16,16,paper);
        cv_sprite(120,(int)i*2,go_boot,white,false,0);
    }
    if(landed){
        const unsigned phase=(unsigned)((elapsed-go_descent_ms())/80u);
        const char message[]="GAMEOVER";
        for(unsigned i=0;i<8;i++){
            char ch[2]={message[i],0};
            uint16_t ink=cv_color(GO_COLOR_CYCLE?((phase+i)&7u):7u,true);
            cv_text((i<4?80:144)+(int)(i&3u)*8,48,ch,ink);
        }
    }
}
#endif
