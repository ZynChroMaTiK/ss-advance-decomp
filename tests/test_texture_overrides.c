#include "ssa/texture_overrides.h"
#include "ssa/pc_renderer.h"
#include "../src/preview_digest.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"texture overrides line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *read_file(const char *path,size_t *size){FILE *f=fopen(path,"rb");long n;uint8_t *p;
    CHECK(f);CHECK(!fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);p=malloc((size_t)n);CHECK(p);
    CHECK(fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
static uint32_t texture_hash(const SsaNativeGame *g){uint32_t h=0;unsigned f,i,m;
    for(f=0;f<2;++f)for(m=0;m<3;++m){const SsaTextureArchive *a=&g->textures.families[f].archives[m];
        for(i=0;i<a->count;++i){const SsaTextureImage *im=&a->images[i];h=h*31+ssa_preview_crc32(im->pixels,(size_t)im->width*im->height);}}
    return h;}
int main(int argc,char **argv){size_t size,rom_size,i;uint8_t *zip,*rom,before[32],after[32];SsaTextureOverrides p={0};
    SsaNativeGame *a=calloc(1,sizeof(*a)),*b=calloc(1,sizeof(*b));SsaPcRenderer ra={0},rb={0};
    unsigned level,m,j;uint32_t unchanged;SsaTextureImage descriptors[121][3];
    CHECK(argc>=3 && a && b);zip=read_file(argv[2],&size);rom=read_file(argv[1],&rom_size);ssa_preview_sha256(rom,rom_size,before);
    for(i=3;i<(size_t)argc;++i){size_t n;uint8_t *bad=read_file(argv[i],&n);
        CHECK(ssa_texture_overrides_load(&p,bad,n,rom,rom_size)==-1 && !p.loaded && !p.storage);free(bad);}
    for(i=0;i<size;i+=8191)CHECK(ssa_texture_overrides_load(&p,zip,i,rom,rom_size)==-1 && !p.storage);
    rom[0]^=1;CHECK(ssa_texture_overrides_load(&p,zip,size,rom,rom_size)==-1);rom[0]^=1;
    CHECK(ssa_texture_overrides_load(&p,zip,size,rom,rom_size)==1);CHECK(p.count>=2);
    /* The loaded package owns its payload; no archive buffer is retained. */
    memset(zip,0,size);free(zip);level=p.family?6:0;
    CHECK(ssa_native_game_init_campaign(a,rom,rom_size,level,1,NULL)==1);
    CHECK(ssa_native_game_init_campaign(b,rom,rom_size,level,1,NULL)==1);
    unchanged=texture_hash(b);
    for(j=0;j<p.count;++j)for(m=0;m<3;++m)descriptors[j][m]=*ssa_texture_assets_image(&b->textures,p.family,p.records[j].index,m);
    /* Wrong-family and late/busy application make no writes. */
    b->level=p.family?0:6;CHECK(ssa_texture_overrides_apply(&p,b)==0 && texture_hash(b)==unchanged);b->level=level;
    b->arena_mode=1;CHECK(ssa_texture_overrides_apply(&p,b)==-1);b->arena_mode=0;
    b->room_preview=1;CHECK(ssa_texture_overrides_apply(&p,b)==-1);b->room_preview=0;
    b->world.query_active=1;CHECK(ssa_texture_overrides_apply(&p,b)==-1);b->world.query_active=0;
    b->frame_game.counter=1;CHECK(ssa_texture_overrides_apply(&p,b)==-1);b->frame_game.counter=0;
    /* A later metadata mismatch rejects the whole batch before copying record0. */
    p.records[1].name[0]^=1;CHECK(ssa_texture_overrides_apply(&p,b)==-1 && texture_hash(b)==unchanged);p.records[1].name[0]^=1;
    CHECK(ssa_texture_overrides_apply(&p,b)==1 && texture_hash(b)!=unchanged);
    CHECK(ssa_native_game_arena_checksum(a)==ssa_native_game_arena_checksum(b));
    for(j=0;j<p.count;++j){const uint8_t *pixels=p.records[j].pixels;
        for(m=0;m<3;++m){const SsaTextureImage *im=ssa_texture_assets_image(&b->textures,p.family,p.records[j].index,m);size_t n=(size_t)im->width*im->height;
            CHECK(!memcmp(im,&descriptors[j][m],sizeof(*im)));CHECK(!memcmp(im->pixels,pixels,n));pixels+=n;}}
    ssa_texture_overrides_free(&p);
    CHECK(ssa_pc_renderer_resize(&ra,480,320)==1 && ssa_pc_renderer_resize(&rb,480,320)==1);
    for(i=0;i<60;++i){
        CHECK(ssa_native_game_tick(a)==1 && ssa_native_game_tick(b)==1);
        CHECK(ssa_native_game_arena_checksum(a)==ssa_native_game_arena_checksum(b));
        CHECK(!memcmp(a->palette_effect.colors,b->palette_effect.colors,sizeof(a->palette_effect.colors)));
        if(i==0 || i==59){CHECK(ssa_native_game_draw(a)==1 && ssa_native_game_draw(b)==1);
            CHECK(ssa_pc_renderer_draw(&ra,a)==1 && ssa_pc_renderer_draw(&rb,b)==1);
            CHECK(ra.wall_pixels && rb.wall_pixels);CHECK(memcmp(ra.pixels,rb.pixels,480*320*4));}
    }
    ssa_preview_sha256(rom,rom_size,after);CHECK(!memcmp(before,after,32));
    printf("PASS: %s original wall overrides, 60 paired native frames, unchanged gameplay hashes/palettes/ROM, stable descriptors, all mips, visible rendering changes and atomic rejection\n",level?"Rome":"Egypt");
    ssa_pc_renderer_free(&ra);ssa_pc_renderer_free(&rb);ssa_native_game_free(a);ssa_native_game_free(b);free(a);free(b);free(rom);return 0;
}
