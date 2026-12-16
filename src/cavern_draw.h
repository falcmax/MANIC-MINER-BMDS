/* Native Spectrum-sized software renderer. Full frame is rebuilt at each
 * simulation step, then nearest-neighbour scaled by libbmdsgame. */
#ifndef CAVERN_DRAW_H
#define CAVERN_DRAW_H
static uint16_t cv_pixels[CV_H][CV_W];
/* -1: normal colours; 0..7: replace Spectrum INK, PAPER=black. */
static int cv_death_ink=-1;
#include "hud_font.h"
static const uint16_t final_fish[16]={0x02a0,0x0543,0x1fe4,0x73ff,0xf2f8,0x1f3f,0xffe4,0x3fc3,0,0x0100,0x39fc,0x6f02,0x5101,0x7ffe,0x39fc,0x0100};
static uint16_t cv_color(unsigned col,bool bright)
{
    unsigned n=bright?255:205;
    unsigned r=(col&2)?n:0,g=(col&4)?n:0,b=(col&1)?n:0;
    return (uint16_t)(((r>>3)<<11)|((g>>2)<<5)|(b>>3));
}
static void cv_plot(int x,int y,uint16_t p)
{
    if((unsigned)x<CV_W&&(unsigned)y<CV_H)cv_pixels[y][x]=p;
}
static void cv_fill(int x,int y,int w,int h,uint16_t p)
{
    for(int j=0;j<h;j++)for(int i=0;i<w;i++)cv_plot(x+i,y+j,p);
}
static void cv_bitmap8(int x,int y,const uint8_t *bits,uint16_t ink,uint16_t paper,bool opaque)
{
    if(cv_death_ink>=0){ink=cv_color((unsigned)cv_death_ink,true);paper=0;}
    for(int j=0;j<8;j++)for(int i=0;i<8;i++){
        if(bits[j]&(128u>>i))cv_plot(x+i,y+j,ink);
        else if(opaque)cv_plot(x+i,y+j,paper);
    }
}
static uint16_t cv_attr_ink(unsigned a){return cv_color(a&7,(a&64)!=0);}
static void cv_sprite(int x,int y,const uint16_t *bits,uint16_t ink,bool mirror,int shift)
{
    if(cv_death_ink>=0)ink=cv_color((unsigned)cv_death_ink,true);
    for(int j=0;j<16;j++)for(int i=0;i<16;i++)if(bits[j]&(0x8000u>>i)){
        int px=i-shift;
        cv_plot(x+(mirror?7-px:px),y+j,ink);
    }
}
static void cv_text(int x,int y,const char *s,uint16_t color)
{
    static const uint8_t apostrophe[8]={0,8,16,0,0,0,0,0};
    static const uint8_t plus[8]={0,0,8,8,62,8,8,0};
    for(;*s;s++,x+=8){
        const uint8_t *glyph=NULL;
        if(*s>='A'&&*s<='Z')glyph=hud_upper[*s-'A'];
        else if(*s>='a'&&*s<='z')glyph=hud_lower[*s-'a'];
        else if(*s>='0'&&*s<='9')glyph=hud_digit[*s-'0'];
        else if(*s==39)glyph=apostrophe;
        else if(*s=='+')glyph=plus;
        if(glyph)cv_bitmap8(x,y,glyph,color,0,false);
    }
}
static void cv_center(int y,const char *s,uint16_t color)
{
    cv_text((CV_W-(int)strlen(s)*8)/2,y,s,color);
}
static void cv_render_with_ink(const cavern_t *c,int death_ink)
{
    cv_death_ink=death_ink;
    const uint16_t white=cv_color(7,true),yellow=cv_color(6,true),cyan=cv_color(5,true);
    const cv_room_t *room=cv_room(c);
    memset(cv_pixels,0,sizeof cv_pixels);
    for(int r=0;r<CV_ROWS;r++)for(int k=0;k<CV_COLS;k++){
        int tile=c->map[r][k];
        if(c->level==19&&r<8){
            unsigned a=room->raw[r*32+k];uint8_t b[8];
            for(int j=0;j<8;j++)b[j]=mm_landscape[j*256+r*32+k];
            cv_bitmap8(k*8,r*8,b,cv_attr_ink(a),cv_color((a>>3)&7,(a&64)!=0),true);continue;
        }
        if(tile==CV_EMPTY && !room->tiles[CV_EMPTY][0])continue;
        const uint8_t *data=room->tiles[tile]; uint8_t bits[8];
        const unsigned attr=data[0];
        uint16_t ink=cv_color(attr&7,(attr&64)!=0),paper=cv_color((attr>>3)&7,(attr&64)!=0);
        for(int j=0;j<8;j++){
            unsigned row=data[j+1];
            if(tile==CV_CRUMBLE){int src=j-c->crumble[r][k];row=src>=0?data[src+1]:0;}
            if(tile==CV_BELT&&(j==0||j==2||j==5)){
                unsigned n=(room->belt_dir<0?c->frame:0u-c->frame)&7;row=((row<<n)|(row>>(8-n)))&255u;
            }
            if(cv_kong(c)&&k==17&&c->wall_progress&&tile==CV_WALL){
                if((r==11&&j>=8-c->wall_progress)||(r==12&&j<c->wall_progress))row=0;
            }
            if(cv_kong(c)&&r==0&&tile==CV_EXTRA&&((k==6&&(c->switches&1))||(k==18&&(c->switches&2)))&&j>=5)row=j==5?8:6;
            bits[j]=(uint8_t)row;
        }
        cv_bitmap8(k*8,r*8,bits,ink,paper,true);
    }
    bool open=c->keys==cv_key_mask(room);
    unsigned attr=room->portal_attr;
    uint16_t portal_ink=cv_color(attr&7,open||(attr&64)),portal_paper=cv_color((attr>>3)&7,(attr&64)!=0);
    if(open&&(c->frame&4)){uint16_t p=portal_ink;portal_ink=portal_paper;portal_paper=p;}
    if(!c->escaped){
        cv_fill(room->portal_x,room->portal_y,16,16,death_ink>=0?0:portal_paper);
        cv_sprite(room->portal_x,room->portal_y,room->portal,portal_ink,false,0);
    }
    for(unsigned i=0;i<cv_item_count(room);i++)if(!(c->keys&(1u<<i)))
        cv_bitmap8(room->items[i][0]*8,room->items[i][1]*8,room->item_bitmap,
                   cv_color(3+((room->items[i][2]&7)-3u+c->frame/2)%4,true),0,false);
    for(unsigned i=0;i<room->guard_count;i++){
        const cv_guard_state_t *g=&c->guardians[i];const cv_guard_def_t *d=&room->guards[i];
        int phase=(g->x&7)/2;
        if(room->raw){
            int frame=phase+((room->shared_frames||g->dir<0)?4:0);
            cv_sprite(g->x,d->y,room->guard_frames[frame],cv_attr_ink(d->attr),false,2*phase);
        }else if(room->left_frames)
            cv_sprite(g->x,d->y,room->guard_frames[phase+(g->dir<0?4:0)],cv_color(d->color,true),false,2*phase);
        else
            cv_sprite(g->x+(g->dir<0?2:0),d->y,room->guard_frames[phase],cv_color(d->color,true),g->dir<0,2*phase);
    }
    for(unsigned i=0;i<room->vertical_count;i++){
        const cv_vertical_state_t *g=&c->vertical[i];const cv_vertical_def_t *d=&room->vertical[i];
        cv_sprite(g->x,g->y,room->guard_frames[g->phase],cv_attr_ink(d->attr),false,0);
    }
    if(c->level==4)cv_sprite(120,c->special_y,room->eugene,cv_color(open?(unsigned)(c->air?(c->air&7):0):7,false),false,0);
    if(cv_kong(c)&&c->kong_stage<2)cv_sprite(120,c->special_y,room->guard_frames[(c->frame/8&1)+(c->kong_stage?2:0)],cv_color(c->kong_stage?6:4,true),false,0);
    if(!c->demo&&!c->escaped&&(death_ink>=0||c->mode!=CV_DEAD||(c->wait&2))){
        int pose=(c->x&7)/2;
        cv_sprite(c->x,c->y,cv_willy_raw[pose],white,c->face<0,2*pose);
    }
    /* Approximate the original beam attribute: bright yellow PAPER, white INK.
       Apply after Willy, so his silhouette remains visible inside the beam. */
    if(c->level==18&&death_ink<0)for(int r=0;r<16;r++)for(int k=0;k<32;k++)if(c->beam[r][k]){
        unsigned a=room->tiles[c->map[r][k]][0];
        uint16_t paper=cv_color((a>>3)&7,(a&64)!=0);
        for(int j=0;j<8;j++)for(int i=0;i<8;i++){
            uint16_t p=cv_pixels[r*8+j][k*8+i];
            cv_plot(k*8+i,r*8+j,p==paper?yellow:white);
        }
    }
    if(c->escaped&&c->level==19){
        /* Original coordinates: (row 2,col 19), swordfish (5,19). */
        cv_fill(152,16,16,8,death_ink>=0?0:cv_color(5,false));
        cv_fill(152,24,16,8,death_ink>=0?0:cv_color(4,false));
        cv_sprite(152,16,cv_willy_raw[3],cv_color(7,false),false,0);
        cv_fill(152,40,16,16,0);
        for(int j=0;j<16;j++)for(int i=0;i<16;i++)if(final_fish[j]&(0x8000u>>i))
            cv_plot(152+i,40+j,death_ink>=0?cv_color((unsigned)death_ink,true):cv_color(j<8?5:i<8?6:7,true));
    }
    cv_death_ink=-1; /* HUD retains normal colours. */
    static const char *const names[]={"Central Cavern","The Cold Room","The Menagerie","Abandoned Uranium Workings","Eugene's Lair","Processing Plant","The Vat","Miner Willy meets the Kong Beast","Wacky Amoebatrons","The Endorian Forest","Attack of the Mutant Telephones","Return of the Alien Kong Beast","Ore Refinery","Skylab Landing Bay","The Bank","The Sixteenth Cavern","The Warehouse","Amoebatrons' Revenge","Solar Power Generator","The Final Barrier"};
    cv_fill(0,128,256,8,cv_color(6,false)); cv_center(128,names[c->level],0);
    cv_fill(0,136,80,8,cv_color(2,true));cv_fill(80,136,176,8,cv_color(4,true));
    cv_text(0,136,"AIR",white);
    int bar=c->air>0?c->air/8:0;if(bar>224)bar=224;
    cv_fill(32,138,bar,4,white);
    char text[33];
    snprintf(text,sizeof text,"High Score %06u   Score %06u",(unsigned)c->best%1000000u,(unsigned)c->score%1000000u);
    cv_text(0,152,text,yellow);
    /* c->lives includes the active Willy; original HUD shows spare lives. */
    int spare=c->lives>0?c->lives-1:0;int shown=spare>16?14:spare;
    unsigned pose=(c->frame/2)&3u;
    for(int i=0;i<shown;i++)cv_sprite(i*16,168,cv_willy_raw[pose],cyan,false,0);
    if(spare>16){snprintf(text,sizeof text,"+%d",spare-shown);cv_text(224,172,text,cyan);}
    if(CV_FLASH_EFFECTS&&death_ink<0&&c->mode==CV_PLAY&&c->life_flash)
        cv_fill(0,0,256,128,cv_color(c->life_flash-1,false));

}
static void cv_render(const cavern_t *c){cv_render_with_ink(c,-1);}
static void cv_exit_flash(const cavern_t *c,unsigned attr){
    cv_render_with_ink(c,7);
    uint16_t ink=cv_color(attr&7,false),paper=cv_color((attr>>3)&7,false);
    for(int y=0;y<128;y++)for(int x=0;x<CV_W;x++)cv_pixels[y][x]=cv_pixels[y][x]?ink:paper;
}
#endif
