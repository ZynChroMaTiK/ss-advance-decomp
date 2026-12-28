/* Private ROM-differential access; never linked into the game. */
#include "../src/audio.c"
void ssa_test_modulation(const unsigned *in,int *out){
    SsaAudioTrack t={0};t.lfo_phase=in[0];t.lfo_speed=in[1];t.mod_depth=in[2];
    t.lfo_wait=in[3];t.modulation=signed8(in[4]);modulation_tick(&t);
    out[0]=(int)t.lfo_phase;out[1]=(int)t.lfo_wait;out[2]=t.modulation;
}
void ssa_test_modulation_controls(const int *in,int *out){
    SsaAudio a={0};SsaAudioVoice v={0};SsaAudioTrack *t=&a.players[0].tracks[0];unsigned l,r;
    t->volume=(unsigned)in[0];t->pan=(unsigned)in[1];t->mod_type=(unsigned)in[2];t->modulation=in[3];
    t->bend=in[4];t->bend_range=(unsigned)in[5];t->tune=in[6];v.velocity=(unsigned)in[7];
    voice_volume(&a,&v,&l,&r);out[0]=(int)l;out[1]=(int)r;out[2]=(int)(ssa_audio_track_pitch(t)*256);
}
int ssa_test_modulation_note(const uint8_t *rom,const unsigned *in,int *out){
    SsaAudio a={0};SsaAudioTrack *t=&a.players[0].tracks[0];
    if(ssa_audio_init(&a,rom,0x800000,24000)<0)return -1;
    t->bank=0x3e8fdc;t->voice=1;t->key=60;t->velocity=100;t->volume=100;t->pan=64;
    t->lfo_phase=in[0];t->modulation=signed8(in[1]);t->lfo_delay=in[2];
    if(start_note(&a,0,0,96,0)!=1)return -1;
    out[0]=(int)t->lfo_phase;out[1]=(int)t->lfo_wait;out[2]=t->modulation;return 1;
}
int ssa_test_modulation_command(unsigned command,unsigned arg,const unsigned *in,int *out){
    uint8_t sequence[3]={(uint8_t)command,(uint8_t)arg,0x81};
    SsaAudio a={0};SsaAudioTrack *t=&a.players[0].tracks[0];
    a.rom=sequence;a.rom_size=sizeof sequence;t->active=1;
    t->lfo_phase=in[0];t->lfo_speed=in[1];t->mod_depth=in[2];t->lfo_wait=in[3];t->modulation=signed8(in[4]);
    if(track_tick(&a,0,0)!=1)return -1;
    out[0]=(int)t->lfo_phase;out[1]=(int)t->lfo_wait;out[2]=t->modulation;return 1;
}
