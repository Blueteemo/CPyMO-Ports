#ifdef CPYMO_MAC_LIBRARY_PREVIEW
#include "../../cpymo/cpymo_prelude.h"
#include "../../cpymo/cpymo_parser.h"
#include "../include/cpymo_backend_image.h"
#include "cpymo_import_sdl2.h"
#include <Accelerate/Accelerate.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern SDL_Renderer *renderer;
enum { slot_count=4, cache_limit=24*1024*1024, texture_limit=48*1024*1024 };
typedef struct {
    unsigned char *rgba;
    size_t size;
    Uint64 used;
    uint32_t w,h,dw,dh;
    int kind;
    char name[128];
} entry;
static entry cache[slot_count];
static size_t cache_bytes, live_bytes;
static Uint64 clock_seq;
static int enabled = -1;
typedef struct { float sx,sy; size_t bytes; } scale_info;
void cpymo_mac_sr_map(SDL_Texture *tex, SDL_Rect *r) {
    if (!tex) return;
    const scale_info *m=SDL_GetTextureUserData(tex);
    if (!m) return;
    const int right=(int)lroundf((r->x+r->w)*m->sx), bottom=(int)lroundf((r->y+r->h)*m->sy);
    r->x=(int)lroundf(r->x*m->sx); r->y=(int)lroundf(r->y*m->sy);
    r->w=right-r->x; r->h=bottom-r->y;
}


static unsigned char clamp(int v) { return v<0?0:(v>255?255:(unsigned char)v); }

static unsigned char *resample_rgba(const unsigned char *raw, int w, int h, int dw, int dh, bool portrait)
{
    size_t count=(size_t)w*h, dst_count=(size_t)dw*dh;
    unsigned char *src=malloc(count*4), *dst=malloc(dst_count*4);
    if (!src || !dst) { free(src); free(dst); return NULL; }
    for (size_t i=0;i<count;++i) {
        const unsigned char *p=raw+i*(portrait?4:3);
        unsigned a=portrait?p[3]:255;
        for (int c=0;c<3;++c) src[4*i+c]=(unsigned char)((p[c]*a+127)/255);
        src[4*i+3]=(unsigned char)a;
    }
    const vImage_Buffer s={src,(vImagePixelCount)h,(vImagePixelCount)w,(size_t)w*4};
    const vImage_Buffer d={dst,(vImagePixelCount)dh,(vImagePixelCount)dw,(size_t)dw*4};
    // Resampling applies the same spatial kernel to each channel, independent of byte order.
    vImage_Error err=vImageScale_ARGB8888(&s,&d,NULL,kvImageHighQualityResampling);
    free(src);
    if (err!=kvImageNoError) { free(dst); return NULL; }
    if (portrait) {
        for (size_t i=0;i<dst_count;++i) {
            unsigned char *p=dst+4*i; const unsigned a=p[3];
            if (a) for (int c=0;c<3;++c) p[c]=clamp((int)((p[c]*255+a/2)/a));
            else p[0]=p[1]=p[2]=0;
        }
    }
    // Resample only: additional sharpening made fine edges and compression artifacts more visible.
    return dst;
}

static entry *find_entry(cpymo_str name, int w, int h, int dw, int dh, int kind)
{
    if (name.len>=sizeof(cache[0].name)) return NULL;
    for (int i=0;i<slot_count;++i) {
        entry *e=&cache[i];
        if (e->rgba && e->w==(uint32_t)w && e->h==(uint32_t)h && e->kind==kind && e->dw==(uint32_t)dw && e->dh==(uint32_t)dh
            && strlen(e->name)==name.len && !memcmp(e->name,name.begin,name.len)) return e;
    }
    return NULL;
}

static void drop(entry *e)
{
    cache_bytes-=e->size; free(e->rgba); memset(e,0,sizeof(*e));
}

static entry *oldest(void)
{
    entry *e=&cache[0];
    for (int i=0;i<slot_count;++i) {
        if (!cache[i].rgba) return &cache[i];
        if (cache[i].used<e->used) e=&cache[i];
    }
    return e;
}

void cpymo_mac_sr_clear(void)
{
    for (int i=0;i<slot_count;++i) drop(&cache[i]);
}

void cpymo_mac_sr_release(SDL_Texture *tex)
{
    if (!tex) return;
    scale_info *m=SDL_GetTextureUserData(tex);
    if (m) { live_bytes-=m->bytes; free(m); }
}

bool cpymo_mac_sr_try(cpymo_backend_image *out,const void *raw,int w,int h,int kind,cpymo_str name)
{
    const bool portrait=kind!=0;
    if (enabled<0) {
        const char *option=getenv("CPYMO_SUPER_RESOLUTION");
        enabled = option && !strcmp(option,"auto");
    }
    if (!enabled || !renderer || w<2 || h<2 || w>1280 || h>1280 || (size_t)w*h>1048576) return false;
    float sx=1.0f, sy=1.0f;
    SDL_RenderGetScale(renderer,&sx,&sy);
    if (sx<1.10f || sy<1.10f) return false;
    // Above 2.5x the renderer handles the remaining scale; texture memory stays bounded.
    const float mx=fminf(sx,2.5f), my=fminf(sy,2.5f);
    const int dw=(int)lroundf(w*mx), dh=(int)lroundf(h*my);
    SDL_RendererInfo info;
    if (SDL_GetRendererInfo(renderer,&info) ||
        (info.max_texture_width && dw>info.max_texture_width) ||
        (info.max_texture_height && dh>info.max_texture_height)) return false;
    const size_t size=(size_t)dw*dh*4;
    if (size>texture_limit-live_bytes) return false;
    const Uint64 begin=SDL_GetPerformanceCounter();
    entry *e=find_entry(name,w,h,dw,dh,kind);
    const bool hit=(e!=NULL);
    unsigned char *pixels=e?e->rgba:resample_rgba(raw,w,h,dw,dh,portrait);
    if (!pixels) return false;

    // Upload does not consume the CPU copy; recent assets can reuse its resampling work.
    scale_info *m=malloc(sizeof(*m));
    if (!m) { if (!hit) free(pixels); return false; }
    *m=(scale_info){(float)dw/w,(float)dh/h,size};
    SDL_Texture *tex=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,dw,dh);
    if (!tex || SDL_UpdateTexture(tex,NULL,pixels,dw*4) ||
        SDL_SetTextureBlendMode(tex,SDL_BLENDMODE_BLEND) ||
        SDL_SetTextureScaleMode(tex,SDL_ScaleModeLinear) ||
        SDL_SetTextureUserData(tex,m)) {
        SDL_DestroyTexture(tex); free(m);
        if (!hit) free(pixels);
        return false;
    }
    live_bytes+=size;
    *out=(cpymo_backend_image)tex;
    if (hit) e->used=++clock_seq;
    else if (name.len<sizeof(cache[0].name) && size<=cache_limit) {
        while (cache_bytes+size>cache_limit) {
            entry *victim=NULL;
            for (int i=0;i<slot_count;++i)
                if (cache[i].rgba && (!victim || cache[i].used<victim->used)) victim=&cache[i];
            if (!victim) break;
            drop(victim);
        }
        e=oldest(); drop(e);
        e->rgba=pixels; e->size=size; e->w=w; e->h=h; e->dw=dw; e->dh=dh; e->kind=kind; e->used=++clock_seq;
        memcpy(e->name,name.begin,name.len); e->name[name.len]='\0';
        cache_bytes+=size;
    } else free(pixels);
    if (getenv("CPYMO_SR_TRACE")) {
        const double ms=(SDL_GetPerformanceCounter()-begin)*1000.0/SDL_GetPerformanceFrequency();
        fprintf(stderr,"[texture] %s %.*s %dx%d -> %dx%d %.2f ms (cache %.1f / live textures %.1f MiB)\n",
                hit?"warm":"cold",(int)name.len,name.begin,w,h,dw,dh,ms,cache_bytes/1048576.0,live_bytes/1048576.0);
    }
    return true;
}
#endif
