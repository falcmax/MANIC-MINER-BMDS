/* Manic Miner configuration and persistent record; standard C stdio only. */
#ifndef MM_SETTINGS_H
#define MM_SETTINGS_H
#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#ifndef INTRO_VOLUME
#define INTRO_VOLUME 0.80f
#define GAME_VOLUME 0.20f
#define SFX_VOLUME 0.65f
#define AIR_SFX_VOLUME SFX_VOLUME
#endif
typedef struct { float intro,game,sfx,air; int music,deadzone; } mm_settings_t;
static mm_settings_t settings={INTRO_VOLUME,GAME_VOLUME,SFX_VOLUME,AIR_SFX_VOLUME,1,10000};
static char *mm_trim(char *p){while(isspace((unsigned char)*p))p++;char *e=p+strlen(p);while(e>p&&isspace((unsigned char)e[-1]))*--e=0;return p;}
static void mm_load_settings(const char *path)
{
    FILE *f=fopen(path,"r");if(!f)return;
    char line[160];unsigned n=0;
    while(fgets(line,sizeof line,f)){
        n++;
        if(!strchr(line,'\n')&&!feof(f)){int ch;while((ch=fgetc(f))!=EOF&&ch!='\n'){};continue;}
        char *comment=strchr(line,'#');if(comment)*comment=0;
        char *key=mm_trim(line);if(!*key)continue;
        char *eq=strchr(key,'=');if(!eq)goto invalid;
        *eq=0;key=mm_trim(key);char *v=mm_trim(eq+1),*end;
        errno=0;float x=strtof(v,&end);
        if(end==v||*mm_trim(end)||errno)goto invalid;
        float *dest=NULL;
        if(!strcmp(key,"intro"))dest=&settings.intro;
        else if(!strcmp(key,"game"))dest=&settings.game;
        else if(!strcmp(key,"sfx"))dest=&settings.sfx;
        else if(!strcmp(key,"air"))dest=&settings.air;
        if(dest){if(!(x>=0.0f&&x<=1.0f))goto invalid;*dest=x;continue;}
        if(!strcmp(key,"music")){if(x!=0&&x!=1)goto invalid;settings.music=(int)x;continue;}
        if(!strcmp(key,"pad_deadzone")){if(!(x>=4000&&x<=28000))goto invalid;settings.deadzone=(int)x;continue;}
invalid: fprintf(stderr,"[config] ignored line %u\n",n);
    }
    fclose(f);
}
static int mm_read_record(const char *path)
{
    FILE *f=fopen(path,"r");if(!f)return 0;
    char line[64];int result=0;
    if(fgets(line,sizeof line,f)&& (strchr(line,'\n')||feof(f))){
        char *p=mm_trim(line),*end;errno=0;long v=strtol(p,&end,10);
        if(end!=p&&!*mm_trim(end)&&!errno&&v>=0&&v<=INT_MAX)result=(int)v;
    }
    fclose(f);return result;
}
/* Two slots: write the lower record only; the highest valid copy remains
 * intact even if the SD write fails. No assumption about FAT rename semantics. */
static int mm_best_record(const char *a,const char *b){int x=mm_read_record(a),y=mm_read_record(b);return x>y?x:y;}
static bool mm_write_record(const char *a,const char *b,int score)
{
    int x=mm_read_record(a),y=mm_read_record(b);if(score<=x||score<=y)return true;
    const char *path=x<=y?a:b;FILE *f=fopen(path,"w");if(!f)return false;
    bool ok=fprintf(f,"%d\n",score)>0;if(fflush(f)!=0)ok=false;if(fclose(f)!=0)ok=false;
    return ok&&mm_read_record(path)==score;
}
#endif
