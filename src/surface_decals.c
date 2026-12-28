#include "ssa/surface_decals.h"
#include "ssa/plane_renderer.h"
#include "ssa/render_view.h"
#include "ssa/water.h"
#include "ssa/lava_decals.h"
#include <math.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <stdatomic.h>
#endif

static uint32_t hash(uint32_t n)
{n^=n>>16;n*=UINT32_C(0x7feb352d);n^=n>>15;n*=UINT32_C(0x846ca68b);return n^(n>>16);}
static unsigned smooth(unsigned t)
{return t*t*(768-2*t)/65536;}
/* Periodic noise gives connected ports identical detail on opposite edges. */
static unsigned noise(uint32_t seed,unsigned x,unsigned y,unsigned spacing)
{
    unsigned u=x*128*256/127,v=y*128*256/127,wrap=128/spacing-1;
    unsigned ix=(u/(spacing*256))&wrap,iy=(v/(spacing*256))&wrap;
    unsigned fx=smooth(u%(spacing*256)/spacing),fy=smooth(v%(spacing*256)/spacing);
    unsigned a=hash(seed+ix+iy*67)&4095,b=hash(seed+((ix+1)&wrap)+iy*67)&4095;
    unsigned c=hash(seed+ix+((iy+1)&wrap)*67)&4095,d=hash(seed+((ix+1)&wrap)+((iy+1)&wrap)*67)&4095;
    a=(a*(256-fx)+b*fx)/256;c=(c*(256-fx)+d*fx)/256;
    return (a*(256-fy)+c*fy)/256;
}
static unsigned error(uint16_t color,unsigned r,unsigned g,unsigned b)
{
    int dr=(int)(color&31)*1000-(int)r,dg=(int)((color>>5)&31)*1000-(int)g,db=(int)((color>>10)&31)*1000-(int)b;
    return (unsigned)(dr*dr)+(unsigned)(dg*dg)+(unsigned)(db*db);
}
static unsigned brightness(uint16_t color)
{return (color&31)*3+((color>>5)&31)*6+((color>>10)&31);}
typedef struct LayoutSite {int x,y;unsigned weight;} LayoutSite;
enum {LAYOUT_SITES=128,LAYOUT_PERIOD=64*256};
static unsigned layout_voronoi(const LayoutSite sites[LAYOUT_SITES],unsigned x,unsigned y)
{
    uint64_t nearest[2]={UINT64_MAX,UINT64_MAX};
    for(unsigned i=0;i<LAYOUT_SITES;++i){const LayoutSite *s=&sites[i];
        int dx=(int)x*256-s->x,dy=(int)y*256-s->y;
        /* Shortest displacement on the torus: the stored layout wraps
         * seamlessly, including regions whose sites straddle its borders. */
        if(dx>LAYOUT_PERIOD/2)dx-=LAYOUT_PERIOD;
        if(dx<-LAYOUT_PERIOD/2)dx+=LAYOUT_PERIOD;
        if(dy>LAYOUT_PERIOD/2)dy-=LAYOUT_PERIOD;
        if(dy<-LAYOUT_PERIOD/2)dy+=LAYOUT_PERIOD;
        uint64_t distance=(uint64_t)(dx*dx+dy*dy)*s->weight;
        if(distance<nearest[i&1])nearest[i&1]=distance;
    }
    /* Two competing sets of sites merge into irregular stained/clear areas.
     * Different weights bend the cell boundaries and vary region sizes;
     * using F2-F1 ridges here would instead draw a visible crack network. */
    uint64_t total=nearest[0]+nearest[1];
    return total?(unsigned)(nearest[0]*4095/total):2048;
}
static unsigned layout_corners(const uint8_t vertices[64*64],unsigned x,unsigned y)
{
    unsigned right=(x+1)&63,bottom=(y+1)&63;
    return vertices[y*64+x]|vertices[y*64+right]<<1|
        vertices[bottom*64+right]<<2|vertices[bottom*64+x]<<3;
}
/* The authored sheets contain all marching-squares pieces except diagonal
 * saddles. Resolve those by removing one wet vertex, never inventing artwork.
 * Each removal queues at most four cells; work is bounded by the vertex count. */
static void layout_saddles(uint8_t vertices[64*64],uint32_t seed)
{
    uint16_t queue[4096];uint8_t queued[4096];unsigned head=0,tail=0,count=4096;
    for(unsigned i=0;i<4096;++i){queue[i]=(uint16_t)i;queued[i]=1;}
    while(count){unsigned cell=queue[head],x=cell&63,y=cell>>6;
        head=(head+1)&4095;--count;queued[cell]=0;
        unsigned corners=layout_corners(vertices,x,y);
        if(corners!=5 && corners!=10)continue;
        unsigned diagonal=hash(seed^cell*UINT32_C(0x9e3779b9))&1;
        if(corners==5){x=(x+diagonal)&63;y=(y+diagonal)&63;}
        else{x=(x+!diagonal)&63;y=(y+diagonal)&63;}
        vertices[y*64+x]=0;
        for(unsigned dy=0;dy<2;++dy)for(unsigned dx=0;dx<2;++dx){
            unsigned neighbor=((y-dy)&63)*64+((x-dx)&63);
            if(!queued[neighbor]){queue[tail]=(uint16_t)neighbor;tail=(tail+1)&4095;++count;queued[neighbor]=1;}
        }
    }
}
static void build_layout(uint8_t vertices[64*64],uint32_t seed,unsigned ceiling)
{
    LayoutSite sites[LAYOUT_SITES];
    uint16_t values[64*64],histogram[4096]={0};unsigned x,y,cut=0,below=0;
    /* Sites have sub-cell positions across the whole domain, with no fixed
     * lattice, stamp boxes or one-site-per-grid-cell arrangement. Build only
     * at level initialization; rendering still samples the fixed tile atlas. */
    for(unsigned i=0;i<LAYOUT_SITES;++i){uint32_t key=hash(seed+i*UINT32_C(0x9e3779b9));
        sites[i].x=(int)(hash(key+17)&(LAYOUT_PERIOD-1));
        sites[i].y=(int)(hash(key+53)&(LAYOUT_PERIOD-1));
        sites[i].weight=128+(hash(key+97)&255);
    }
    for(y=0;y<64;++y)for(x=0;x<64;++x){
        unsigned value=layout_voronoi(sites,x,y);
        values[y*64+x]=(uint16_t)value;++histogram[value];
    }
    /* Sparse patches leave more clean surface and fewer repeated full tiles.
     * Corners sample the field directly instead of doubling square blocks. */
    unsigned empty=64*64*(ceiling?84u:80u)/100;
    while(cut<4095 && below+histogram[cut]<=empty)below+=histogram[cut++];
    for(y=0;y<64;++y)for(x=0;x<64;++x){
        unsigned cx=(x+(seed&63))&63,cy=(y+((seed>>8)&63))&63;
        vertices[y*64+x]=(uint8_t)(values[cy*64+cx]>=cut);
    }
    layout_saddles(vertices,seed);
}
static unsigned profile(int distance,unsigned radius)
{
    /* Broad stippled shoulder, including both convex and concave corners. */
    int value=(int)radius-distance;
    unsigned shoulder=radius<5500?radius:5500;
    return value<=0?0:value>=(int)shoulder?255:smooth((unsigned)value*256/shoulder);
}
/* Texture variations share their edge pixels. Fade their interior differences
 * in over16 texels so the selected tile remains compatible with every bank. */
static unsigned blend_weight(unsigned x,unsigned y)
{
    unsigned edge=x<127-x?x:127-x;
    if(y<edge)edge=y;
    if(127-y<edge)edge=127-y;
    return edge>=16?256:smooth(edge*16);
}
static unsigned tile_noise(uint32_t seed,unsigned bank,unsigned x,unsigned y,unsigned spacing,unsigned blend)
{
    unsigned shared=noise(seed,x,y,spacing);
    return bank?(shared*(256-blend)+noise(hash(seed+bank*1987),x,y,spacing)*blend)/256:shared;
}
static unsigned cell_index(int32_t x,int32_t y)
{
    return (((uint32_t)y>>7)&63)*64+(((uint32_t)x>>7)&63);
}
typedef struct StainGrain {unsigned deposit,threshold,contour;} StainGrain;
static StainGrain stain_grain(uint32_t seed,unsigned x,unsigned y)
{
    unsigned wx=x+128+noise(seed+11,x,y,32)*24/4095-12;
    unsigned wy=y+128+noise(seed+47,x,y,32)*24/4095-12;
    unsigned patches=(2*noise(seed+83,wx,wy,32)+noise(seed+131,wx,wy,16))/3;
    unsigned pores=patches<=1000?0:patches>=2900?255:smooth((patches-1000)*256/1900);
    /* The shared grain field wraps exactly, including its uncorrelated dust. */
    unsigned px=x==127?0:x,py=y==127?0:y;
    uint32_t grit=hash(seed+px+py*131);
    unsigned grain=(3*noise(seed+211,wx,wy,4)+(grit&4095))/4;
    StainGrain result;
    result.deposit=(144+noise(seed+173,wx,wy,16)*96/4095)*(144+pores*111/255)/255;
    result.threshold=(grit&0x7000)?grain*16:65535;
    result.contour=4000+noise(seed+257,wx,wy,32)*4100/4095;
    return result;
}
/* Small, uneven dust/grit deposits, not uniformly distributed single dots.
 * Bake scattered elliptical clusters with a few loose grains into each bank.
 * Transparent margins retain the empty tile's joining contract. */
static void build_noise_tile(uint8_t pixels[128*128],unsigned bank)
{
    uint32_t seed=hash(UINT32_C(0x736f696c)+bank*UINT32_C(0x9e3779b9));
    for(unsigned y=2;y<126;++y)for(unsigned x=2;x<126;++x)
        if(!(hash(seed^x*UINT32_C(0x27d4eb2d)^y*UINT32_C(0x165667b1))&1023))pixels[y*128+x]=255;
    for(unsigned i=0;i<28;++i){uint32_t key=hash(seed+i*UINT32_C(0x85ebca6b));
        int cx=8+(int)(hash(key+17)%112),cy=8+(int)(hash(key+53)%112);
        int rx=3+(int)(hash(key+97)%8),ry=2+(int)(hash(key+131)%6);
        if(hash(key+211)&1){int swap=rx;rx=ry;ry=swap;}
        unsigned diagonal=hash(key+173)&1;
        int limit=rx*rx*ry*ry*(diagonal?2:1);
        for(int dy=-11;dy<=11;++dy)for(int dx=-11;dx<=11;++dx){
            int x=cx+dx,y=cy+dy,u=diagonal?dx+dy:dx,v=diagonal?dy-dx:dy;
            int distance=u*u*ry*ry+v*v*rx*rx;
            if(x<2 || x>=126 || y<2 || y>=126 || distance>=limit)continue;
            uint32_t grain=hash(key^(unsigned)x*UINT32_C(0x27d4eb2d)^(unsigned)y*UINT32_C(0x165667b1));
            if((grain&255)<(unsigned)(8+40*(limit-distance)/limit)){
                pixels[y*128+x]=255;
                if(!((grain>>8)&7)){int delta=(grain&2048)?1:-1;
                    int nx=x+((grain&4096)?delta:0),ny=y+((grain&4096)?0:delta);
                    if(nx>=2 && nx<126 && ny>=2 && ny<126)pixels[ny*128+nx]=255;
                }
            }
        }
    }
}
/* One immutable atlas per process; only palette/layout data belongs to a level. */
static SsaSurfaceDecalAtlas shared_atlas;
static void build_atlas(SsaSurfaceDecalAtlas *atlas,const SsaSurfaceDecals *out)
{
    unsigned bank,variant,x,y;
    for(bank=0;bank<SSA_SURFACE_DECAL_VARIATIONS;++bank){uint32_t seed=hash(9);
        build_noise_tile(atlas->masks[bank][SSA_SURFACE_NOISE_TILE],bank);
        for(y=0;y<128;++y)for(x=0;x<128;++x){
            unsigned blend=blend_weight(x,y);
            StainGrain shared=stain_grain(hash(UINT32_C(0x7365616d)),x,y);
            /* Balance the common periodic field's port coverage with the
             * independent interiors; excess coverage reads as a dark grid. */
            shared.deposit=shared.deposit*15/16;
            unsigned edge=x<127-x?x:127-x;
            if(y<edge)edge=y;
            if(127-y<edge)edge=127-y;
            unsigned width=12+noise(seed+499,x,y,16)*20/4095;
            unsigned detail_blend=edge<2?0:edge>=width?256:smooth((edge-2)*256/(width-2));
            /* Broad, smooth contour variation bends exposed edges instead of
             * tracing the same almost-straight inset around every tile. Ports
             * still share exact samples across banks and opposite borders. */
            unsigned radius=3500+tile_noise(seed+107,bank,x,y,64,blend)*4600/4095;
            unsigned px=x==127?0:x,py=y==127?0:y;
            uint32_t point=px*UINT32_C(0x9e3779b9)^py*UINT32_C(0x85ebca6b)^seed;
            uint32_t speckle=hash(point+71);
            /* Unordered, tile-sized speckling avoids the old16x16 rank lattice
             * and its locally alternating checker pattern. Shared border
             * thresholds preserve exact joins between all texture banks. */
            if(bank && (hash(point+317)&255)<blend)speckle=hash(point+bank*UINT32_C(0x68e31da4));
            atlas->thresholds[bank][y*128+x]=(uint16_t)speckle;
            for(variant=1;variant<SSA_SURFACE_STAIN_TILES;++variant){
                unsigned connections=out->connections[variant],shape,strength;
                /* Shared borders and independent interiors use the same grain
                 * statistics. Select between them with an irregular transition;
                 * averaging noise values would change variance into a grid band.
                 * All of this is baked once, never sampled by the renderer. */
                uint32_t detail=hash(UINT32_C(0x73746169)+bank*7193+variant*1987);
                StainGrain local=stain_grain(detail,x,y);
                StainGrain grain=(hash(point+detail+997)&255)<detail_blend?local:shared;
                unsigned contour=(radius*(256-detail_blend)+local.contour*detail_blend)/256;
                int qx=0,qy=0;
                /* One rounded outside corner or one broad edge. A connected
                 * side stays full width: there are no narrow center ports. */
                if(!(connections&SSA_SURFACE_STAIN_WEST) && x<96)qx=96-(int)x;
                if(!(connections&SSA_SURFACE_STAIN_EAST) && x>31)qx=(int)x-31;
                if(!(connections&SSA_SURFACE_STAIN_NORTH) && y<96)qy=96-(int)y;
                if(!(connections&SSA_SURFACE_STAIN_SOUTH) && y>31)qy=(int)y-31;
                shape=profile(qx*qx+qy*qy,contour);
                if(variant>=5 && variant<=8){
                    /* Concave pieces cut a rounded bite out of one corner.
                     * Their edge profiles match the adjacent broad edges. */
                    unsigned missing=15^out->corners[variant];
                    int cx=(missing&9)?(int)x:127-(int)x;
                    int cy=(missing&3)?(int)y:127-(int)y;
                    /* A radial cut removes the diagonal crease from the old
                     * max-axis approximation. Integer radii keep the two-color
                     * atlas stable; at either boundary this is the edge profile. */
                    int cut=96-(int)sqrt((double)(cx*cx+cy*cy));
                    if(cut<0)cut=0;
                    shape=profile(cut*cut,contour);
                }
                strength=shape*grain.deposit/255;
                /* Loose grains feather the exposed perimeter; correlated
                 * deposits take over gradually toward the stain interior. */
                unsigned grain_blend=256*shape*shape/(255*255);
                unsigned threshold=((uint16_t)speckle*(256-grain_blend)+grain.threshold*grain_blend)/256;
                /* Bake the whole feather and mottled interior into two-color
                 * pixels. Do not saturate low coverage into solid fills. */
                atlas->masks[bank][variant][y*128+x]=
                    threshold<strength*257?255:0;
                if(variant<=4 && atlas->masks[bank][variant][y*128+x]){
                    /* Trim convex pieces to a circular arc centered on their
                     * filled corner. Subtracting the 31-texel inset preserves
                     * both connected edge profiles exactly. Intersect with the
                     * original ink so rounding cannot add specks or dark rims. */
                    int dx=(connections&SSA_SURFACE_STAIN_WEST)?(int)x:127-(int)x;
                    int dy=(connections&SSA_SURFACE_STAIN_NORTH)?(int)y:127-(int)y;
                    int cut=(int)sqrt((double)(dx*dx+dy*dy))-31;
                    if(cut<0)cut=0;
                    unsigned rounded=profile(cut*cut,contour);
                    unsigned coverage=rounded*grain.deposit/255;
                    unsigned feather=256*rounded*rounded/(255*255);
                    unsigned limit=((uint16_t)speckle*(256-feather)+grain.threshold*feather)/256;
                    if(limit>=coverage*257)atlas->masks[bank][variant][y*128+x]=0;
                }
            }
        }
    }
}
#ifdef _WIN32
static INIT_ONCE atlas_once=INIT_ONCE_STATIC_INIT;
static BOOL CALLBACK initialize_atlas(PINIT_ONCE once,PVOID context,PVOID *unused)
{
    (void)once;(void)unused;build_atlas(&shared_atlas,context);return TRUE;
}
static void ensure_atlas(const SsaSurfaceDecals *d)
{InitOnceExecuteOnce(&atlas_once,initialize_atlas,(void *)d,NULL);}
#else
static atomic_uint atlas_state=ATOMIC_VAR_INIT(0);
static void ensure_atlas(const SsaSurfaceDecals *d)
{
    unsigned expected=0;
    if(atomic_load_explicit(&atlas_state,memory_order_acquire)==2)return;
    if(atomic_compare_exchange_strong_explicit(&atlas_state,&expected,1,memory_order_acq_rel,memory_order_acquire)){
        build_atlas(&shared_atlas,d);atomic_store_explicit(&atlas_state,2,memory_order_release);
    }else while(atomic_load_explicit(&atlas_state,memory_order_acquire)!=2){}
}
#endif
int ssa_surface_decals_init(SsaSurfaceDecals *out,const uint16_t palette[256],unsigned level)
{
    static const uint8_t links[SSA_SURFACE_DECAL_TILES]={0,6,12,9,3,15,15,15,15,14,13,11,7,15,0};
    static const uint8_t diagonal[SSA_SURFACE_DECAL_TILES]={0,4,8,1,2,14,13,11,7,12,9,3,6,15,0};
    unsigned surface,x,y,c,i;
    uint8_t vertices[64*64],lookup[16]={0};
    if(!out || !palette || level>=16)return -1;
    memset(out,0,sizeof(*out));out->seed=hash(level+87);out->level=level;
    memcpy(out->connections,links,sizeof links);memcpy(out->corners,diagonal,sizeof diagonal);
    for(i=1;i<SSA_SURFACE_STAIN_TILES;++i)lookup[diagonal[i]]=(uint8_t)i;
    for(surface=0;surface<2;++surface){uint32_t seed=out->seed^(surface?UINT32_C(0x12343):0);
        build_layout(vertices,seed,surface);
        for(y=0;y<64;++y)for(x=0;x<64;++x){
            unsigned corners=layout_corners(vertices,x,y),tile=lookup[corners];
            if(corners && !tile)return -1; /* Only authored, corner-matched pieces. */
            out->tiles[surface][y*64+x]=(uint8_t)tile;
        }
        for(y=0;y<64;++y)for(x=0;x<64;++x)
            if(!out->tiles[surface][y*64+x] && hash(seed+x*613+y*1987)%4==0)
                out->tiles[surface][y*64+x]=SSA_SURFACE_NOISE_TILE;
        /* The sole artwork bank is zero, initialized by memset above. */
    }
    ensure_atlas(out);out->atlas=&shared_atlas;
    for(c=0;c<256;++c){unsigned color=palette[c]&0x7fff;
        /* One fixed darker shade per original surface color. Preserve
         * fractional targets until matching the chapter's original palette. */
        unsigned gain=940,r=(color&31)*gain;
        unsigned g=((color>>5)&31)*gain,b=((color>>10)&31)*gain;
        unsigned red=color&31,green=(color>>5)&31,blue=(color>>10)&31;
        unsigned best_error=UINT32_MAX,best=c;
        out->water_floor[c]=(uint8_t)(blue>=red+4 && blue>=green+4);
        out->lava_floor[c]=(uint8_t)(level>=6 && level<12 && c==35);
        {unsigned chosen=1,closest=UINT32_MAX;
            for(i=1;i<256;++i){unsigned e=error(palette[i],31000,31000,31000);
                if(e<closest){closest=e;chosen=i;}}
            out->lava_inks[0][c]=(uint8_t)chosen;
            out->lava_inks[1][c]=(uint8_t)ssa_water_light(palette,c);
            out->lava_inks[2][c]=(uint8_t)c;}
        /* Caesar's Palace: the U.M.T floor (sectors43/44/62) is blue stone,
         * not water. Keep the material dry in every shading path. */
        if(level==11 && c==36)out->water_floor[c]=0;
        /* The Forum of Mars blue floor (sector21) is also dry stone. */
        if(level==6 && c==130)out->water_floor[c]=0;
        /* A6% target can quantize back to the surface itself. Require real
         * contrast so dark ceilings and every solid floor receive the art. */
        if(c)for(i=1;i<256;++i)if(brightness(palette[i])<brightness((uint16_t)color)){
            unsigned d=error(palette[i],r,g,b);if(d<best_error){best_error=d;best=i;}}
        /* A black plane has no darker palette entry; use its closest distinct
         * opaque shade rather than silently losing all decal detail. */
        if(c && best==c)for(i=1;i<256;++i)if((palette[i]&0x7fff)!=color){
            unsigned d=error(palette[i],r,g,b);if(d<best_error){best_error=d;best=i;}}
        out->shades[c]=(uint8_t)best;
    }
    out->loaded=1;return 1;
}
uint8_t ssa_surface_decals_texel(const SsaSurfaceDecals *d,unsigned surface,int32_t x,int32_t y)
{
    unsigned cell,tile,bank;
    if(!d || d->loaded!=1 || surface>1)return 0;
    cell=cell_index(x,y);tile=d->tiles[surface][cell];bank=d->variations[surface][cell];
    if(d->images[bank])return d->images[bank][(tile/4*128+((unsigned)y&127))*512+tile%4*128+((unsigned)x&127)]?255:0;
    return d->atlas->masks[bank][tile][((unsigned)y&127)*128+((unsigned)x&127)];
}
unsigned ssa_surface_stain_legacy_tile(unsigned tile)
{
    static const uint8_t cells[SSA_SURFACE_DECAL_TILES]={0,9,23,16,5,46,45,43,39,31,27,21,13,47,48};
    return tile<SSA_SURFACE_DECAL_TILES?cells[tile]:0;
}
int ssa_decal_image_size(unsigned id,unsigned *w,unsigned *h,unsigned *ink)
{
    if(id>=13 || !w || !h || !ink)return -1;
    *ink=id<10?1:3;
    *w=id<8?512:id<10?256:id==10?32:id==11?192:1024;
    *h=id<8?512:id<10?256:id==10?8:id==11?288:512;
    return 1;
}
int ssa_decal_image_export(const SsaSurfaceDecals *d,unsigned id,uint8_t *pixels,size_t n)
{
    unsigned w,h,ink,x,y;
    if(!d || !d->loaded || !pixels || ssa_decal_image_size(id,&w,&h,&ink)!=1 || n!=(size_t)w*h)return -1;
    if(id<8)id=0; /* Old bank IDs alias the retained shared artwork. */
    if(id==9)id=8; /* Wall-contact stains are shared by both surfaces too. */
    if(id==8){const uint8_t *art=d->images[8]?d->images[8]:d->images[9];
        if(art){for(y=0;y<h;++y)memcpy(pixels+y*w,art+(y%32)*w,w);return 1;}}
    if(d->images[id]){memcpy(pixels,d->images[id],n);return 1;}
    if(id>=8)return ssa_water_decal_export(id,pixels,n);
    for(y=0;y<h;++y)for(x=0;x<w;++x)
        pixels[y*w+x]=(y/128)*4+x/128>=SSA_SURFACE_DECAL_TILES?0:
            (uint8_t)(d->atlas->masks[id%4][(y/128)*4+x/128][(y%128)*128+x%128]!=0);
    return 1;
}
uint8_t ssa_surface_decals_sample(const SsaSurfaceDecals *d,unsigned ceiling,uint8_t color,double wx,double wy,double distance)
{
    int32_t tx,ty;unsigned x,y,coverage,threshold;
    if(!d || d->loaded!=1 || ceiling>1 || !color || !(distance>=0 && distance<1536) ||
       !(wx>-2147483648.0 && wx<2147483648.0 && wy>-2147483648.0 && wy<2147483648.0))return color;
    if(!ceiling && (d->water_floor[color] || d->lava_floor[color]==1))return color;
    wx/=2;wy/=2;tx=(int32_t)wx;ty=(int32_t)wy;if(wx<tx)--tx;if(wy<ty)--ty;
    x=(unsigned)tx&127;y=(unsigned)ty&127;
    if(!ssa_surface_decals_texel(d,ceiling,tx,ty))return color;
    coverage=65536;
    if(distance>768){double fade=(1536-distance)/768;coverage=(unsigned)(coverage*fade*fade*(3-2*fade));}
    if(coverage==65536)return d->shades[color];
    threshold=d->atlas->thresholds[d->variations[ceiling][cell_index(tx,ty)]][y*128+x];
    return threshold<coverage?d->shades[color]:color;
}
uint8_t ssa_surface_decals_sample_plane(const SsaSurfaceDecals *d,unsigned ceiling,uint8_t color,
    double x,double y,double height,double distance)
{
    if(!ceiling && ssa_lava_surface(d,color,x,y))return ssa_lava_sample(d,color,x,y,height,distance);
    if(d && ssa_surface_edge_decal(d->edge_scene,d,ceiling,color,x,y,height,distance))return d->shades[color];
    return ssa_surface_decals_sample(d,ceiling,color,x,y,distance);
}
uint8_t ssa_surface_decals_sample_cached(const SsaSurfaceDecals *d,SsaSurfaceSampleCache *cache,
    unsigned ceiling,uint8_t color,double x,double y,double height,double distance)
{
    int hit;SsaSurfaceSample *entry=ssa_surface_sample_slot(cache,x,y,height,distance,ceiling,color,&hit);
    uint8_t result;if(hit)return (uint8_t)entry->value;
    result=ssa_surface_decals_sample_plane(d,ceiling,color,x,y,height,distance);
    if(entry)entry->value=result;
    return result;
}
int ssa_surface_decals_reference(const SsaSurfaceDecals *d,const SsaPlanePool *pool,const SsaRenderCamera *camera,uint8_t *fb,size_t capacity)
{
    unsigned i;double eye,sine,cosine,cx,cy;
    if(!d || !d->loaded || !pool || pool->count>SSA_PLANE_LIMIT || !camera || !fb || capacity<14400)return -1;
    eye=camera->z/65536.0;sine=-camera->sine/65536.0;cosine=camera->cosine/65536.0;
    cx=camera->x/65536.0;cy=camera->y/65536.0;
    for(i=0;i<pool->count;++i){const SsaPlane *p=&pool->records[i];int x,y;unsigned ceiling=p->height>eye;
        if(!p->color || p->min_x>p->max_x)continue;
        if(!ceiling && ssa_surface_decals_liquid(d,(uint8_t)p->color,p->height))continue;
        if(p->min_x<0 || p->max_x>=120)return -1;
        for(x=p->min_x;x<=p->max_x;++x){unsigned top=p->top[x+1],bottom=p->bottom[x+1];
            if(top==255 || top>bottom)continue;
            if(bottom>=120)return -1;
            for(y=(int)top;y<=(int)bottom;++y){double distance=(eye-p->height)*(0x55b05a/65536.0)*1.5/(y+0.5-60);
                double lateral=(x+0.5-60)/(0x55b05a/65536.0),wx=cx+(sine+cosine*lateral)*distance,wy=cy+(cosine-sine*lateral)*distance;
                fb[y*120+x]=ssa_surface_decals_sample_plane(d,ceiling,(uint8_t)p->color,wx,wy,p->height,distance);
            }
        }
    }
    return 1;
}
