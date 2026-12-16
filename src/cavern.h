/* Manic Miner BMDS: multi-cavern data and independent native C engine.
 * Layout, graphics and positions derived from the Bug-Byte cavern definition
 * at B000, documented by Richard Dymond / SkoolKit. Original game art is
 * copyright its respective owners. Gameplay timing/collision is an approximation.
 * Header-only module so the working CMake project need not change.
 */
#ifndef CAVERN_H
#define CAVERN_H
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <limits.h>
#define CV_W 256
#define CV_H 192
#define CV_ROWS 16
#define CV_COLS 32
#define CV_DIV 3 /* 50/3 simulation steps/s; tune to taste */
#define CV_AIR 1791 /* 27*64 + 252/4 successful original decrements */
/* Fixed batch helper for host tests; live bonus follows the beeper timeline. */
#define CV_BONUS_RATE 24
#define CV_PLAYER_W 8
#define CV_PLAYER_H 16
#define CV_MAX_FALL 36
#define CV_CRUMBLE_STEPS 8
#define CV_ALL_KEYS 31u
#define CV_EXTRA_LIFE_POINTS 10000
#ifndef CV_FLASH_EFFECTS
#define CV_FLASH_EFFECTS 1
#endif

enum { CV_EMPTY, CV_FLOOR, CV_CRUMBLE, CV_WALL, CV_BELT, CV_PLANT, CV_STALACTITE, CV_EXTRA };
enum { CV_PLAY, CV_DEAD, CV_OVER, CV_WON, CV_BONUS };
enum { CV_LEFT=1, CV_RIGHT=2, CV_JUMP=4 };
/* Sound cues: 1..16 are Z80 delay D/8, 17 is the death sequence. */
enum { CV_SFX_NONE=0, CV_SFX_TONES=16, CV_SFX_DEATH=17 };
/* Exact tile positions encoded as row/first/last/type, not a screen image. */
static const uint8_t cv_runs[][4] = {
    {0,11,11,CV_STALACTITE},{0,16,16,CV_STALACTITE},
    {4,23,23,CV_PLANT},{4,27,27,CV_PLANT},
    {5,1,13,CV_FLOOR},{5,14,17,CV_CRUMBLE},{5,18,18,CV_FLOOR},
    {5,19,22,CV_CRUMBLE},{5,23,30,CV_FLOOR},
    {7,1,3,CV_FLOOR},{8,17,19,CV_WALL},{8,21,21,CV_PLANT},
    {9,1,4,CV_FLOOR},{9,8,27,CV_BELT},{10,29,30,CV_FLOOR},
    {12,12,12,CV_PLANT},{12,20,22,CV_WALL},{12,23,27,CV_CRUMBLE},
    {12,28,30,CV_FLOOR},{13,5,19,CV_FLOOR},{15,1,30,CV_FLOOR}
};
static const uint8_t cv_tiles[7][9] = {
    {0,0,0,0,0,0,0,0,0},
    {0x42,255,255,219,110,197,64,0,0},
    {0x02,255,219,165,36,82,32,8,0},
    {0x16,34,255,136,255,34,255,136,255},
    {0x04,240,102,240,102,0,153,255,0},
    {0x44,68,40,148,81,53,214,88,16},
    {0x05,255,254,126,124,76,76,8,8}
};
static const uint8_t cv_keys[5][3] = {{9,0,3},{29,0,4},{16,1,5},{24,4,6},{30,6,3}};
static const uint8_t cv_key_bitmap[8] = {48,72,136,144,104,4,10,4};
static const uint16_t cv_guard[4][16] = {
    {0x1f20,0x39e0,0x19e0,0x0f20,0x9f00,0x5f80,0xffc0,0x5e00,0x9fc0,0x1f80,0x0e00,0x1f00,0xbba0,0x71c0,0x2080,0x1100},
    {0x07c4,0x0e7c,0x067c,0x23c4,0x17c0,0x17e0,0x3ff0,0x17f0,0x17f0,0x27e0,0x0380,0x0380,0x06c0,0x06c0,0x1c70,0x06c0},
    {0x01f2,0x039e,0x019e,0x00f2,0x09f0,0x05f8,0x0ffc,0x05e0,0x09fc,0x01f8,0x00e0,0x00e0,0x00e0,0x00e0,0x00e0,0x01f0},
    {0x007d,0x00e7,0x0067,0x003d,0x007c,0x007f,0x03fc,0x0078,0x007c,0x007f,0x0038,0x0038,0x006c,0x006c,0x01c7,0x006c}
};
/* Original four right-facing frames, with their 2-pixel offsets. */
static const uint16_t cv_willy_raw[4][16] = {
    {0x0600,0x3e00,0x7c00,0x3400,0x3e00,0x3c00,0x1800,0x3c00,0x7e00,0x7e00,0xf700,0xfb00,0x3c00,0x7600,0x6e00,0x7700},
    {0x0180,0x0f80,0x1f00,0x0d00,0x0f80,0x0f00,0x0600,0x0f00,0x1b80,0x1b80,0x1b80,0x1d80,0x0f00,0x0600,0x0600,0x0700},
    {0x0060,0x03e0,0x07c0,0x0340,0x03e0,0x03c0,0x0180,0x03c0,0x07e0,0x07e0,0x0f70,0x0fb0,0x03c0,0x0760,0x06e0,0x0770},
    {0x0018,0x00f8,0x01f0,0x00d0,0x00f8,0x00f0,0x0060,0x00f0,0x01f8,0x03fc,0x07fe,0x06f6,0x00f8,0x01da,0x030e,0x0384}
};
#include "cold_room.h"
#include "menagerie.h"
#define CV_MAX_GUARDS 4
#define CV_MAX_VERTICAL 4
#include "rooms_data.h"
/* Immutable room descriptor: engine and renderer no longer depend on a
 * particular cavern. Future vertical guardians will need another motion type. */
typedef struct { int x,y,lo,hi,dir; unsigned color; bool slow; unsigned attr; } cv_guard_def_t;
typedef struct { int x,y,lo,hi,dy; unsigned attr,phase; } cv_vertical_def_t;
typedef struct {
    const char *name;
    const uint8_t (*runs)[4]; unsigned run_count;
    const uint8_t (*tiles)[9];
    const uint8_t (*items)[3]; const uint8_t *item_bitmap;
    const uint16_t *portal; unsigned portal_attr;
    int spawn_x,spawn_y,portal_x,portal_y,belt_dir;
    unsigned guard_count;
    cv_guard_def_t guards[CV_MAX_GUARDS];
    const uint16_t (*guard_frames)[16]; bool left_frames;
    const uint8_t *raw;
    unsigned item_count, vertical_count;
    cv_vertical_def_t vertical[CV_MAX_VERTICAL];
    int spawn_face;
    const uint16_t *eugene;
    bool shared_frames;
} cv_room_t;
static const uint16_t cv_portal[16]={0xffff,0x9249,0xb6db,0xffff,0x9249,0xb6db,0xffff,0x9249,
    0xb6db,0xffff,0x9249,0xb6db,0xffff,0x9249,0xb6db,0xffff};
#define CV_COUNT(a) (sizeof(a)/sizeof((a)[0]))
static cv_room_t cv_rooms[20]={
    {"CENTRAL CAVERN",cv_runs,CV_COUNT(cv_runs),cv_tiles,cv_keys,cv_key_bitmap,cv_portal,0x0e,
     16,104,232,104,-1,1,{{64,56,64,126,1,6}},cv_guard,false},
    {"THE COLD ROOM",cold_runs,CV_COUNT(cold_runs),cold_tiles,cold_keys,cold_key_bitmap,cold_portal,0x53,
     16,104,232,104,1,2,{{150,24,8,150,-1,6},{238,104,96,238,-1,5}},cold_guard,true},
    {"THE MENAGERIE",menagerie_runs,CV_COUNT(menagerie_runs),menagerie_tiles,menagerie_keys,menagerie_key_bitmap,menagerie_portal,0x0e,
     16,104,232,88,-1,3,{{158,104,8,158,-1,4},{134,24,8,134,-1,3},{144,24,144,238,1,2}},menagerie_guard,true}
};
#define CV_LEVEL_COUNT CV_COUNT(cv_rooms)
/* Raw original blocks are imported on the PC, then compiled into the ELF.
   Retain the three already tested room descriptors byte-for-byte. */
static char cv_names[17][33];
static uint8_t cv_import_items[17][5][3];
static uint16_t cv_import_portals[17][16],cv_import_guard[17][8][16],cv_eugene[16];
static bool cv_rooms_ready;
static unsigned cv_word(const uint8_t *p){return (unsigned)p[0]+256u*p[1];}
static void cv_decode_sprite(uint16_t *out,const uint8_t *p){for(int i=0;i<16;i++)out[i]=(uint16_t)(p[i*2]*256u+p[i*2+1]);}
static void cv_init_rooms(void)
{
    if(cv_rooms_ready)return;
    for(unsigned n=3;n<CV_LEVEL_COUNT;n++){
        unsigned k=n-3; const uint8_t *d=mm_room_data[k]; cv_room_t *r=&cv_rooms[n];
        memcpy(cv_names[k],d+512,32);cv_names[k][32]=0;
        int a=0,b=31;while(a<32&&cv_names[k][a]==' ')a++;while(b>=a&&cv_names[k][b]==' ')b--;
        cv_names[k][b+1]=0;for(int j=a;j<=b;j++)if(cv_names[k][j]>='a'&&cv_names[k][j]<='z')cv_names[k][j]-=32;
        r->name=cv_names[k]+a;r->raw=d;r->tiles=(const uint8_t (*)[9])(d+0x220);
        r->spawn_x=(cv_word(d+0x26c)&31u)*8+2*(d[0x269]&3u); r->spawn_y=d[0x268]/2; r->spawn_face=d[0x26a]&1?-1:1;
        r->belt_dir=d[0x26f]?1:-1;
        unsigned pos=cv_word(d+0x2b0)-0x5c00;r->portal_x=(pos&31u)*8;r->portal_y=(pos/32u)*8;
        r->portal_attr=d[0x28f];cv_decode_sprite(cv_import_portals[k],d+0x290);r->portal=cv_import_portals[k];
        r->item_bitmap=d+0x2b4;r->items=cv_import_items[k];
        for(unsigned j=0;j<5;j++){
            const uint8_t *p=d+0x275+j*5;if(p[0]==255)break;
            if(!p[0]||cv_word(p+1)==0xffff)continue;
            unsigned item=r->item_count++;pos=cv_word(p+1)-0x5c00;cv_import_items[k][item][0]=pos&31u;cv_import_items[k][item][1]=pos/32u;cv_import_items[k][item][2]=p[0];
        }
        r->left_frames=true;r->shared_frames=n>=7&&n!=9&&n!=15;
        for(int j=0;j<8;j++)cv_decode_sprite(cv_import_guard[k][j],d+0x300+j*32);
        r->guard_frames=cv_import_guard[k];
        for(unsigned j=0;j<4;j++){
            const uint8_t *p=d+0x2be + j*7;if(p[0]==255)break;if(!p[0])continue;
            cv_guard_def_t *g=&r->guards[r->guard_count++];
            pos=cv_word(p+1)-0x5c00;g->x=(pos&31u)*8+2*(p[4]&3u);g->y=(pos/32u)*8;
            g->lo=(p[5]&31u)*8;g->hi=(p[6]&31u)*8+6;g->dir=p[4]&4?-1:1;g->color=p[0]&7u;g->slow=(p[0]&128)!=0;g->attr=p[0]&127u;
        }
        if(n==4){cv_decode_sprite(cv_eugene,d+0x2e0);r->eugene=cv_eugene;}
        if(n>=8){for(unsigned j=0;j<4;j++){
            const uint8_t *p=d+0x2dd+j*7;if(p[0]==255)break;if(!p[0])continue;
            cv_vertical_def_t *g=&r->vertical[r->vertical_count++];
            g->x=p[3]*8;g->y=p[2];g->lo=p[5];g->hi=p[6];g->dy=(int8_t)p[4];g->attr=p[0];g->phase=p[1]&7;
        }}
    }
    cv_rooms_ready=true;
}
static unsigned cv_item_count(const cv_room_t *r){return r->raw?r->item_count:5;}
static unsigned cv_key_mask(const cv_room_t *r){return (1u<<cv_item_count(r))-1u;}
static int cv_map_type(const cv_room_t *r,unsigned attr){for(int i=0;i<8;i++)if(r->tiles[i][0]==attr)return i;return CV_EMPTY;}

typedef struct { int x,dir; } cv_guard_state_t;
typedef struct { int x,y,dy; unsigned phase; } cv_vertical_state_t;
typedef struct {
    uint8_t map[CV_ROWS][CV_COLS], crumble[CV_ROWS][CV_COLS];
    int x,y,face,jump,jump_dir,fall;
    unsigned level; cv_guard_state_t guardians[CV_MAX_GUARDS];
    cv_vertical_state_t vertical[CV_MAX_VERTICAL];
    int special_y,special_dir,kong_stage,wall_progress; unsigned switches;
    uint8_t beam[CV_ROWS][CV_COLS];
    int lives,score,base_score,best,air,mode,wait,divider;
    unsigned frame, keys, life_flash;
    bool escaped, demo;
    unsigned sfx; /* transient cue for this simulation step */
    uint32_t held; bool jump_pending;
} cavern_t;

static const cv_room_t *cv_room(const cavern_t *c){return &cv_rooms[c->level];}
/* Original status bytes 32956/32957: air cell index and clock (step 4).
 * Count successful decrements only: the final wrap returns Z without scoring. */
static int cv_initial_air(const cavern_t *c)
{
    const cv_room_t *r=cv_room(c);
    unsigned cell=63,clock=c->level==2?128u:252u;
    if(r->raw){cell=r->raw[0x2bc];clock=r->raw[0x2bd];}
    if(cell<36||cell>63||(clock&3u))return CV_AIR;
    return (int)((cell-36u)*64u+clock/4u);
}
static void cv_reset_room(cavern_t *c)
{
    cv_init_rooms();
    const cv_room_t *room=cv_room(c);
    memset(c->map,0,sizeof c->map); memset(c->crumble,0,sizeof c->crumble);
    if(room->raw){
        for(int r=0;r<CV_ROWS;r++)for(int k=0;k<CV_COLS;k++)c->map[r][k]=cv_map_type(room,room->raw[r*32+k]);
    }else for (int r=0;r<CV_ROWS;r++) c->map[r][0]=c->map[r][31]=CV_WALL;
    for (unsigned i=0;i<room->run_count;i++)
        for (int x=room->runs[i][1];x<=room->runs[i][2];x++) c->map[room->runs[i][0]][x]=room->runs[i][3];
    c->x=room->spawn_x; c->y=room->spawn_y; c->face=room->raw?room->spawn_face:1; c->jump=-1; c->jump_dir=0; c->fall=0;
    memset(c->guardians,0,sizeof c->guardians);
    for(unsigned i=0;i<room->guard_count;i++){c->guardians[i].x=room->guards[i].x;c->guardians[i].dir=room->guards[i].dir;}
    memset(c->vertical,0,sizeof c->vertical);memset(c->beam,0,sizeof c->beam);
    for(unsigned i=0;i<room->vertical_count;i++){const cv_vertical_def_t *g=&room->vertical[i];c->vertical[i]=(cv_vertical_state_t){g->x,g->y,g->dy,g->phase};}
    c->special_y=0;c->special_dir=1;
    if(c->level==4&&room->raw){c->special_y=room->raw[0x2dc];c->special_dir=room->raw[0x2db]?-1:1;}
    c->kong_stage=0;c->wall_progress=0;c->switches=0;
    c->keys=0; c->air=cv_initial_air(c);
    c->mode=CV_PLAY; c->frame=0; c->wait=0; c->divider=0;
    c->held=0; c->jump_pending=false; c->sfx=CV_SFX_NONE;
    c->base_score=c->score;
    c->escaped=false;
}
static void cv_new_game(cavern_t *c)
{
    int best=c->best;
    memset(c,0,sizeof *c); c->best=best; c->lives=3; cv_reset_room(c);
}
/* Progress only after a completed room. Keep lives, score and record. */
static bool cv_next_room(cavern_t *c)
{
    if(c->mode!=CV_WON)return false;
    c->base_score=c->score; c->level=(c->level+1)%CV_LEVEL_COUNT; cv_reset_room(c); return true;
}
/* Every scoring source uses one path. Crossing multiple thresholds awards
 * all lives, even when a batch of air points crosses a threshold. */
static void cv_add_score(cavern_t *c,int points)
{
    if(points<=0)return;
    int before=c->score;
    c->score=points>INT_MAX-before?INT_MAX:before+points;
    int extra=c->score/CV_EXTRA_LIFE_POINTS-before/CV_EXTRA_LIFE_POINTS;
    if(extra>0){c->lives+=extra;c->life_flash=8;}
    if(c->score>c->best)c->best=c->score;
}
/* One point per remaining air unit, consumed in visible batches.
 * No physics, hazards or life loss during the conversion. */
static void cv_bonus_consume(cavern_t *c,int units)
{
    c->sfx=CV_SFX_NONE;
    if(c->mode!=CV_BONUS)return;
    if(units>c->air)units=c->air;
    if(units>0){
        c->air-=units;
        cv_add_score(c,units);
    }
    if(c->air<=0){c->air=0;c->mode=CV_WON;}
}
static inline void cv_bonus_tick(cavern_t *c)
{
    cv_bonus_consume(c,CV_BONUS_RATE);
}
static int cv_tile(const cavern_t *c,int x,int y)
{
    if(x<0||x>=CV_W||y<0||y>=128) return CV_WALL;
    return c->map[y/8][x/8];
}
static bool cv_solid(int t){return t==CV_WALL||t==CV_FLOOR||t==CV_CRUMBLE||t==CV_BELT||t==CV_EXTRA;}
static bool cv_wall(const cavern_t *c,int x,int y)
{
    if(x<8||x+CV_PLAYER_W>248||y<0||y+CV_PLAYER_H>128)return true;
    for(int r=y/8;r<=(y+CV_PLAYER_H-1)/8;r++)
        for(int k=x/8;k<=(x+CV_PLAYER_W-1)/8;k++) if(c->map[r][k]==CV_WALL)return true;
    return false;
}
static bool cv_ground(const cavern_t *c)
{
    int y=c->y+CV_PLAYER_H;
    if(y%8) return false;
    return cv_solid(cv_tile(c,c->x,y))||cv_solid(cv_tile(c,c->x+CV_PLAYER_W-1,y));
}
static bool cv_overlap(int x,int y,int w,int h,int X,int Y,int W,int H)
{
    return x<X+W&&X<x+w&&y<Y+H&&Y<y+h;
}
static void cv_die(cavern_t *c)
{
    if(c->mode!=CV_PLAY)return;
    if(c->score>c->best)c->best=c->score;
    c->sfx=CV_SFX_DEATH;
    --c->lives; c->mode=CV_DEAD; c->wait=16; c->held=0; c->jump_pending=false;
}
/* Live game calls this once the synchronized death effect has finished.
 * Keep the original step-based wait for standalone physics tests. */
static void cv_finish_death(cavern_t *c)
{
    if(c->mode!=CV_DEAD)return;
    if(c->lives>0)cv_reset_room(c);else c->mode=CV_OVER;
}
static bool cv_move_y(cavern_t *c,int dy)
{
    int d=dy<0?-1:1;
    for(int i=0;i<(dy<0?-dy:dy);i++){
        if(d>0&&cv_ground(c))return false;
        if(cv_wall(c,c->x,c->y+d))return false;
        c->y+=d;
    }
    return true;
}
static void cv_move_x(cavern_t *c,int dx)
{
    int d=dx<0?-1:1;
    for(int i=0;i<(dx<0?-dx:dx);i++){
        if(cv_wall(c,c->x+d,c->y))break;
        c->x+=d;
    }
}
static void cv_crumble_floor(cavern_t *c)
{
    int y=c->y+CV_PLAYER_H;
    if(y%8||y>=128)return;
    for(int k=c->x/8;k<=(c->x+CV_PLAYER_W-1)/8;k++){
        int r=y/8;
        if(c->map[r][k]==CV_CRUMBLE && ++c->crumble[r][k]>=CV_CRUMBLE_STEPS)c->map[r][k]=CV_EMPTY;
    }
}
/* Special mechanics translated to the native engine, not Z80 execution. */
static bool cv_kong(const cavern_t *c){return c->level==7||c->level==11;}
static bool cv_touch(const cavern_t *c,int x,int y,int w,int h){return !c->demo && cv_overlap(c->x,c->y,CV_PLAYER_W,CV_PLAYER_H,x,y,w,h);}
static bool cv_sprite_hits(const cavern_t *c,int x,int y,const uint16_t *bits,int shift){
    if(!cv_touch(c,x-shift,y,16,16))return false;
    int pose=(c->x&7)/2;
    for(int py=0;py<16;py++){
        int sy=c->y+py-y;if(sy<0||sy>=16)continue;
        for(int px=0;px<16;px++)if(cv_willy_raw[pose][py]&(0x8000u>>px)){
            int relative=px-2*pose;int wx=c->x+(c->face<0?7-relative:relative);
            int sx=wx-x+shift;
            if(sx>=0&&sx<16&&(bits[sy]&(0x8000u>>sx)))return true;
        }
    }
    return false;
}
static void cv_vertical_step(cavern_t *c){
    const cv_room_t *r=cv_room(c);
    for(unsigned i=0;i<r->vertical_count;i++){
        cv_vertical_state_t *g=&c->vertical[i];const cv_vertical_def_t *d=&r->vertical[i];
        if(c->level==13){
            if(g->y<d->hi)g->y+=g->dy;
            else if(++g->phase>=8){g->y=d->lo;g->x=(g->x+64)&255;g->phase=0;}
        }else{
            int y=g->y+g->dy;g->phase=(g->phase+1)&3u;
            if(y<d->lo||y>=d->hi)g->dy=-g->dy;else g->y=y;
        }
        if(cv_sprite_hits(c,g->x,g->y,r->guard_frames[g->phase],0)){cv_die(c);return;}
    }
}
static void cv_special_step(cavern_t *c){
    const cv_room_t *r=cv_room(c);
    if(c->level==4){
        if(c->keys==cv_key_mask(r)){if(c->special_y<87)c->special_y++;}
        else{int y=c->special_y+c->special_dir;if(y<=0||y>=88)c->special_dir=-c->special_dir;else c->special_y=y;}
        if(cv_sprite_hits(c,120,c->special_y,r->eugene,0))cv_die(c);
    }else if(cv_kong(c)){
        if(cv_touch(c,48,0,8,8))c->switches|=1u;
        if((c->switches&1)&&c->wall_progress<8){
            if(++c->wall_progress==8){c->map[11][17]=CV_EMPTY;c->map[12][17]=CV_EMPTY;}
        }
        if(c->wall_progress==8&&c->kong_stage==0&&cv_touch(c,144,0,8,8)){
            c->switches|=2u;c->kong_stage=1;c->map[2][15]=CV_EMPTY;c->map[2][16]=CV_EMPTY;
        }
        if(c->kong_stage==0){if(cv_sprite_hits(c,120,0,r->guard_frames[(c->frame/8)&1],0))cv_die(c);}
        else if(c->kong_stage==1){
            if(c->special_y>=100)c->kong_stage=2;
            else{
                c->special_y+=4;cv_add_score(c,100);
                unsigned tone=(unsigned)(c->special_y+7)/8u;
                c->sfx=tone>CV_SFX_TONES?CV_SFX_TONES:tone;
            }
        }
    }
}
static void cv_solar_step(cavern_t *c){
    const cv_room_t *room=cv_room(c);
    memset(c->beam,0,sizeof c->beam);int x=23,y=0,dx=0,dy=1;
    for(int steps=0;steps<64&&x>=0&&x<32&&y>=0&&y<16;steps++){
        int t=c->map[y][x];
        bool guard=false;
        /* Original reflection operates on attribute cells, not sprite pixels. */
        for(unsigned i=0;i<room->guard_count;i++)
            if(cv_overlap(x*8,y*8,8,8,c->guardians[i].x&~7,room->guards[i].y,16,16))guard=true;
        for(unsigned i=0;i<room->vertical_count;i++)
            if(cv_overlap(x*8,y*8,8,8,c->vertical[i].x,c->vertical[i].y&~7,16,24))guard=true;
        bool player=cv_touch(c,x*8,y*8,8,8);
        if(!guard&&!player&&(t==CV_FLOOR||t==CV_WALL))break;
        if(c->beam[y][x])break;
        c->beam[y][x]=1;
        if(player)c->air-=4;
        else if(guard||t!=CV_EMPTY){dx=dy?-1:0;dy=dx?0:1;}
        x+=dx;y+=dy;
    }
    if(c->air<=0){c->air=0;cv_die(c);}
}
/* Shared movement: the attract mode never runs player physics. */
static void cv_horizontal_step(cavern_t *c)
{
    const cv_room_t *room=cv_room(c);
    for(unsigned i=0;i<room->guard_count;i++){
        cv_guard_state_t *g=&c->guardians[i];const cv_guard_def_t *d=&room->guards[i];
        if(d->slow&&(c->frame&1))continue;
        int hi=d->hi;if(cv_kong(c)&&c->wall_progress==8&&i==1)hi=18*8+6;
        g->x+=2*g->dir;
        /* The original changes facing on a separate tick at each endpoint.
           Keep the first three proven room timings unchanged. */
        if(room->raw){
            if(g->x>hi){g->x=hi;g->dir=-1;}
            else if(g->x<d->lo){g->x=d->lo;g->dir=1;}
        }else{
            if(g->x>=hi){g->x=hi;g->dir=-1;}
            if(g->x<=d->lo){g->x=d->lo;g->dir=1;}
        }
    }
}

/* The original attract sequence shows 64 updates per cavern, without Willy.
 * Do not call cv_step: that would activate hazards, items and scoring. */
#define CV_DEMO_STEPS 64u
static void cv_demo_step(cavern_t *c)
{
    if(!c->demo || c->mode!=CV_PLAY)return;
    c->sfx=CV_SFX_NONE;
    c->frame++;
    if(c->air>1)c->air--;
    cv_horizontal_step(c);
    cv_vertical_step(c);
    cv_special_step(c);
    if(c->level==18)cv_solar_step(c);
}
static void cv_step(cavern_t *c,unsigned buttons,bool jump_request)
{
    c->sfx=CV_SFX_NONE;
    if(c->mode==CV_DEAD){
        if(--c->wait<=0)cv_finish_death(c);
        return;
    }
    if(c->mode!=CV_PLAY)return;
    const cv_room_t *room=cv_room(c);
    if(c->life_flash)c->life_flash--;
    c->frame++;
    if(--c->air<=0){cv_die(c);return;}
    int dir=((buttons&CV_RIGHT)!=0)-((buttons&CV_LEFT)!=0);
    bool ground=cv_ground(c);
    if(c->jump<0&&ground){
        if(c->fall>CV_MAX_FALL){cv_die(c);return;}
        c->fall=0;
        if(dir)c->face=dir;
        int foot=c->y+CV_PLAYER_H;
        bool belt=cv_tile(c,c->x,foot)==CV_BELT||cv_tile(c,c->x+CV_PLAYER_W-1,foot)==CV_BELT;
        cv_crumble_floor(c);
        if(jump_request||(buttons&CV_JUMP)){
            c->jump=0; c->jump_dir=dir?dir:(belt?room->belt_dir:0);
        }else{
            cv_move_x(c,dir*2+(belt?room->belt_dir:0));
        }
    }
    if(c->jump>=0){
        int dy=c->jump/2-4;
        bool complete=cv_move_y(c,dy);
        /* Original Z80 pitch curve: D=8*(1+abs(J-8)), J=1..18. */
        int delta=c->jump+1-8;
        if(complete||dy>=0) c->sfx=(unsigned)(1+(delta<0?-delta:delta));
        cv_move_x(c,c->jump_dir*2);
        if(!complete&&dy<0){c->jump=-1;c->fall=0;}
        else if((dy>0&&cv_ground(c))||++c->jump>=18){c->jump=-1;c->fall=0;}
    }else if(!cv_ground(c)){
        int old_y=c->y;
        cv_move_y(c,4); c->fall+=c->y-old_y;
        /* Falling pitch decreases with distance; adapt the original
           airborne counter to this engine's four-pixel steps. */
        if(c->y>old_y){
            unsigned tone=2u+(unsigned)(c->fall+3)/4u;
            c->sfx=tone>CV_SFX_TONES?CV_SFX_TONES:tone;
        }
        if(cv_ground(c)&&c->fall>CV_MAX_FALL){cv_die(c);return;}
    }
    cv_horizontal_step(c);
    /* Tile hazards use the 8x16 player body. Guardian collision uses its
       10x16 moving body, independently of the drawing frame. */
    for(int r=c->y/8;r<=(c->y+CV_PLAYER_H-1)/8;r++)
        for(int k=c->x/8;k<=(c->x+CV_PLAYER_W-1)/8;k++)
            if(c->map[r][k]==CV_PLANT||c->map[r][k]==CV_STALACTITE){cv_die(c);return;}
    for(unsigned i=0;i<room->guard_count;i++){
        const cv_guard_state_t *g=&c->guardians[i];const cv_guard_def_t *d=&room->guards[i];
        int phase=(g->x&7)/2;int sprite=phase+((room->shared_frames||g->dir<0)?4:0);
        bool hit=room->raw?cv_sprite_hits(c,g->x,d->y,room->guard_frames[sprite],2*phase):
             cv_overlap(c->x,c->y,CV_PLAYER_W,CV_PLAYER_H,g->x,d->y,10,16);
        if(hit){cv_die(c);return;}
    }
    for(unsigned i=0;i<cv_item_count(room);i++){
        if(!(c->keys&(1u<<i))&&cv_overlap(c->x,c->y,CV_PLAYER_W,CV_PLAYER_H,room->items[i][0]*8,room->items[i][1]*8,8,8)){
            c->keys|=1u<<i;cv_add_score(c,100);
        }
    }
    cv_vertical_step(c);if(c->mode!=CV_PLAY)return;
    cv_special_step(c);if(c->mode!=CV_PLAY)return;
    if(c->level==18){cv_solar_step(c);if(c->mode!=CV_PLAY)return;}
    if(c->keys==cv_key_mask(room)&&cv_overlap(c->x,c->y,CV_PLAYER_W,CV_PLAYER_H,room->portal_x,room->portal_y,16,16)){
        c->mode=CV_BONUS;
        c->sfx=CV_SFX_NONE;
        c->jump_pending=false;
    }
}
#endif
