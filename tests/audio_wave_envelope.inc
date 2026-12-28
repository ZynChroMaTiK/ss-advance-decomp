/* Render-path regression: a silent sustained wave must remain recoverable.
 * CgbSound refreshes sustain on its countdown, not on every64Hz tick. */
static void wave_envelope_fixture(const uint8_t *rom){
    static const unsigned rates[]={8000,22050,24000,44100,48000,96000};
    static const uint8_t sequence[]={0xbd,1,0xbe,0,0xcf,60,127,0xb0,0xb2,7,0xf0,0x7f,8};
    uint8_t *copy=malloc(0x800000);SsaAudio *a=malloc(sizeof(*a)),*b=malloc(sizeof(*b));
    int16_t *whole=malloc(32000*sizeof(*whole)),*chunks=malloc(32000*sizeof(*chunks));
    unsigned r,n;uint32_t header;
    CHECK(copy && a && b && whole && chunks);memcpy(copy,rom,0x800000);
    header=read32(copy+0x3e99d0+0x73*8)-0x08000000;
    copy[header]=1;put32(copy+header+4,0x083e8fdc);put32(copy+header+8,0x087ff000);
    memcpy(copy+0x7ff000,sequence,sizeof sequence);
    for(r=0;r<6;++r){unsigned frame=rates[r]/60,energy=0;SsaAudioVoice held;
        memset(a,0,sizeof(*a));CHECK(ssa_audio_init(a,copy,0x800000,rates[r])==1);
        CHECK(ssa_audio_play(a,0x73)==1);
        CHECK(a->voices[0].type==3 && a->voices[0].active && a->voices[0].stage==2);
        CHECK(a->voices[0].envelope_level==0 && a->voices[0].envelope_wait==6);
        a->players[0].tracks[0].volume=127;*b=*a;
        /* Six frames consume the wait. Their interleaved64Hz ticks cannot
         * refresh a wave's level. The seventh frame restores its DAC level. */
        CHECK(ssa_audio_render(a,whole,frame*6)==1);
        CHECK(a->voices[0].active && a->voices[0].envelope_level==0 && a->voices[0].envelope_wait==0);
        for(n=0;n<frame*6*2;++n)CHECK(whole[n]==0);
        CHECK(ssa_audio_render(a,whole+frame*12,frame)==1);
        CHECK(a->voices[0].envelope_level==15 && a->notes==1);
        for(n=frame*12;n<frame*14;++n)energy|=whole[n]!=0;
        CHECK(energy);
        for(n=0;n<frame*7;){unsigned count=frame*7-n;if(count>113)count=113;
            CHECK(ssa_audio_render(b,chunks+n*2,count)==1);n+=count;}
        CHECK(!memcmp(whole,chunks,frame*14*sizeof(*whole)) && !memcmp(a->voices,b->voices,sizeof a->voices));
        CHECK(ssa_audio_music(a,4,0)==1);held=a->voices[0];
        CHECK(ssa_audio_render(a,whole,frame*7)==1 && !memcmp(&held,&a->voices[0],sizeof held));
        CHECK(ssa_audio_music(a,5,0)==1 && ssa_audio_render(a,whole,frame)==1);
        CHECK(a->voices[0].active && a->notes==1 && !a->errors);
    }
    free(whole);free(chunks);free(a);free(b);free(copy);
}
