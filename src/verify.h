/* Standalone smoke test: exercises the imported descriptors on the target.
 * No audio/window, no SD writes. Does not attempt to solve the caverns. */
#ifndef MM_VERIFY_H
#define MM_VERIFY_H
static const char *cv_verify_state(const cavern_t *c)
{
    const cv_room_t *r=cv_room(c);
    if(c->x<0||c->x+CV_PLAYER_W>CV_W||c->y<0||c->y+CV_PLAYER_H>128)return "Willy outside playfield";
    if(c->mode<CV_PLAY||c->mode>CV_BONUS)return "invalid mode";
    if(c->air<0||c->air>cv_initial_air(c))return "invalid air";
    if(c->keys&~cv_key_mask(r))return "invalid item mask";
    if(c->score<0||c->best<c->score||c->lives<0)return "invalid score/lives";
    for(int y=0;y<CV_ROWS;y++)for(int x=0;x<CV_COLS;x++)
        if(c->map[y][x]>CV_EXTRA||c->crumble[y][x]>CV_CRUMBLE_STEPS)return "invalid tile";
    for(unsigned i=0;i<r->guard_count;i++)
        if(c->guardians[i].x<0||c->guardians[i].x>=CV_W||
           (c->guardians[i].dir!=1&&c->guardians[i].dir!=-1))return "invalid horizontal guardian";
    for(unsigned i=0;i<r->vertical_count;i++)
        if(c->vertical[i].x<0||c->vertical[i].x>=CV_W||c->vertical[i].y<0||
           c->vertical[i].y>=128||c->vertical[i].phase>=8)return "invalid vertical guardian";
    return NULL;
}
static uint32_t cv_verify_hash(uint32_t hash)
{
    cv_death_ink=-1;
    for(unsigned y=0;y<CV_H;y++)for(unsigned x=0;x<CV_W;x++){
        hash^=cv_pixels[y][x];hash*=UINT32_C(16777619);
    }
    return hash;
}
static int cv_verify_all(void)
{
    unsigned failures=0;
    cv_init_rooms();
    puts("[verify] 20 caverns; demo + deterministic gameplay smoke test; no record writes");
    for(unsigned i=0;i<CV_LEVEL_COUNT;i++){
        cavern_t c={0};cv_new_game(&c);c.level=i;cv_reset_room(&c);
        const cv_room_t *r=cv_room(&c);
        const char *error=NULL;unsigned deaths=0,exits=0;
        uint32_t hash=UINT32_C(2166136261),rng=UINT32_C(0x9e3779b9)^i;
        if(!r->name||!*r->name||!r->tiles||!r->items||!r->portal||!r->guard_frames||
           cv_item_count(r)<1||cv_item_count(r)>5||r->guard_count>CV_MAX_GUARDS||
           r->vertical_count>CV_MAX_VERTICAL||r->portal_x<0||r->portal_x+16>CV_W||
           r->portal_y<0||r->portal_y+16>128)error="invalid descriptor";
        if(!error){
            c.demo=true;
            for(unsigned k=0;k<256;k++){
                cv_demo_step(&c);
                if((error=cv_verify_state(&c)))break;
                if(c.mode!=CV_PLAY||c.keys||c.score||c.lives!=3){error="demo changed gameplay state";break;}
                if(k%16==0){cv_render(&c);hash=cv_verify_hash(hash);}
            }
        }
        if(!error){
            cv_new_game(&c);c.level=i;cv_reset_room(&c);
            unsigned buttons=0;
            for(unsigned k=0;k<2048;k++){
                if(k%12==0){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;buttons=(rng%3u==0?0:rng%3u==1?CV_LEFT:CV_RIGHT)|((rng&16u)?CV_JUMP:0);}
                cv_step(&c,buttons,false);
                if((error=cv_verify_state(&c)))break;
                if(k%16==0){cv_render(&c);hash=cv_verify_hash(hash);}
                if(c.mode==CV_DEAD){deaths++;if(c.lives==0)c.lives=3;cv_finish_death(&c);}
                else if(c.mode==CV_BONUS){cv_bonus_consume(&c,c.air);exits++;cv_reset_room(&c);}
            }
        }
        if(error){printf("[FAIL] %02u %s: %s\n",i+1,r->name,error);failures++;}
        else printf("[OK] %02u %-32s H=%u V=%u deaths=%u exits=%u hash=%08lx\n",i+1,r->name,r->guard_count,r->vertical_count,deaths,exits,(unsigned long)hash);
    }
    printf("[verify] %u/%u passed. Not a solvability test.\n",(unsigned)CV_LEVEL_COUNT-failures,(unsigned)CV_LEVEL_COUNT);
    return failures?1:0;
}
#endif
