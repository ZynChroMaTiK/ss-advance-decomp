/* Private access for comparison with the owned ROM's CgbSound routine. */
#include "../src/audio.c"
void ssa_test_wave_envelope(const uint8_t *rom,const unsigned *in,unsigned *out){
    SsaAudio a={0};SsaAudioVoice *v=&a.voices[0];SsaAudioTrack *t=&a.players[0].tracks[0];unsigned l,r;
    a.rom=rom;a.wave_frame_counter=in[0];v->active=1;v->type=3;
    v->stage=in[1];v->envelope_level=in[2];v->envelope_wait=in[3];v->volume_goal=in[4];
    v->attack=in[5];v->decay=in[6];v->sustain=in[7];v->release=in[8];
    v->echo_volume=in[9];v->echo_length=in[10];t->volume=in[11];t->pan=in[12];v->velocity=in[13];
    voice_volume(&a,v,&l,&r);out[0]=l;out[1]=r;
    envelope_frame(&a);out[2]=a.wave_frame_counter;out[3]=v->active;
    out[4]=v->stage;out[5]=v->envelope_level;out[6]=v->envelope_wait;
    out[7]=v->volume_goal;out[8]=v->echo_length;
}
