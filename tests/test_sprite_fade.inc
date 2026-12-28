static void sprite_fade_raster(void){
    SsaActorAssets *assets=calloc(1,sizeof *assets);CHECK(assets);uint8_t texels[256];memset(texels,7,sizeof texels);
    SsaActorImage image={0};image.width=image.height=16;image.pixels=texels;
    assets->loaded=1;assets->resources[4].count=1;assets->resources[4].images=&image;
    assets->reciprocal[4096]=assets->reciprocal[6144]=4096u<<8;
    SsaActorProjection p={0};p.animation=4;p.frame_flags=1;p.x=p.y=p.left=8;p.width=p.height=p.clipped_width=16;p.scale=65536;
    int16_t clips[34];for(unsigned i=0;i<17;++i){clips[2*i]=0;clips[2*i+1]=120;}
    uint8_t fb[14400],plain[14400];uint16_t depth[14400];memset(plain,83,sizeof plain);
    CHECK(ssa_actor_raster_draw(assets,&p,clips,32,plain,sizeof plain)==1);
    for(unsigned fade=0;fade<256;++fade){memset(fb,83,sizeof fb);for(unsigned i=0;i<14400;++i)depth[i]=999;
        CHECK(ssa_actor_raster_draw_fade(assets,&p,clips,32,fb,sizeof fb,fade)==1 &&
            ssa_actor_raster_depth_fade(assets,&p,clips,32,depth,14400,27,fade)==1);
        if(!fade)CHECK(!memcmp(fb,plain,sizeof fb));
        for(unsigned y=0;y<120;++y)for(unsigned x=0;x<120;++x){unsigned visible=x>=8 && x<24 && y>=8 && y<24 && ssa_sprite_fade_visible(fade,x,y);
            CHECK(fb[y*120+x]==(visible?7:83) && depth[y*120+x]==(visible?27:999));}
    }
    p.width=p.clipped_width=17;memset(fb,83,sizeof fb);
    CHECK(ssa_actor_raster_draw_fade(assets,&p,clips,34,fb,sizeof fb,255)==-1);
    for(unsigned i=0;i<14400;++i)CHECK(fb[i]==83);
    free(assets);
}
