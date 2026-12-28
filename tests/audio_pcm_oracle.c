/* Test-only access to the native sampled-instrument pitch path. */
#include "../src/audio.c"
uint32_t ssa_test_pcm_frequency(const uint8_t *rom,uint32_t frequency,unsigned key,unsigned fraction){
    SsaAudio a={0};a.rom=rom;return pcm_frequency(&a,frequency,key,fraction);
}
int ssa_test_pcm_note(const uint8_t *rom,unsigned bank,unsigned instrument,unsigned key,
    unsigned rate,unsigned count,const int *pitch,double *out){
    SsaAudio a={0};SsaAudioVoice *v;SsaAudioTrack *t;unsigned i;double l,r;
    if(ssa_audio_init(&a,rom,0x800000,rate)<0)return -1;
    t=&a.players[0].tracks[0];t->bank=bank;t->voice=instrument;
    t->key=key;t->velocity=100;t->volume=100;t->pan=64;
    if(start_note(&a,0,0,96,0)!=1)return -1;
    v=&a.voices[0];if(v->type)return -1;
    out[0]=v->frequency;out[1]=v->length;out[2]=v->loop;out[3]=v->looped;out[4]=v->key;
    for(i=0;i<count;++i){
        /* Exercise both cached pitch and changes, including signed bend,
         * fine tuning and the recovered sequence modulation result. */
        t->bend=pitch[i*3];t->bend_range=12;t->tune=pitch[i*3+1];t->modulation=pitch[i*3+2];
        (void)sample(&a,v,&l,&r);
        out[5+i*3]=v->step;out[6+i*3]=v->position;out[7+i*3]=v->pcm_pitch;
    }
    return 1;
}
