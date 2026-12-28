#include "ssa/surface_decals.h"
#include "ssa/water.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"decal assets line%d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(int argc,char **argv){
    SsaSurfaceDecals a={0},b={0},repeat={0};uint16_t palette[256]={0};unsigned id,w,h,ink,bridges[8]={0};FILE *file=NULL,*layouts=NULL;
    CHECK(ssa_surface_decals_init(&a,palette,0)==1 && ssa_surface_decals_init(&b,palette,0)==1);
    CHECK(a.atlas==b.atlas);
    /* Full connected tiles must not carry a systematically darker frame.
     * Aggregate banks so genuine irregular deposits do not count as seams. */
    {unsigned border=0,inside=0,border_n=0,inside_n=0;
        for(unsigned bank=0;bank<SSA_SURFACE_DECAL_VARIATIONS;++bank)
            for(unsigned y=0;y<128;++y)for(unsigned x=0;x<128;++x){
                unsigned ink=a.atlas->masks[bank][SSA_SURFACE_STAIN_FULL][y*128+x]!=0;
                if(x<8 || x>=120 || y<8 || y>=120){border+=ink;++border_n;}
                if(x>=32 && x<96 && y>=32 && y<96){inside+=ink;++inside_n;}
            }
        unsigned left=border*inside_n,right=inside*border_n,difference=left>right?left-right:right-left;
        CHECK(difference<border_n*inside_n/16);
    }
    for(unsigned bank=0;bank<SSA_SURFACE_DECAL_VARIATIONS;++bank){
        const uint8_t *noise=a.atlas->masks[bank][SSA_SURFACE_NOISE_TILE];unsigned ink=0,neighbors=0,empty=0;
        for(unsigned y=0;y<128;++y)for(unsigned x=0;x<128;++x){unsigned at=y*128+x;
            if(x<2 || x>=126 || y<2 || y>=126)CHECK(!noise[at]);
            else if(noise[at]){++ink;neighbors+=noise[at-1] || noise[at+1] || noise[at-128] || noise[at+128];}
        }
        for(unsigned by=0;by<8;++by)for(unsigned bx=0;bx<8;++bx){unsigned count=0;
            for(unsigned y=0;y<16;++y)for(unsigned x=0;x<16;++x)count+=noise[(by*16+y)*128+bx*16+x]!=0;
            empty+=!count;
        }
        CHECK(ink>64 && ink<512 && neighbors>ink/6 && neighbors<ink*4/5 && empty>=8);
        for(unsigned other=0;other<bank;++other)CHECK(memcmp(noise,a.atlas->masks[other][SSA_SURFACE_NOISE_TILE],128*128));
    }
    if(argc>=3){layouts=fopen(argv[2],"wb");CHECK(layouts);}
    for(unsigned level=0;level<16;++level){
        CHECK(ssa_surface_decals_init(&b,palette,level)==1);
        CHECK(ssa_surface_decals_init(&repeat,palette,level)==1);
        CHECK(!memcmp(b.tiles,repeat.tiles,sizeof b.tiles) && !memcmp(b.variations,repeat.variations,sizeof b.variations));
        CHECK(memcmp(b.tiles[0],b.tiles[1],sizeof b.tiles[0]));
        if(layouts){CHECK(fwrite(b.tiles,1,sizeof b.tiles,layouts)==sizeof b.tiles);
            CHECK(fwrite(b.variations,1,sizeof b.variations,layouts)==sizeof b.variations);}
        for(unsigned surface=0;surface<2;++surface){unsigned counts[15]={0},wet=0,repeated=0,pairs=0;
            for(unsigned y=0;y<64;++y)for(unsigned x=0;x<64;++x){
                unsigned tile=b.tiles[surface][y*64+x],right=b.tiles[surface][y*64+((x+1)&63)],down=b.tiles[surface][((y+1)&63)*64+x];
                CHECK(tile<15);++counts[tile];
                CHECK(!!(b.connections[tile]&2)==!!(b.connections[right]&8));
                CHECK(!!(b.connections[tile]&4)==!!(b.connections[down]&1));
                unsigned corners=b.corners[tile],east=b.corners[right],south=b.corners[down];
                wet+=(corners&1)!=0;
                CHECK(!!(corners&2)==!!(east&1) && !!(corners&4)==!!(east&8));
                CHECK(!!(corners&8)==!!(south&1) && !!(corners&4)==!!(south&2));
                if(tile && tile<SSA_SURFACE_STAIN_TILES){
                    if(tile==right){++pairs;repeated+=b.variations[surface][y*64+x]==b.variations[surface][y*64+((x+1)&63)];}
                    if(tile==down){++pairs;repeated+=b.variations[surface][y*64+x]==b.variations[surface][((y+1)&63)*64+x];}
                    bridges[x&7]+=right && right<SSA_SURFACE_STAIN_TILES;
                    bridges[y&7]+=down && down<SSA_SURFACE_STAIN_TILES;}
            }
            for(unsigned tile=0;tile<15;++tile)CHECK(counts[tile]);
            CHECK(counts[0]+counts[14]>4096/2 && counts[0]+counts[14]<4096*7/8);
            /* Random region sizes must not flood or empty individual maps. */
            unsigned target=surface?16:20;
            CHECK(wet*100>=4096*(target-2) && wet*100<4096*(target+1));
            CHECK(pairs>0 && repeated==pairs);
            for(unsigned cell=0;cell<4096;++cell)CHECK(b.variations[surface][cell]==0);
            /* Retain variation beyond the old small stamp-block periods. */
            for(unsigned shift=8;shift<=32;shift*=2){unsigned changed_x=0,changed_y=0;
                for(unsigned y=0;y<64;++y)for(unsigned x=0;x<64;++x){
                    unsigned t=b.tiles[surface][y*64+x],tx=b.tiles[surface][y*64+((x+shift)&63)],ty=b.tiles[surface][((y+shift)&63)*64+x];
                    unsigned filled=t && t<SSA_SURFACE_STAIN_TILES;
                    changed_x+=filled!=(tx && tx<SSA_SURFACE_STAIN_TILES);
                    changed_y+=filled!=(ty && ty<SSA_SURFACE_STAIN_TILES);
                }
                CHECK(changed_x>4096/8 && changed_y>4096/8);
            }
        }
    }
    if(layouts)CHECK(!fclose(layouts));
    {unsigned low=bridges[0],high=bridges[0];
        for(unsigned phase=0;phase<8;++phase){printf("Layout bridges phase %u: %u\n",phase,bridges[phase]);
            if(bridges[phase]<low)low=bridges[phase];if(bridges[phase]>high)high=bridges[phase];}
        /* Stains must cross every old eight-tile block boundary without the
         * strong periodic bottleneck of independently placed stamp boxes. */
        CHECK(low*4>high*3);}
    if(argc>=2){file=fopen(argv[1],"wb");CHECK(file);}
    for(id=0;id<13;++id){uint8_t *pixels;size_t n,j;
        CHECK(ssa_decal_image_size(id,&w,&h,&ink)==1);n=(size_t)w*h;pixels=malloc(n);CHECK(pixels);
        CHECK(ssa_decal_image_export(&a,id,pixels,n)==1);
        for(j=0;j<n;++j)CHECK(pixels[j]<=ink);
        if(id>0 && id<8){uint8_t *shared=malloc(n);CHECK(shared);
            CHECK(ssa_decal_image_export(&a,0,shared,n)==1 && !memcmp(shared,pixels,n));free(shared);}
        if(id==9){uint8_t *shared=malloc(n);CHECK(shared);
            CHECK(ssa_decal_image_export(&a,8,shared,n)==1 && !memcmp(shared,pixels,n));free(shared);}
        if(id<8){CHECK(w==512 && h==512);
            for(j=0;j<128;++j)for(unsigned x=0;x<128;++x){
                CHECK(!pixels[j*w+x]);CHECK(!pixels[(384+j)*w+384+x]);}}
        CHECK(ssa_decal_image_export(&a,id,pixels,n-1)==-1);
        if(file && (id<4 || id>=8))CHECK(fwrite(pixels,1,n,file)==n);
        if(id<8){unsigned surface=id/4,bank=0;
            memset(pixels,1,n);a.images[bank]=pixels;
            for(unsigned side=0;side<2;++side){a.tiles[side][0]=1;a.variations[side][0]=(uint8_t)bank;
                CHECK(ssa_surface_decals_texel(&a,side,0,0)==255);}
            CHECK(ssa_surface_decals_texel(&a,surface,0,0)==255);
            CHECK(b.images[id]==NULL && a.atlas==b.atlas);a.images[bank]=NULL;
        }
        free(pixels);
    }
    CHECK(ssa_decal_image_size(13,&w,&h,&ink)==-1);
    {uint8_t glints[32*8],ripples[192*288];unsigned g=0,r=0;
        memset(glints,3,sizeof glints);memset(ripples,1,sizeof ripples);a.images[10]=glints;a.images[11]=ripples;
        for(unsigned tick=0;tick<256;tick+=6)for(int y=0;y<128;y+=2)for(int x=0;x<128;x+=2){
            int gv=ssa_water_glint(&a,x,y,1,tick),rv=ssa_water_ripple(&a,x,y,1,tick);
            CHECK(gv==0 || gv==3);CHECK(rv==0 || rv==1);g+=gv!=0;r+=rv!=0;
        }
        CHECK(g && r);a.images[10]=a.images[11]=NULL;
    }
    if(file)CHECK(!fclose(file));
    puts("PASS single stain/edge sets, legacy aliases and water sheets: dimensions, inks, empty tiles, sampling and shared-default isolation");return 0;
}
