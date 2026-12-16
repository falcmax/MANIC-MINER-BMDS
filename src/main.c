/* Manic Miner - BMDS - V1.0.0: release.
 * Retains the user's existing title.png and intro.flac on the SD card.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <bmds/game.h>
#include "title_data.h"
#include "cavern.h"
#include "cavern_draw.h"
#include "verify.h"
#include "willy_sfx.h"
#include "game_over.h"
#include "air_sfx.h"
#include "death_anim.h"
#include "finale.h"

#define GAME_WIDTH 512
#define GAME_HEIGHT 384
#define GAME_HZ 50
#define ASSET_DIR "/sd0/p0/manic_miner/assets/"
#define TITLE_PATH ASSET_DIR "title.png"
#define MUSIC_PATH ASSET_DIR "intro.flac"

#define SYNC_PATH  ASSET_DIR "title_sync.cfg"
#define INTRO_VOLUME 0.80f
#define GAME_VOLUME  0.20f
#define SFX_VOLUME 0.65f
#define AIR_SFX_VOLUME SFX_VOLUME
#include "settings.h"
#ifndef RECORD_A
#define RECORD_A ASSET_DIR "highscore.txt"
#define RECORD_B ASSET_DIR "highscore.bak"
#endif
#define CONFIG_PATH ASSET_DIR "audio.cfg"
#define KEY_F1 0x0007003au
#define KEY_H 0x0007000bu
#define KEY_J 0x0007000du
#define KEY_K 0x0007000eu
#define KEY_L 0x0007000fu
#define KEY_PAUSE_BREAK 0x00070048u
#define KEY_ENTER  0x00070028u
#define KEY_ESCAPE 0x00070029u
#define KEY_SPACE  0x0007002cu
#define KEY_M      0x00070010u
#define FONT BMDS_GAME_FONT_DEFAULT
#define PIANO_Y 120
#define WILLY_X 232
#define WILLY_Y 72
#define SCROLL_Y 152
#define SCROLL_STEP_MS 100
#define SCROLL_STEPS ((sizeof banner - 1u) + 32u)

/* A new message, not the original game's copyrighted scrolling text. */
static const char banner[] =
    "MANIC MINER   WELCOME TO THE UNDERGROUND WORLD OF MINER WILLY   "
    "EXPLORE THE CAVERNS AND COLLECT THE KEYS   A NATIVE BMDS PORT   "
    "PRESS ENTER OR SPACE TO START   F1 PAUSE   H MUSIC   M MUTE   ESC TO EXIT";

typedef enum { SCREEN_TITLE, SCREEN_LEVEL, SCREEN_GAMEOVER, SCREEN_DEMO } screen_t;
typedef enum { PHASE_MUSIC, PHASE_SCROLL } title_phase_t;

typedef struct {
    screen_t screen;
    title_phase_t phase;
    bool dirty, full, image_ok, animation_ok, willy_ok, music_on, muted, started, paused;
    uint64_t epoch_ms, pause_ms;
    bool focus_lost, manual_pause, music_disabled, record_enabled;
    int saved_best;
    uint64_t record_attempt_ms;
    uint8_t pad_buttons[4]; /* D-pad left/right and jump, independent of axes */
    int8_t pad_axis[4];
    uint32_t music_ms;
    int lead_ms, tail_ms, sync_ms, repeats;
    int red_key, cyan_key, willy_frame, scroll_step;
    cavern_t cavern;
    unsigned practice_level;
    bmds_game_image_t title;
    bmds_game_audio_t *audio;
    bmds_game_sound_t sfx[FINAL_SFX+1];
    int32_t sfx_voice;
    ab_timeline_t bonus_time;
    unsigned bonus_start_air;
    bool air_test;
    unsigned death_test;
    unsigned bonus_prelude; /* 1: finale, 2: colour cycle, 0: air */
    bool finale_test, life_test;
    bool demo_test, demo_flash;
    bmds_game_sound_t final_view;
    bmds_game_sound_t death_view;
    uint32_t bonus_rate, bonus_frames;
    int16_t *bonus_pcm;
    bmds_game_sound_t bonus_view;
    uint8_t piano_ink[8][256];
    uint16_t white, willy_bg, willy_ink;
    uint16_t piano_pixels[8][256], willy_pixels[16][16], scroll_pixels[8][256];
} game_state_t;

static uint64_t now_ms(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

/* SD record updates are throttled during play and forced on exit/transition.
 * Diagnostic/practice invocations never persist artificial scores. */
static void save_record(game_state_t *s,bool force)
{
    if(!s->record_enabled||s->cavern.best<=s->saved_best)return;
    uint64_t now=now_ms();
    if(!force&&now-s->record_attempt_ms<5000u)return;
    s->record_attempt_ms=now;
    if(mm_write_record(RECORD_A,RECORD_B,s->cavern.best))s->saved_best=s->cavern.best;
    else fprintf(stderr,"[record] write failed; previous copy retained\n");
}
static float music_gain(const game_state_t *s)
{
    if(s->muted)return 0.0f;
    if(s->screen==SCREEN_TITLE)return settings.intro;
    if(s->music_disabled||s->screen==SCREEN_GAMEOVER||
       (s->screen==SCREEN_LEVEL&&(s->cavern.mode==CV_BONUS||s->cavern.mode==CV_DEAD)))return 0.0f;
    return settings.game;
}
static void apply_music_gain(game_state_t *s)
{if(s->audio&&s->music_on)bmds_game_music_volume(s->audio,music_gain(s));}
static void clear_input(game_state_t *s)
{
    s->cavern.held=0;s->cavern.jump_pending=false;
    memset(s->pad_buttons,0,sizeof s->pad_buttons);memset(s->pad_axis,0,sizeof s->pad_axis);
}
static unsigned pad_input(const game_state_t *s)
{
    unsigned bits=0;for(unsigned i=0;i<4;i++){
        bits|=s->pad_buttons[i];if(s->pad_axis[i]<0)bits|=CV_LEFT;else if(s->pad_axis[i]>0)bits|=CV_RIGHT;
    }return (bits&7u)|((bits&8u)?CV_JUMP:0u);
}
static void update_pause(game_state_t *s,bmds_game_t *game)
{
    bool paused=s->focus_lost||s->manual_pause;
    if(paused==s->paused)return;
    uint64_t now=now_ms();
    if(paused)s->pause_ms=now;
    else if(s->started&&now>=s->pause_ms)s->epoch_ms+=now-s->pause_ms;
    s->paused=paused;clear_input(s);
    if(s->audio)bmds_game_audio_pause(s->audio,paused);
    s->dirty=s->full=true;bmds_game_redraw(game);
}

/* Native FLAC STREAMINFO contains the sample rate and total sample count.
 * No PC-side decoder or extra BMDS audio API is needed to read the duration.
 */
static uint32_t flac_duration_ms(const char *path)
{
    uint8_t h[42];
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    const size_t n = fread(h, 1, sizeof h, f);
    fclose(f);
    if (n != sizeof h || memcmp(h, "fLaC", 4) != 0 ||
        (h[4] & 0x7f) != 0 || h[5] != 0 || h[6] != 0 || h[7] != 34)
        return 0;
    uint64_t packed = 0;
    for (int i = 18; i < 26; ++i) packed = (packed << 8) | h[i];
    const uint32_t rate = (uint32_t)(packed >> 44);
    const uint64_t samples = packed & UINT64_C(0xfffffffff);
    if (!rate || !samples) return 0;
    const uint64_t ms = (samples * 1000u + rate / 2u) / rate;
    return ms >= 100 && ms <= 600000 ? (uint32_t)ms : 0;
}

static void configure_sync(game_state_t *s)
{
    s->music_ms = flac_duration_ms(MUSIC_PATH);
    if (!s->music_ms) {
        s->music_ms = (TITLE_NOMINAL_US + 500u) / 1000u;
        fprintf(stderr, "[sync] FLAC duration unavailable; using nominal duration\n");
    }
    s->repeats = 1;
    FILE *f = fopen(SYNC_PATH, "r");
    if (f) {
        int lead, tail, offset, repeats;
        if (fscanf(f, "%d %d %d %d", &lead, &tail, &offset, &repeats) == 4 &&
            lead >= 0 && tail >= 0 && (int64_t)lead + tail < s->music_ms &&
            offset >= -5000 && offset <= 5000 && repeats >= 1 && repeats <= 8) {
            s->lead_ms = lead;
            s->tail_ms = tail;
            s->sync_ms = offset;
            s->repeats = repeats;
        } else fprintf(stderr, "[sync] invalid config; defaults used\n");
        fclose(f);
    }
    printf("[sync] FLAC %lu ms, lead %d, tail %d, offset %d, repeats %d\n",
           (unsigned long)s->music_ms, s->lead_ms, s->tail_ms, s->sync_ms, s->repeats);
}

static void center_text(bmds_canvas_t *canvas, int32_t y,
                        const char *text, uint32_t rgb)
{
    const int32_t x = (canvas->width - bmds_game_text_width(FONT, text)) / 2;
    bmds_canvas_text(canvas, FONT, x, y, text, bmds_canvas_pixel(canvas, rgb));
}

/* Sample the user's title PNG at logical ZX Spectrum pixel coordinates. */
static uint16_t title_pixel(const bmds_game_image_t *im, int x, int y)
{
    const int sx = (int)(((int64_t)(2*x+1) * im->width) / 512);
    const int sy = (int)(((int64_t)(2*y+1) * im->height) / 384);
    uint16_t p;
    memcpy(&p, im->pixels + (size_t)sy * im->stride + (size_t)sx * 2, sizeof p);
    return p;
}

static bool is_dark(uint16_t p)
{
    return ((p >> 11) & 31u) < 5u && ((p >> 5) & 63u) < 10u && (p & 31u) < 5u;
}

static bool is_gray_white(uint16_t p)
{
    const int r = (p >> 11) & 31, g = (p >> 6) & 31, b = p & 31;
    return r >= 18 && g >= 18 && b >= 18 && r-g >= -2 && r-g <= 2 && r-b >= -2 && r-b <= 2;
}

static void prepare_animation(game_state_t *s)
{
    /* Original screenshot without the Spectrum border, in 4:3.
     * Integer multiples of 256x192 are also accepted.
     */
    if (!s->image_ok || s->title.width < 256 || s->title.height < 192 ||
        s->title.width % 256 || s->title.height % 192 ||
        s->title.width / 256 != s->title.height / 192 ||
        s->title.format != BMDS_PIXEL_RGB565) {
        fprintf(stderr, "[title] overlays disabled: need borderless 256x192 (or integer scale)\n");
        return;
    }
    s->white = 0xce59; /* default Spectrum normal white, RGB565 */
    s->willy_bg = 0xc800;
    s->willy_ink = 0xce59;
    bool got_white = false, got_bg = false, got_ink = false;
    unsigned dark_pixels = 0;
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 256; ++x) {
            const uint16_t p = title_pixel(&s->title, x, PIANO_Y+y);
            s->piano_ink[y][x] = is_dark(p);
            dark_pixels += s->piano_ink[y][x];
            if (!got_white && is_gray_white(p)) { s->white = p; got_white = true; }
        }
    }
    /* Reject an unrelated picture rather than painting arbitrary colored bars. */
    if (!got_white || dark_pixels < 32 || dark_pixels > 1950) {
        fprintf(stderr, "[title] keyboard mask not recognized at y=120; overlays disabled\n");
        return;
    }
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
            const uint16_t p = title_pixel(&s->title, WILLY_X+x, WILLY_Y+y);
            if (!got_bg && ((p >> 11) & 31u) >= 16u && ((p >> 5) & 63u) < 8u && (p & 31u) < 5u) {
                s->willy_bg = p; got_bg = true;
            }
            if (!got_ink && is_gray_white(p)) { s->willy_ink = p; got_ink = true; }
        }
    }
    if (!got_bg) {
        fprintf(stderr, "[title] Willy background not recognized; only piano and scroll enabled\n");
    }
    s->willy_ok = got_bg;
    s->animation_ok = true;
    printf("[title] keyboard and scroll enabled; Willy %s\n", s->willy_ok ? "enabled" : "disabled");
}

static void load_title(game_state_t *s)
{
    const bmds_game_load_t how = { .size = sizeof how, .format = BMDS_PIXEL_RGB565 };
    const int rc = bmds_game_image_load(TITLE_PATH, &how, &s->title);
    s->image_ok = (rc == 0);
    if (!s->image_ok) fprintf(stderr, "[image] %s: %d\n", TITLE_PATH, rc);
    else printf("[image] %ld x %ld\n", (long)s->title.width, (long)s->title.height);
    prepare_animation(s);
}

/* PCM buffers belong to the game, not the SDK decoder. They stay immutable
 * until the mixer thread has been closed. */
static void free_sfx(game_state_t *s)
{
    free(s->bonus_pcm);
    s->bonus_pcm=NULL;
    s->bonus_frames=0;
    memset(&s->bonus_view,0,sizeof s->bonus_view);
    for (unsigned i=1; i<=FINAL_SFX; ++i) {
        free((void *)s->sfx[i].samples);
        memset(&s->sfx[i],0,sizeof s->sfx[i]);
    }
}
static void prepare_sfx(game_state_t *s)
{
    const uint32_t rate=bmds_game_audio_rate(s->audio);
    size_t bytes=0;
    for (unsigned i=1; i<=CV_SFX_DEATH; ++i) {
        uint32_t frames=0;
        int16_t *pcm=i==CV_SFX_DEATH?death_make_sound(rate,&frames):ws_make(i,rate,&frames);
        if (!pcm) {
            free_sfx(s);
            fprintf(stderr,"[sfx] init failed; music remains available\n");
            return;
        }
        s->sfx[i]=(bmds_game_sound_t){.samples=pcm,.frames=frames,.channels=1};
        bytes+=(size_t)frames*sizeof *pcm;
    }
    uint32_t go_frames=0;
    int16_t *go_pcm=go_make_sound(rate,&go_frames);
    if(go_pcm){
        s->sfx[GO_SFX]=(bmds_game_sound_t){.samples=go_pcm,.frames=go_frames,.channels=1};
        bytes+=(size_t)go_frames*sizeof *go_pcm;
        printf("[game over] beeper ready: %lu frames\n",(unsigned long)go_frames);
    }else fprintf(stderr,"[game over] sound unavailable\n");
    uint32_t final_frames=0;
    int16_t *final_pcm=final_make_sound(rate,&final_frames);
    if(final_pcm)s->sfx[FINAL_SFX]=(bmds_game_sound_t){.samples=final_pcm,.frames=final_frames,.channels=1};
    else fprintf(stderr,"[finale] sound unavailable\n");
    s->bonus_rate=rate;
    s->bonus_pcm=ab_make(&s->bonus_time,rate,&s->bonus_frames);
    if(s->bonus_pcm)
        printf("[air] beeper ready: %lu frames\n",(unsigned long)s->bonus_frames);
    else fprintf(stderr,"[air] sound unavailable; bonus still works\n");
    printf("[sfx] Willy beeper ready: %lu Hz, %lu bytes\n",
           (unsigned long)rate,(unsigned long)bytes);
}
static void stop_sfx(game_state_t *s)
{
    if(s->audio && s->sfx_voice>=0) bmds_game_voice_stop(s->audio,s->sfx_voice);
    s->sfx_voice=-1;
}
static void play_sfx(game_state_t *s,unsigned cue)
{
    if(!s->audio || s->muted || cue==CV_SFX_NONE || cue>FINAL_SFX ||
       !s->sfx[cue].samples) return;
    /* One Willy voice at a time; the short pulses never queue up. */
    stop_sfx(s);
    s->sfx_voice=bmds_game_play(s->audio,&s->sfx[cue],settings.sfx,0.0f,0);
}

/* Play the precomputed suffix of the air-bonus waveform once, rather than
 * restarting jump tones at 50 Hz. The buffer stays alive until audio close. */
static void play_bonus_audio(game_state_t *s,uint64_t elapsed_ms)
{
    if(!s->audio || s->muted || !s->bonus_pcm || !s->bonus_rate)return;
    uint64_t start=ab_offset(&s->bonus_time,s->bonus_start_air,s->bonus_rate);
    uint64_t frame=start+elapsed_ms*s->bonus_rate/1000u;
    if(frame>=s->bonus_frames)return;
    stop_sfx(s);
    s->bonus_view=(bmds_game_sound_t){.samples=s->bonus_pcm+frame,
        .frames=(uint32_t)(s->bonus_frames-frame),.channels=1};
    s->sfx_voice=bmds_game_play(s->audio,&s->bonus_view,settings.air,0.0f,0);
}
/* Keep the PCM buffer alive and restart only the remaining suffix on unmute. */
static void play_death_audio(game_state_t *s,uint64_t elapsed_ms)
{
    if(!s->audio||s->muted)return;
    const bmds_game_sound_t *sound=&s->sfx[CV_SFX_DEATH];
    uint64_t frame=elapsed_ms*bmds_game_audio_rate(s->audio)/1000u;
    if(!sound->samples||frame>=sound->frames)return;
    stop_sfx(s);
    s->death_view=(bmds_game_sound_t){.samples=sound->samples+frame,
        .frames=(uint32_t)(sound->frames-frame),.channels=1};
    s->sfx_voice=bmds_game_play(s->audio,&s->death_view,settings.sfx,0.0f,0);
}
static void start_death(game_state_t *s)
{
    stop_sfx(s);
    clear_input(s);
    if(s->audio&&s->music_on)bmds_game_music_volume(s->audio,0.0f);
    s->started=true;
    s->epoch_ms=now_ms();
    play_death_audio(s,0);
    s->dirty=true;
}
static void play_final_audio(game_state_t *s,uint64_t elapsed_ms)
{
    if(!s->audio||s->muted)return;
    const bmds_game_sound_t *sound=&s->sfx[FINAL_SFX];
    uint64_t frame=elapsed_ms*bmds_game_audio_rate(s->audio)/1000u;
    if(!sound->samples||frame>=sound->frames)return;
    stop_sfx(s);
    s->final_view=(bmds_game_sound_t){.samples=sound->samples+frame,.frames=(uint32_t)(sound->frames-frame),.channels=1};
    s->sfx_voice=bmds_game_play(s->audio,&s->final_view,settings.sfx,0.0f,0);
}
static void begin_air_count(game_state_t *s)
{
    stop_sfx(s);s->bonus_prelude=0;s->epoch_ms=now_ms();play_bonus_audio(s,0);
}
static void start_air_bonus(game_state_t *s)
{
    stop_sfx(s);
    s->bonus_start_air=(unsigned)s->cavern.air;
    s->started=true;
    if(s->audio && s->music_on)bmds_game_music_volume(s->audio,0.0f);
    s->epoch_ms=now_ms();
    if(s->cavern.level+1==CV_LEVEL_COUNT){
        s->cavern.escaped=true;s->bonus_prelude=1;play_final_audio(s,0);
    }else if(CV_FLASH_EFFECTS)s->bonus_prelude=2;
    else begin_air_count(s);
}

static void open_audio(game_state_t *s)
{
    bmds_game_audio_t *audio = NULL;
    const int rc = bmds_game_audio_open(NULL, &audio);
    if (rc < 0) { fprintf(stderr, "[audio] open: %d\n", rc); return; }
    s->audio = audio;
    printf("[audio] rate: %lu Hz\n", (unsigned long)bmds_game_audio_rate(audio));
    prepare_sfx(s);
}

static void stop_music(game_state_t *s)
{
    if (s->audio && s->music_on) bmds_game_music_stop(s->audio);
    s->music_on = false;
}

static void start_title_music(game_state_t *s)
{
    stop_music(s);
    s->phase = PHASE_MUSIC;
    s->red_key = s->cyan_key = -1;
    s->willy_frame = 1; /* original static pose (offset 64) */
    s->scroll_step = -1;
    if (s->audio) {
        /* Original title: one performance, then the silent scrolling phase. */
        const int rc = bmds_game_music_play(s->audio, MUSIC_PATH,
                                            music_gain(s), 0);
        s->music_on = (rc == 0);
        if (rc) fprintf(stderr, "[music] %s: %d\n", MUSIC_PATH, rc);
        else printf("[music] %s (once)\n", MUSIC_PATH);
    }
    s->epoch_ms = now_ms();
    if (s->paused) s->pause_ms = s->epoch_ms;
    s->started = true;
    s->dirty = true;
}

/* Time-stretch the original relative cue lengths to the user's FLAC.
 * This follows the documented notes, not an FFT of the recording.
 */
static void cue_at(const game_state_t *s, uint64_t elapsed, int *red, int *cyan)
{
    *red = *cyan = -1;
    const int64_t t = (int64_t)elapsed - s->sync_ms - s->lead_ms;
    const uint32_t tune_ms = s->music_ms - (uint32_t)(s->lead_ms + s->tail_ms);
    if (t < 0 || (uint64_t)t >= tune_ms) return;
    uint64_t nominal = ((uint64_t)t * TITLE_NOMINAL_US * (unsigned)s->repeats) / tune_ms;
    nominal %= TITLE_NOMINAL_US;
    for (size_t i = 0; i < TITLE_NOTE_COUNT; ++i) {
        if (nominal < title_notes[i].us) {
            *red = title_notes[i].red;
            *cyan = title_notes[i].cyan;
            return;
        }
        nominal -= title_notes[i].us;
    }
}

static void return_title(game_state_t *s);
static void start_level(game_state_t *s);
static void start_demo(game_state_t *s);
static void demo_next_room(game_state_t *s)
{
    cavern_t *c=&s->cavern;
    c->level=(c->level+1)%CV_LEVEL_COUNT;
    cv_reset_room(c);
    s->demo_flash=false;
    s->dirty=s->full=true;
    printf("[demo] %u: %s\n",c->level+1,cv_room(c)->name);
}

static void start_gameover(game_state_t *s)
{
    stop_music(s);
    stop_sfx(s);
    s->screen=SCREEN_GAMEOVER;
    clear_input(s);
    save_record(s,true);
    s->started=true;
    play_sfx(s,GO_SFX);
    s->epoch_ms=now_ms();
    s->dirty=s->full=true;
    printf("[game over] animated sequence\n");
}

/* Advance before rendering the completed cavern. Keep the soundtrack
 * running, as well as the actual held keys (not an old jump edge). */
static bool advance_level(game_state_t *s)
{
    cavern_t *c = &s->cavern;
    const uint32_t held = c->held;
    if (!cv_next_room(c)) return false;
    c->held = held;
    stop_sfx(s);
    apply_music_gain(s);
    save_record(s,true);
    s->dirty = s->full = true;
    printf("[level] %u: %s\n", c->level+1, cv_room(c)->name);
    return true;
}

static void game_tick(bmds_game_t *game)
{
    game_state_t *s = bmds_game_arg(game);
    if (s->paused) return;
    if(s->screen==SCREEN_LEVEL&&s->cavern.mode==CV_PLAY)save_record(s,false);
    if(s->demo_test){
        s->demo_test=false;start_demo(s);bmds_game_redraw(game);return;
    }
    if(s->screen==SCREEN_DEMO){
        cavern_t *c=&s->cavern;
        if(s->demo_flash){
            uint64_t now=now_ms();
            if(now>=s->epoch_ms && now-s->epoch_ms>=EXIT_FLASH_MS)demo_next_room(s);
            s->dirty=true;bmds_game_redraw(game);
        }else if(++c->divider>=CV_DIV){
            c->divider=0;
            cv_demo_step(c);
            if(c->frame>=CV_DEMO_STEPS){
                if(CV_FLASH_EFFECTS){s->demo_flash=true;s->epoch_ms=now_ms();}
                else demo_next_room(s);
            }
            s->dirty=true;bmds_game_redraw(game);
        }
        return;
    }
    if(s->death_test){
        unsigned test=s->death_test;s->death_test=0;
        start_level(s);
        if(test==2)s->cavern.lives=1;
        cv_die(&s->cavern);start_death(s);
        bmds_game_redraw(game);return;
    }
    if(s->life_test){
        s->life_test=false;start_level(s);s->cavern.score=9900;cv_add_score(&s->cavern,100);
        bmds_game_redraw(game);return;
    }
    if(s->finale_test){
        s->finale_test=false;start_level(s);s->cavern.level=CV_LEVEL_COUNT-1;cv_reset_room(&s->cavern);
        s->cavern.keys=cv_key_mask(cv_room(&s->cavern));s->cavern.x=cv_room(&s->cavern)->portal_x;s->cavern.y=cv_room(&s->cavern)->portal_y;
        s->cavern.score=9850;s->cavern.air=1293;s->cavern.mode=CV_BONUS;
        start_air_bonus(s);bmds_game_redraw(game);return;
    }
    if(s->air_test){
        s->air_test=false;
        start_level(s);
        cavern_t *c=&s->cavern;
        c->keys=cv_key_mask(cv_room(c));
        c->x=cv_room(c)->portal_x;c->y=cv_room(c)->portal_y;
        c->air=1293;c->score=500;if(c->best<500)c->best=500;c->mode=CV_BONUS;
        start_air_bonus(s);
        bmds_game_redraw(game);return;
    }
    if (s->screen == SCREEN_GAMEOVER) {
        const uint64_t now=now_ms();
        const uint64_t elapsed=now>=s->epoch_ms?now-s->epoch_ms:0;
        if(elapsed>=go_descent_ms()+GO_HOLD_MS) return_title(s);
        s->dirty=true;
        bmds_game_redraw(game);
        return;
    }
    if (s->screen == SCREEN_LEVEL) {
        cavern_t *c = &s->cavern;
        if (c->mode == CV_OVER) {
            start_gameover(s); bmds_game_redraw(game); return;
        }
        if (c->mode == CV_DEAD) {
            const uint64_t now=now_ms();
            const uint64_t elapsed=now>=s->epoch_ms?now-s->epoch_ms:0;
            if(elapsed>=death_duration_ms()){
                stop_sfx(s);
                cv_finish_death(c);
                clear_input(s);save_record(s,true);
                if(c->mode==CV_OVER)start_gameover(s);
                else if(s->audio&&s->music_on)
                    bmds_game_music_volume(s->audio,music_gain(s));
            }
            s->dirty=true;bmds_game_redraw(game);return;
        }
        if (c->mode == CV_BONUS) {
            /* Award points on the same timeline as the one-shot beeper. */
            const uint64_t now=now_ms();
            const uint64_t elapsed=now>=s->epoch_ms?now-s->epoch_ms:0;
            if(s->bonus_prelude){
                if(s->bonus_prelude==1&&elapsed>=final_ms()){
                    stop_sfx(s);
                    if(CV_FLASH_EFFECTS){s->bonus_prelude=2;s->epoch_ms=now;}
                    else begin_air_count(s);
                }else if(s->bonus_prelude==2&&elapsed>=FINAL_FLASH_MS)begin_air_count(s);
                s->dirty=true;bmds_game_redraw(game);return;
            }
            unsigned remaining=ab_air_at(&s->bonus_time,s->bonus_start_air,elapsed);
            cv_bonus_consume(c,c->air-(int)remaining);
            if (c->mode == CV_WON) {
                if (!advance_level(s)) { stop_sfx(s); stop_music(s); }
            }
            s->dirty = true;
            bmds_game_redraw(game);
            return;
        }
        if (c->mode == CV_WON) {
            if (advance_level(s)) bmds_game_redraw(game);
            return;
        }
        if (++c->divider >= CV_DIV) {
            c->divider = 0;
            unsigned buttons = pad_input(s);
            if (c->held & (3u|64u)) buttons |= CV_LEFT;
            if (c->held & (12u|128u)) buttons |= CV_RIGHT;
            if (c->held & 48u) buttons |= CV_JUMP;
            cv_step(c, buttons, c->jump_pending);
            if(c->mode==CV_DEAD)start_death(s);
            else play_sfx(s,c->sfx);
            c->jump_pending = false;
            if (c->mode == CV_OVER) start_gameover(s);
            else if (c->mode == CV_BONUS) start_air_bonus(s);
            s->dirty = true;
            bmds_game_redraw(game);
        }
        return;
    }
    if (!s->started) start_title_music(s);
    const uint64_t now = now_ms();
    const uint64_t elapsed = now >= s->epoch_ms ? now - s->epoch_ms : 0;
    if (s->phase == PHASE_MUSIC) {
        const uint64_t end = s->music_ms + (s->sync_ms > 0 ? (uint32_t)s->sync_ms : 0u);
        if (elapsed >= end) {
            stop_music(s);
            s->phase = PHASE_SCROLL;
            s->epoch_ms = now;
            s->red_key = s->cyan_key = -1;
            s->scroll_step = 0;
            s->willy_frame = 0;
            s->dirty = true;
        } else {
            int red, cyan;
            cue_at(s, elapsed, &red, &cyan);
            if (red != s->red_key || cyan != s->cyan_key) {
                s->red_key = red; s->cyan_key = cyan; s->dirty = true;
            }
        }
    } else {
        const uint64_t step = elapsed / SCROLL_STEP_MS;
        if (step >= SCROLL_STEPS) { start_demo(s); bmds_game_redraw(game); return; }
        else if ((int)step != s->scroll_step) {
            s->scroll_step = (int)step;
            s->willy_frame = (s->scroll_step / 2) % 4;
            s->dirty = true;
        }
    }
}

/* USB HID usages. A/D and O/P are alternatives to arrows. Distinct bits
 * keep simultaneous alternate keys correct when one of them is released. */
static uint32_t movement_bit(uint32_t key)
{
    switch (key) {
    case 0x00070050u: return 1u; /* Left */
    case 0x00070004u: case 0x00070012u: return key==0x00070004u?2u:64u; /* A / O */
    case 0x0007004fu: return 4u; /* Right */
    case 0x00070007u: case 0x00070013u: return key==0x00070007u?8u:128u; /* D / P */
    case KEY_SPACE: return 16u;
    case 0x00070052u: return 32u; /* Up */
    default: return 0;
    }
}
static void start_game_music(game_state_t *s)
{
    /* Optional, user-supplied in-game soundtrack. Missing file is normal. */
    const char *const tracks[]={ASSET_DIR "game.flac",ASSET_DIR "game.ogg",ASSET_DIR "game.mp3",ASSET_DIR "game.wav"};
    if(s->audio)for(unsigned i=0;i<sizeof tracks/sizeof tracks[0];i++){
        FILE *f=fopen(tracks[i],"rb");if(!f)continue;fclose(f);
        int rc=bmds_game_music_play(s->audio,tracks[i],music_gain(s),BMDS_GAME_PLAY_LOOP);
        if(!rc){s->music_on=true;printf("[level music] %s\n",tracks[i]);break;}
        fprintf(stderr,"[level music] %s: %d\n",tracks[i],rc);
    }
}

static void start_demo(game_state_t *s)
{
    stop_sfx(s);
    stop_music(s);
    cv_new_game(&s->cavern); /* cv_new_game preserves the high score */
    clear_input(s);
    s->cavern.demo=true;
    s->screen=SCREEN_DEMO;
    s->demo_flash=false;
    s->bonus_prelude=0;
    s->started=true;
    s->epoch_ms=now_ms();
    s->dirty=s->full=true;
    start_game_music(s);
    printf("[demo] 1: %s\n",cv_room(&s->cavern)->name);
}
static void start_level(game_state_t *s)
{
    stop_sfx(s);
    stop_music(s);
    cv_new_game(&s->cavern);
    clear_input(s);
    if(s->practice_level){s->cavern.level=s->practice_level;cv_reset_room(&s->cavern);}
    s->screen = SCREEN_LEVEL;
    s->bonus_prelude=0;
    s->dirty = s->full = true;
    start_game_music(s);
    printf("[level] %u: %s\n", s->cavern.level+1, cv_room(&s->cavern)->name);
}
static void return_title(game_state_t *s)
{
    save_record(s,true);
    stop_sfx(s);
    stop_music(s);
    s->screen = SCREEN_TITLE;
    s->cavern.demo=false;
    s->demo_flash=false;
    s->bonus_prelude=0;
    s->started = false;
    s->phase = PHASE_MUSIC;
    s->red_key = s->cyan_key = -1;
    s->scroll_step = -1;
    s->willy_frame = 1;
    s->dirty = s->full = true;
    clear_input(s);
}
static void game_event(bmds_game_t *game, const bmds_surface_event_t *event)
{
    game_state_t *s = bmds_game_arg(game);
    if(event->type==BMDS_EVENT_CLOSE){save_record(s,true);bmds_game_quit(game);return;}
    if(event->type==BMDS_EVENT_ACTIVE){s->focus_lost=event->data[0]==0u;update_pause(s,game);return;}
    /* Raw standard USB-pad events, optional for older SDK headers. */
    uint32_t key=0,flags=0;
#ifdef BMDS_EVENT_PAD
    if(event->type==BMDS_EVENT_PAD){
        unsigned id=event->data[0],control=event->data[1];
        if(id>=4)return;
        if(event->flags==BMDS_PAD_ATTACHED||event->flags==BMDS_PAD_DETACHED){s->pad_buttons[id]=0;s->pad_axis[id]=0;return;}
        if(s->focus_lost)return;
        if(event->flags==BMDS_PAD_AXIS){
            if(control!=BMDS_PAD_LEFT_X)return;
            int32_t v=(int32_t)event->data[2];
            int8_t dir=v<-settings.deadzone?-1:v>settings.deadzone?1:0;
            if(dir&&s->screen==SCREEN_DEMO){return_title(s);bmds_game_redraw(game);return;}
            if(!s->paused&&s->screen==SCREEN_LEVEL&&(s->cavern.mode==CV_PLAY||s->cavern.mode==CV_BONUS))s->pad_axis[id]=dir;
            else s->pad_axis[id]=0;
            return;
        }
        if(event->flags!=BMDS_PAD_BUTTON)return;
        bool down=event->data[2]!=0;
        if(down&&s->screen==SCREEN_DEMO){return_title(s);bmds_game_redraw(game);return;}
        if(control==BMDS_PAD_START)key=s->screen==SCREEN_TITLE?KEY_ENTER:KEY_F1;
        else if(control==BMDS_PAD_SELECT)key=KEY_ESCAPE;
        else if(control==BMDS_PAD_NORTH)key=KEY_H;
        else if(control==BMDS_PAD_WEST)key=KEY_M;
        else if(control==BMDS_PAD_SOUTH||control==BMDS_PAD_UP||control==BMDS_PAD_LEFT||control==BMDS_PAD_RIGHT){
            if(s->screen==SCREEN_TITLE&&control==BMDS_PAD_SOUTH)key=KEY_SPACE;
            else{
                /* separate bits for South and D-pad Up (both jump). */
                unsigned b=control==BMDS_PAD_LEFT?CV_LEFT:control==BMDS_PAD_RIGHT?CV_RIGHT:control==BMDS_PAD_SOUTH?CV_JUMP:8u;
                if(!down)s->pad_buttons[id]&=(uint8_t)~b;
                else if(!s->paused&&s->screen==SCREEN_LEVEL&&(s->cavern.mode==CV_PLAY||s->cavern.mode==CV_BONUS)){
                    s->pad_buttons[id]|=b;if((b&(CV_JUMP|8u))&&s->cavern.mode==CV_PLAY)s->cavern.jump_pending=true;
                }return;
            }
        }else return;
        flags=down?BMDS_KEY_DOWN:BMDS_KEY_UP;
    }else
#endif
    if(event->type==BMDS_EVENT_KEY){key=event->data[0];flags=event->flags;}
    else return;
    const uint32_t bit=movement_bit(key);
    if(s->screen==SCREEN_LEVEL&&bit&&(flags&BMDS_KEY_UP)){s->cavern.held&=~bit;return;}
    if(!(flags&BMDS_KEY_DOWN)||(flags&BMDS_KEY_REPEAT)||s->focus_lost)return;
    if(s->screen==SCREEN_DEMO){return_title(s);bmds_game_redraw(game);return;}
    if((key==KEY_F1||key==KEY_PAUSE_BREAK)&&s->screen==SCREEN_LEVEL){s->manual_pause=!s->manual_pause;update_pause(s,game);return;}
    if(s->paused){
        if(key==KEY_ESCAPE&&s->manual_pause){s->manual_pause=false;update_pause(s,game);return_title(s);bmds_game_redraw(game);}
        return;
    }
    if((key==KEY_H||key==KEY_J||key==KEY_K||key==KEY_L||key==KEY_ENTER)&&s->screen==SCREEN_LEVEL){
        s->music_disabled=!s->music_disabled;apply_music_gain(s);
        printf("[game music] %s\n",s->music_disabled?"off":"on");return;
    }
    if (key == KEY_ESCAPE) {
        if (s->screen == SCREEN_TITLE) bmds_game_quit(game);
        else { return_title(s); bmds_game_redraw(game); }
        return;
    }
    if (key == KEY_M) {
        s->muted = !s->muted;
        if (s->muted) stop_sfx(s);
        if (s->audio && s->music_on) {
            apply_music_gain(s);
        }
        if(!s->muted && s->screen==SCREEN_LEVEL && s->cavern.mode==CV_BONUS){
            uint64_t now=now_ms();
            uint64_t elapsed=now>=s->epoch_ms?now-s->epoch_ms:0;
            if(s->bonus_prelude==1)play_final_audio(s,elapsed);
            else if(!s->bonus_prelude)play_bonus_audio(s,elapsed);
        }
        if(!s->muted && s->screen==SCREEN_LEVEL && s->cavern.mode==CV_DEAD){
            uint64_t now=now_ms();play_death_audio(s,now>=s->epoch_ms?now-s->epoch_ms:0);
        }
        printf("[audio] %s\n", s->muted ? "muted" : "unmuted");
        return;
    }
    if (s->screen == SCREEN_TITLE) {
        if (key == KEY_ENTER || key == KEY_SPACE) {
            start_level(s); bmds_game_redraw(game);
        }
        return;
    }
    if (s->screen == SCREEN_GAMEOVER) return;
    cavern_t *c = &s->cavern;
    if (c->mode == CV_WON) {
        /* All caverns, including the final one, advance automatically. */
        return;
    }
    if ((c->mode == CV_PLAY || c->mode == CV_BONUS) && bit) {
        c->held |= bit;
        if (c->mode == CV_PLAY && (bit & 48u)) c->jump_pending = true;
    }
}

/* Render small RGB565 images at twice the Spectrum pixel size. */
static void blit_patch(bmds_canvas_t *canvas, const uint16_t *pixels,
                       int x, int y, int w, int h)
{
    const bmds_game_image_t im = {
        .pixels = (const uint8_t *)pixels, .stride = (uint32_t)w * 2u,
        .width = w, .height = h, .format = BMDS_PIXEL_RGB565
    };
    bmds_canvas_blit_scaled(canvas, x*2, y*2, w*2, h*2, &im, NULL);
}

static void draw_piano(game_state_t *s, bmds_canvas_t *canvas)
{
    const uint16_t red = (uint16_t)bmds_canvas_pixel(canvas, 0xff0000);
    const uint16_t cyan = (uint16_t)bmds_canvas_pixel(canvas, 0x00cdcd);
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 256; ++x) {
            const int k = x / 8;
            uint16_t paper = s->white;
            if (k == s->red_key) paper = red;
            if (k == s->cyan_key) paper = cyan; /* second voice wins, as on ZX */
            s->piano_pixels[y][x] = s->piano_ink[y][x] ? 0 : paper;
        }
    }
    blit_patch(canvas, &s->piano_pixels[0][0], 0, PIANO_Y, 256, 8);
}

static void draw_willy(game_state_t *s, bmds_canvas_t *canvas)
{
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x)
            s->willy_pixels[y][x] = (willy_frames[s->willy_frame][y] & (0x8000u >> x)) ? s->willy_ink : s->willy_bg;
    blit_patch(canvas, &s->willy_pixels[0][0], WILLY_X, WILLY_Y, 16, 16);
}

static void draw_scroll(game_state_t *s, bmds_canvas_t *canvas)
{
    memset(s->scroll_pixels, 0, sizeof s->scroll_pixels);
    if (s->phase == PHASE_SCROLL) {
        const uint16_t yellow = (uint16_t)bmds_canvas_pixel(canvas, 0xffff00);
        for (int col = 0; col < 32; ++col) {
            const int i = s->scroll_step + col - 32;
            if (i < 0 || (size_t)i >= sizeof banner - 1) continue;
            const char ch = banner[i];
            if (ch < 'A' || ch > 'Z') continue;
            for (int y = 0; y < 7; ++y)
                for (int x = 0; x < 5; ++x)
                    if (scroll_font[ch-'A'][y] & (1u << (4-x)))
                        s->scroll_pixels[y][col*8+x+1] = yellow;
        }
    }
    blit_patch(canvas, &s->scroll_pixels[0][0], 0, SCROLL_Y, 256, 8);
}

static void draw_background(game_state_t *s, bmds_canvas_t *canvas)
{
    bmds_canvas_clear(canvas, bmds_canvas_pixel(canvas, 0x000000));
    if (s->image_ok && s->title.width > 0 && s->title.height > 0) {
        int32_t w = canvas->width;
        int32_t h = (int32_t)((int64_t)w * s->title.height / s->title.width);
        if (h > canvas->height) {
            h = canvas->height;
            w = (int32_t)((int64_t)h * s->title.width / s->title.height);
        }
        if (w > 0 && h > 0)
            bmds_canvas_blit_scaled(canvas, (canvas->width-w)/2, (canvas->height-h)/2, w, h, &s->title, NULL);
    } else {
        center_text(canvas, 128, "MANIC MINER", 0xffff00);
        center_text(canvas, 160, "Title image not available", 0xffffff);
        center_text(canvas, 192, "ENTER / SPACE - START", 0x00ffff);
    }
}

static void game_draw(bmds_game_t *game, bmds_canvas_t *canvas)
{
    game_state_t *s = bmds_game_arg(game);
    if (!s->dirty) return;
    s->dirty = false;
    if (s->screen == SCREEN_TITLE) {
        if (s->full) draw_background(s, canvas);
        /* Frame loop retains the previous frame; redraw only dynamic areas. */
        if (s->animation_ok && canvas->width == GAME_WIDTH && canvas->height == GAME_HEIGHT) {
            draw_piano(s, canvas);
            if (s->willy_ok) draw_willy(s, canvas);
            draw_scroll(s, canvas);
        }
    } else {
        if(s->screen==SCREEN_GAMEOVER){
            const uint64_t now=s->paused?s->pause_ms:now_ms();
            go_render(&s->cavern,now>=s->epoch_ms?now-s->epoch_ms:0);
        }else if(s->cavern.mode==CV_DEAD){
            const uint64_t now=s->paused?s->pause_ms:now_ms();
            cv_render_with_ink(&s->cavern,(int)death_color_at(now>=s->epoch_ms?now-s->epoch_ms:0));
        }else if((s->screen==SCREEN_DEMO&&s->demo_flash)||
                 (s->cavern.mode==CV_BONUS&&s->bonus_prelude==2)){
            uint64_t now=s->paused?s->pause_ms:now_ms();uint64_t t=now>=s->epoch_ms?now-s->epoch_ms:0;
            unsigned phase=(unsigned)(t*63u/EXIT_FLASH_MS);if(phase>62)phase=62;
            cv_exit_flash(&s->cavern,63u-phase);
        }else cv_render(&s->cavern);
        const bmds_game_image_t im = {
            .pixels = (const uint8_t *)cv_pixels, .stride = CV_W * 2u,
            .width = CV_W, .height = CV_H, .format = BMDS_PIXEL_RGB565
        };
        bmds_canvas_blit_scaled(canvas, 0, 0, canvas->width, canvas->height, &im, NULL);
    }
    if(s->manual_pause&&s->screen==SCREEN_LEVEL){
        /* Draw on every requested frame; resume redraws the full cavern. */
        center_text(canvas,canvas->height/2-8,"PAUSE - F1 / START",0xffffff);
    }
    s->full = false;
}

int main(int argc,char **argv)
{
    static game_state_t state = {
        .screen = SCREEN_TITLE, .phase = PHASE_MUSIC, .dirty = true, .full = true,
        .red_key = -1, .cyan_key = -1, .willy_frame = 1, .scroll_step = -1,
        .sfx_voice = -1
    };
    printf("Manic Miner BMDS V1.0.0\n");
    if(argc==2&&!strcmp(argv[1],"--version"))return 0;
    if(argc==2&&!strcmp(argv[1],"--verify"))return cv_verify_all();
    cv_init_rooms();
    ab_init(&state.bonus_time);
    mm_load_settings(CONFIG_PATH);
    state.music_disabled=!settings.music;
    state.record_enabled=argc==1;
#ifdef BMDS_EVENT_PAD
    puts("[controls] USB pad events enabled");
#else
    puts("[controls] keyboard only (SDK without pad events)");
#endif
    state.saved_best=state.cavern.best=mm_best_record(RECORD_A,RECORD_B);
    printf("[config] intro %.2f game %.2f sfx %.2f air %.2f music %d pad deadzone %d; record %d\n",(double)settings.intro,(double)settings.game,(double)settings.sfx,(double)settings.air,settings.music,settings.deadzone,state.saved_best);
    if(argc>1){
        if(!strcmp(argv[1],"--check")){
            cavern_t c={0};cv_new_game(&c);
            for(unsigned i=0;i<CV_LEVEL_COUNT;i++){
                c.level=i;cv_reset_room(&c);cv_render(&c);
                const cv_room_t *r=cv_room(&c);
                printf("%2u %-32s items=%u H=%u V=%u air=%d start=(%d,%d)\n",i+1,r->name,cv_item_count(r),r->guard_count,r->vertical_count,c.air,c.x,c.y);
            }return 0;
        }
        if(!strcmp(argv[1],"--demo")){
            state.demo_test=true;
        }else if(!strcmp(argv[1],"--death")||!strcmp(argv[1],"--death-last")){
            state.death_test=!strcmp(argv[1],"--death-last")?2u:1u;
        }else if(!strcmp(argv[1],"--finale")){
            state.finale_test=true;
        }else if(!strcmp(argv[1],"--extra-life")){
            state.life_test=true;
        }else if(!strcmp(argv[1],"--airbonus")){
            state.air_test=true;
        }else if(!strcmp(argv[1],"--gameover")){
            cv_new_game(&state.cavern);
            state.cavern.lives=0;
            state.cavern.mode=CV_OVER;
            state.screen=SCREEN_LEVEL; /* first tick starts the animation */
        }else{
        char *end=NULL;long n=strtol(argv[1],&end,10);
        if(!end||*end||n<1||n>20){fprintf(stderr,"Usage: manic_miner [1..20|--version|--verify|--demo|--check|--gameover|--airbonus|--death|--death-last|--finale|--extra-life]\n");return 1;}
        state.practice_level=(unsigned)n-1;
        }
    }
    load_title(&state);
    configure_sync(&state);
    open_audio(&state);
    const bmds_game_config_t config = {
        .size = sizeof config, .width = GAME_WIDTH, .height = GAME_HEIGHT,
        .format = BMDS_PIXEL_RGB565, .buffers = 2, .flags = BMDS_SURFACE_WHOLE,
        .title = "Manic Miner", .tick_hz = GAME_HZ, .arg = &state,
        .tick = game_tick, .draw = game_draw, .event = game_event
    };
    const int rc = bmds_game_run(&config);
    save_record(&state,true);
    stop_music(&state);
    if (state.audio) bmds_game_audio_close(state.audio);
    free_sfx(&state);
    if (state.image_ok) bmds_game_image_free(&state.title);
    if (rc < 0) { fprintf(stderr, "[game] bmds_game_run: %d\n", rc); return 1; }
    return 0;
}
