/* Offline website photography. No audio device, profile or save-file access.
 * Stage a combat encounter, advance it once, then freeze the native simulation.
 * Only the camera moves while the existing Vulkan renderer produces RGB/depth.
 * Output: raw RGB24. Full-size color on the left; quarter-size inverse depth
 * in the top-right corner. The rest of the right strip is black. */
#include "vulkan_renderer.h"
#include "ssa/native_game.h"
#include "ssa/pc_scene.h"
#include "ssa/enemy_balance.h"
#include "ssa/geometry.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <io.h>
#include <fcntl.h>
#define REQUIRE(x) do {if(!(x)){fprintf(stderr,"capture line %d: %s\n",__LINE__,#x);exit(1);}} while(0)
static int16_t s16(const uint8_t *p){return (int16_t)(p[0]|p[1]<<8);}
static int32_t fixed(double n){return (int32_t)llround(n*65536.0);}
typedef struct Scene {unsigned level,weapon,first_person,ticks;double x,y,heading,eye_height;const char *name;} Scene;
static const Scene scenes[]={
    {0,2,1,130,-3700,2048,16384,112,"herkat"},
    {3,6,0,100,-2100,768,49152,210,"compound"},
    {10,10,1,20,-192,-3220,32768,112,"fort"}
};
static void weapon_only(SsaNativeGame *g,uint8_t mask[38400]){
    SsaSpriteDispatch dispatch=g->sprites;SsaWeaponObject objects[84];
    uint8_t zero[14400]={0};uint16_t black[256]={0},white[256],a[38400],b[38400];
    for(unsigned i=0;i<84;++i){objects[i]=*g->sprites.objects[i];dispatch.objects[i]=&objects[i];
        if(i!=g->weapon.object.slot)objects[i].flags&=~UINT32_C(1);}
    REQUIRE(ssa_native_game_build_oam(g,&g->oam,&dispatch)==1);g->pc_weapon_separate=0;
    for(unsigned i=0;i<256;++i)white[i]=32767;
    REQUIRE(ssa_display_compose_gameplay(&g->registers,zero,sizeof zero,black,g->sprite_assets.palette,&g->oam,g->cache.tiles,sizeof g->cache.tiles,a,38400,200,0)>=0);
    REQUIRE(ssa_display_compose_gameplay(&g->registers,zero,sizeof zero,white,g->sprite_assets.palette,&g->oam,g->cache.tiles,sizeof g->cache.tiles,b,38400,200,0)>=0);
    unsigned visible=0;for(unsigned i=0;i<38400;++i){mask[i]=(uint8_t)(a[i]==b[i]);visible+=mask[i];}
    REQUIRE(visible>100);fprintf(stderr,"native first-person weapon %u: %u opaque source pixels\n",g->gameplay.weapon.current,visible);
}
#ifdef SSA_HERO_EXPORT
#include "export.inc"
#endif
int main(int argc,char **argv){
#ifdef SSA_HERO_EXPORT
    REQUIRE(argc==5);
    unsigned scene=(unsigned)atoi(argv[2]),frames=1,width=320,height=180;
    double amplitude=0;REQUIRE(scene<3);
#else
    REQUIRE(argc==7);
    unsigned scene=(unsigned)atoi(argv[2]),frames=(unsigned)atoi(argv[3]);
    unsigned width=(unsigned)atoi(argv[4]),height=(unsigned)atoi(argv[5]);
    double amplitude=atof(argv[6]);REQUIRE(scene<3&&frames>0&&width>=320&&height>=180&&width%8==0&&height%8==0);
#endif
    FILE *file=fopen(argv[1],"rb");uint8_t *rom=malloc(0x800000);SsaNativeGame *g=calloc(1,sizeof *g);
    REQUIRE(file&&rom&&g&&fread(rom,1,0x800000,file)==0x800000);fclose(file);
    const Scene *s=&scenes[scene];SsaNativeCarry carry={0};
    REQUIRE(ssa_native_game_init_campaign(g,rom,0x800000,s->level,1,NULL)==1);
    REQUIRE(ssa_native_game_carry_capture(&carry,g)==1);
    /* Only the original level-start loadout or a weapon actually placed in this
       map may be equipped. Pickups remain at their authored locations. */
    unsigned found=0;static const unsigned pickup[10]={0x24,0x20,0x21,0x22,0x25,0x23,0x29,0x27,0x28,0x26};
    for(unsigned i=0;i<g->plan.object_count;++i)if(g->plan.objects[i].entity.type==0xe1 && g->plan.objects[i].animation==pickup[s->weapon-1])++found;
    fprintf(stderr,"%s original loadout %x; selected weapon %u; authored weapon pickups %u\n",s->name,carry.inventory.weapons,s->weapon,found);
    REQUIRE((carry.inventory.weapons&(1u<<(s->weapon-1))) || found);
    carry.inventory.weapons|=(uint16_t)(1u<<(s->weapon-1));carry.inventory.health=200;
    if(!carry.inventory.ammo[s->weapon-1])carry.inventory.ammo[s->weapon-1]=20;
    carry.weapon=s->weapon;carry.third_person=!s->first_person;carry.alternate_weapons=1;
    REQUIRE(ssa_native_game_carry_apply(g,&carry)==1);
    SsaSettings settings=SSA_SETTINGS_DEFAULT;
    settings.jump_enabled=settings.thirdperson_enabled=settings.alternate_weapons=1;
    settings.surface_decals=settings.water_reflections=settings.mipmaps=settings.godrays=settings.sprite_shadows=1;
    settings.vulkan_antialiasing=settings.vulkan_anisotropic=settings.vulkan_ambient_occlusion=settings.vulkan_motion_blur=1;
    settings.keep_corpses=settings.alternate_balance=settings.weapon_bobbing=1;settings.hud_style=SSA_HUD_CLASSIC;
    settings.music_volume=settings.sound_volume=0;
    REQUIRE(ssa_native_game_apply_settings(g,&settings)==1);
    REQUIRE(ssa_native_game_balance(g,SSA_ENEMY_BALANCE_SE1,2,0)==1);
    SsaPlayerSpawn *player=&g->players[0];
    REQUIRE(ssa_world_remove(&g->world,&player->entity)==1);
    int sector=ssa_map_sector(&g->map,fixed(s->x),fixed(s->y));REQUIRE(sector>=0);
    double floor=s16(g->map.data+g->map.sectors+sector*20);
    player->entity.body.x=player->motion.x=fixed(s->x);player->entity.body.y=player->motion.y=fixed(s->y);
    player->entity.body.z=player->motion.z=fixed(floor);player->motion.movement.heading=(uint16_t)s->heading;
    player->motion.facing=(uint8_t)((unsigned)s->heading>>8);
    REQUIRE(ssa_world_insert(&g->world,&player->entity)==1);
    player->inventory.health=30000;g->hud_suppressed=1;
    g->player.view.third_person=(uint8_t)!s->first_person;
    ssa_pc_input_runtime_focus(&g->input_runtime,1);ssa_pc_input_runtime_enable(&g->input_runtime,1);
    double angle=s->heading*6.283185307179586/65536.0,fx=sin(angle),fy=cos(angle),rx=cos(angle),ry=-sin(angle);
    /* Enter this room through its original script adapter. All enemies are map
       actors or original encounter-script spawns; none are added or relocated. */
    REQUIRE(ssa_level_runtime_sector(&g->level_runtime,(unsigned)sector)>=0);
    /* The first courtyard's line trigger is crossed before this camera spot.
       Run that original encounter script, including its authored positions. */
    if(scene==0)REQUIRE(ssa_level_runtime_enqueue(&g->level_runtime,1)>=0);
    int32_t pickup_x[SSA_ENTITY_POOL_CAPACITY],pickup_y[SSA_ENTITY_POOL_CAPACITY];
    uint16_t pickup_animation[SSA_ENTITY_POOL_CAPACITY]={0};unsigned pickup_count=0;
    for(unsigned i=0;i<SSA_ENTITY_POOL_CAPACITY;++i)if(g->spawn.actors[i].owned && g->spawn.actors[i].entity.type==0xe1){
        pickup_animation[i]=g->spawn.actors[i].animation;pickup_x[i]=g->spawn.actors[i].entity.body.x;pickup_y[i]=g->spawn.actors[i].entity.body.y;++pickup_count;}
    for(unsigned tick=0;tick<s->ticks;++tick)REQUIRE(ssa_native_game_tick(g)==1);
    ssa_pc_input_runtime_button(&g->input_runtime,1,1);
    for(unsigned tick=0;tick<5;++tick)REQUIRE(ssa_native_game_tick(g)==1);
    REQUIRE(ssa_native_game_prepare_view(g)==1);
    for(unsigned i=0;i<SSA_ENTITY_POOL_CAPACITY;++i){const SsaScriptActor *a=&g->spawn.actors[i];
        if(pickup_animation[i])REQUIRE(a->owned && a->entity.type==0xe1 && a->animation==pickup_animation[i] && a->entity.body.x==pickup_x[i] && a->entity.body.y==pickup_y[i]);
        if(a->owned && a->entity.type>=0xcd && a->entity.type<=0xd8)fprintf(stderr,"authored enemy %x room %d at %d %d state %u\n",a->entity.type,a->entity.sector,a->entity.body.x/65536,a->entity.body.y/65536,a->activation.state);
    }
    fprintf(stderr,"PASS %u original pickup placements retained\n",pickup_count);
#ifdef SSA_HERO_EXPORT
    export_scene(g,s,argv[3],argv[4],pickup_count);
    ssa_native_game_free(g);free(g);free(rom);return 0;
#endif
    uint8_t weapon_mask[38400]={0};if(s->first_person)weapon_only(g,weapon_mask);
    SsaVulkanRenderer *vk=ssa_vulkan_open();REQUIRE(vk);SsaPcRenderer renderer={0};renderer.hardware=ssa_vulkan_backend(vk);
    REQUIRE(ssa_pc_renderer_resize(&renderer,width,height)==1);
    const unsigned depth_width=width/4,packed_width=width+depth_width;
    uint8_t *row=calloc(packed_width,3);REQUIRE(row);
    unsigned frozen_tick=g->frame_game.counter;uint32_t digest=ssa_native_game_arena_checksum(g);
    const double distance=s->first_person?650:240;
    const double target_x=s->x+fx*distance,target_y=s->y+fy*distance,target_z=floor+(s->first_person?96:54);
    const double eye_x=s->x-(s->first_person?0:fx*170+rx*200),eye_y=s->y-(s->first_person?0:fy*170+ry*200);
    const double dx=eye_x-target_x,dy=eye_y-target_y;
    _setmode(_fileno(stdout),_O_BINARY);
    for(unsigned frame=0;frame<frames;++frame){
        double phase=frames>1?(double)frame/frames:0;
        double orbit=sin(phase*6.283185307179586)*amplitude*(s->first_person?.24:1);
        double x=target_x+dx*cos(orbit)-dy*sin(orbit),y=target_y+dx*sin(orbit)+dy*cos(orbit);
        double z=floor+s->eye_height+sin(phase*6.283185307179586)*5;
        g->pc_camera.x=fixed(x);g->pc_camera.y=fixed(y);g->pc_camera.z=fixed(z);
        g->pc_camera.sector=(int16_t)ssa_map_sector(&g->map,fixed(x),fixed(y));REQUIRE(g->pc_camera.sector>=0);
        const uint8_t *camera_room=g->map.data+g->map.sectors+20*(unsigned)g->pc_camera.sector;
        REQUIRE(z>s16(camera_room) && z<s16(camera_room+2));
        g->pc_camera.heading=(uint16_t)(int)(atan2(target_x-x,target_y-y)*65536/6.283185307179586);
        g->render_pitch=(int)(atan2(target_z-z,hypot(target_x-x,target_y-y))*65536/6.283185307179586);
        REQUIRE((s->first_person?ssa_pc_renderer_draw(&renderer,g):ssa_pc_scene_draw(&renderer,g))==1);
        REQUIRE(ssa_pc_renderer_readback(&renderer)==1);
        REQUIRE(g->frame_game.counter==frozen_tick&&ssa_native_game_arena_checksum(g)==digest);
        for(unsigned yy=0;yy<height;++yy){
            for(unsigned xx=0;xx<width;++xx){size_t i=(size_t)yy*width+xx;uint32_t rgb=renderer.pixels[i];
                row[xx*3]=(uint8_t)(rgb>>16);row[xx*3+1]=(uint8_t)(rgb>>8);row[xx*3+2]=(uint8_t)rgb;
            }
            memset(row+width*3,0,depth_width*3);
            if(yy<height/4)for(unsigned xx=0;xx<depth_width;++xx){
                /* Average inverse depth inside each 4x4 footprint. Keep color
                   and depth in one frame so video decoding cannot desync them. */
                double sum=0;
                for(unsigned y=0;y<4;++y)for(unsigned x=0;x<4;++x){
                    double depth=renderer.depth[(size_t)(yy*4+y)*width+xx*4+x];
                    double scale=fmin((double)height/160,(double)width/240),left=(width-240*scale)/2;
                    int wx=(int)((xx*4+x+.5-left)/scale),wy=(int)((yy*4+y+.5)/scale);
                    unsigned screen=s->first_person && wx>=0 && wx<240 && wy>=0 && wy<160 && weapon_mask[wy*240+wx];
                    if(!screen && depth>.001&&depth<100000)sum+=fmin(255,64.0/depth*255);
                }
                unsigned value=(unsigned)(sum/16);
                row[(width+xx)*3]=row[(width+xx)*3+1]=row[(width+xx)*3+2]=(uint8_t)value;
            }
            REQUIRE(fwrite(row,1,packed_width*3,stdout)==packed_width*3);
        }
        if(!(frame%24))fprintf(stderr,"%s frame %u/%u; actors %llu, rays %llu, reflections %u\n",s->name,frame+1,frames,(unsigned long long)renderer.actor_pixels,(unsigned long long)renderer.godray_triangles,renderer.water.passes);
    }
    REQUIRE(!ssa_vulkan_validation_errors(vk));
    fprintf(stderr,"PASS frozen %s tick %u checksum %u graphics-mask %u\n",s->name,frozen_tick,digest,g->vulkan_features);
    free(row);ssa_pc_renderer_free(&renderer);ssa_vulkan_close(vk);ssa_native_game_free(g);free(g);free(rom);return 0;
}
