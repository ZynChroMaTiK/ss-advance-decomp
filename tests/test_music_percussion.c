/* Compare the ROM rhythm identities with actual SoundFont output and the
 * Windows MIDI adapter's emitted messages. MIDI calls are captured, never sent
 * to a physical device. Source notes/samples are the user's local ROM and SF2. */
#include "ssa/audio.h"
#include "ssa/soundfont.h"
#include "ssa/music_instrument.h"
#include "../third_party/TinySoundFont/tsf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"percussion line%d: %s\n",__LINE__,#x);exit(1);}}while(0)

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../platform/win32/midi_win32.h"
static unsigned midi_on,midi_off,midi_key,midi_channel,midi_velocity,midi_closed;
static UINT WINAPI mock_count(void){return 1;}
static MMRESULT WINAPI mock_caps(UINT_PTR id,LPMIDIOUTCAPSW caps,UINT size){
    CHECK(id==0 && size==sizeof(*caps));memset(caps,0,size);
    wcscpy_s(caps->szPname,MAXPNAMELEN,L"Microsoft GS Wavetable Synth");return MMSYSERR_NOERROR;
}
static MMRESULT WINAPI mock_open(LPHMIDIOUT out,UINT id,DWORD_PTR callback,DWORD_PTR instance,DWORD flags){
    CHECK(id==0 && !callback && !instance && flags==CALLBACK_NULL);*out=(HMIDIOUT)(UINT_PTR)1;return MMSYSERR_NOERROR;
}
static MMRESULT WINAPI mock_short(HMIDIOUT device,DWORD message){
    unsigned status=message&255,key=(message>>8)&255,value=(message>>16)&255;
    CHECK(device==(HMIDIOUT)(UINT_PTR)1 && key<128 && value<128);
    if((status&0xf0)==0x90){++midi_on;midi_key=key;midi_channel=status&15;midi_velocity=value;}
    if((status&0xf0)==0x80)++midi_off;
    return MMSYSERR_NOERROR;
}
static MMRESULT WINAPI mock_reset(HMIDIOUT device){CHECK(device==(HMIDIOUT)(UINT_PTR)1);return MMSYSERR_NOERROR;}
static MMRESULT WINAPI mock_close(HMIDIOUT device){CHECK(device==(HMIDIOUT)(UINT_PTR)1);++midi_closed;return MMSYSERR_NOERROR;}
#define midiOutGetNumDevs mock_count
#define midiOutGetDevCapsW mock_caps
#define midiOutOpen mock_open
#define midiOutShortMsg mock_short
#define midiOutReset mock_reset
#define midiOutClose mock_close
#include "../platform/win32/midi_win32.c"
#undef midiOutGetNumDevs
#undef midiOutGetDevCapsW
#undef midiOutOpen
#undef midiOutShortMsg
#undef midiOutReset
#undef midiOutClose
#endif

static void *read_file(const char *path,size_t *size){
    FILE *f=fopen(path,"rb");long n;void *data;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);
    data=malloc((size_t)n);CHECK(data && fread(data,1,(size_t)n,f)==(size_t)n && !fclose(f));
    *size=(size_t)n;return data;
}
static uint32_t word(const uint8_t *p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static SsaAudioVoice rhythm(const uint8_t *rom,unsigned key){
    SsaAudioVoice v={0};const uint8_t *tone=rom+0x3e94bc+key*12;
    v.type=tone[0]&7;v.note=key;v.key=tone[1];v.duty=word(tone+4)&3;
    v.attack=tone[8];v.decay=tone[9];v.sustain=tone[10];v.release=tone[11];
    v.velocity=96;return v;
}
int main(int argc,char **argv){
    /* Reviewed source identities; see analysis/music-percussion-2026-12-24.md.
     * PCM entries28/29 never reach either alternate synthesizer. */
    static const unsigned expected[16]={42,46,38,36,40,35,50,45,38,50,45,40,35,76,49,50};
    size_t rom_size,sf_size;uint8_t *rom,*sf;SsaSoundFont *font;SsaAudioSynth synth;
    SsaAudioTrack t={0};unsigned key,pcm=0,psg=0;float stereo[2];
    CHECK(argc==3);rom=read_file(argv[1],&rom_size);sf=read_file(argv[2],&sf_size);
    CHECK(rom_size==0x800000 && rom[0x3e8fdc+127*12]==0x80 && word(rom+0x3e8fdc+127*12+4)==0x083e94bc);
    {SsaAudioVoice snare=rhythm(rom,32),crash=rhythm(rom,38);
        CHECK(snare.type==4 && snare.key==60 && snare.decay==1 && snare.sustain==1 && snare.release==1);
        CHECK(crash.type==4 && crash.key==90 && crash.decay==3 && !crash.sustain && !crash.release);
        t.voice=127;CHECK(ssa_music_instrument(&t,&snare).key==38);CHECK(ssa_music_instrument(&t,&crash).key==49);
    }
    font=ssa_soundfont_load(sf,sf_size,48000);CHECK(font);synth=ssa_soundfont_synth(font);
    t.voice=127;t.volume=105;t.pan=64;
#ifdef _WIN32
    SsaAudio *mix=calloc(1,sizeof(*mix));CHECK(mix && ssa_audio_init(mix,rom,rom_size,48000)==1);
    SsaWin32Midi *m=ssa_win32_midi_open(mix);CHECK(m && !m->error);SsaAudioSynth midi=ssa_win32_midi_synth(m);
#endif
    for(key=24;key<40;++key){
        SsaAudioVoice v=rhythm(rom,key);SsaMusicInstrument mapped=ssa_music_instrument(&t,&v);
        unsigned track=key-24,block,i;double energy=0;float direct[64];
        tsf *reference=tsf_load_memory(sf,(int)sf_size);CHECK(reference);
        CHECK(mapped.drum && mapped.key==(int)expected[track]);
        /* The resolved pitch is not the original rhythm-entry identity. */
        {SsaAudioVoice altered=v;altered.key=127;CHECK(ssa_music_instrument(&t,&altered).key==mapped.key);}
        tsf_set_output(reference,TSF_STEREO_INTERLEAVED,48000,-15.0f);CHECK(tsf_set_max_voices(reference,128));
        for(i=0;i<SSA_AUDIO_TRACKS;++i)CHECK(tsf_channel_set_presetindex(reference,(int)i,0));
        synth.reset(synth.context);CHECK(synth.note(synth.context,track,&t,&v)==1);
        if(v.type){
            CHECK(tsf_channel_set_bank_preset(reference,(int)track,128,0));
            CHECK(tsf_channel_set_volume(reference,(int)track,t.volume/127.0f));
            CHECK(tsf_channel_set_pan(reference,(int)track,t.pan/127.0f));
            CHECK(tsf_channel_note_on(reference,(int)track,(int)expected[track],v.velocity/127.0f));++psg;
        }else ++pcm;
        for(block=0;block<64;++block){
            tsf_render_float(reference,direct,32,0);
            for(i=0;i<32;++i){synth.sample(synth.context,stereo);
                for(unsigned c=0;c<2;++c){CHECK(fabs(stereo[c]-direct[2*i+c])<1e-7);energy+=stereo[c]*stereo[c];}
            }
        }
        CHECK(v.type?energy>0:energy==0);tsf_close(reference);
#ifdef _WIN32
        midi.reset(m);unsigned before=midi_on;CHECK(midi.note(m,track,&t,&v)==1);
        if(v.type)CHECK(midi_on==before+1 && midi_key==expected[track] && midi_channel==9 && midi_velocity==v.velocity);
        else CHECK(midi_on==before && m->keys[track]<0 && m->channels[track]<0);
#endif
    }
    CHECK(psg==14 && pcm==2);
    /* A PCM note retires the preceding percussion voice through TSF's existing
     * 10ms quick release. Compare that tail, then require complete silence. */
    {SsaAudioVoice v=rhythm(rom,32);float direct[64];tsf *reference=tsf_load_memory(sf,(int)sf_size);
        CHECK(reference);tsf_set_output(reference,TSF_STEREO_INTERLEAVED,48000,-15.0f);
        CHECK(tsf_set_max_voices(reference,128));CHECK(tsf_channel_set_bank_preset(reference,0,128,0));
        CHECK(tsf_channel_set_volume(reference,0,t.volume/127.0f));
        CHECK(tsf_channel_set_pan(reference,0,t.pan/127.0f));
        CHECK(tsf_channel_note_on(reference,0,38,v.velocity/127.0f));
        synth.reset(synth.context);CHECK(synth.note(synth.context,0,&t,&v)==1);
        tsf_channel_note_off(reference,0,38);tsf_channel_sounds_off_all(reference,0);
        v=rhythm(rom,28);CHECK(synth.note(synth.context,0,&t,&v)==1);
        for(unsigned block=0;block<64;++block){tsf_render_float(reference,direct,32,0);
            for(unsigned i=0;i<32;++i){synth.sample(synth.context,stereo);
                for(unsigned c=0;c<2;++c)CHECK(fabs(stereo[c]-direct[2*i+c])<1e-7);
                if(block>=16)CHECK(!stereo[0] && !stereo[1]);}}
        tsf_close(reference);}
#ifdef _WIN32
    /* Keys26/32 now share GM38. Releasing either track must not kill the
     * other track's snare, nor a simultaneous cymbal on another key. */
    {SsaAudioVoice v=rhythm(rom,26);unsigned off;
        midi.reset(m);CHECK(midi.note(m,0,&t,&v)==1);v=rhythm(rom,32);CHECK(midi.note(m,1,&t,&v)==1);
        v=rhythm(rom,38);CHECK(midi.note(m,2,&t,&v)==1);off=midi_off;
        midi.release(m,0);CHECK(midi_off==off && m->keys[1]==38 && m->keys[2]==49);
        midi.release(m,1);CHECK(midi_off==off+1 && m->keys[2]==49);
        v=rhythm(rom,28);off=midi_on;CHECK(midi.note(m,2,&t,&v)==1 && midi_on==off && m->keys[2]<0);
        midi.reset(m);for(unsigned i=0;i<16;++i)CHECK(m->keys[i]<0);
    }
    CHECK(ssa_win32_midi_close(m)==1 && midi_closed==1);free(mix);
#endif
    ssa_soundfont_free(font);free(rom);free(sf);
    printf("{\"result\":\"pass\",\"checks\":%u,\"psg_entries\":%u,\"pcm_entries_retained\":%u,\"physical_audio\":false",checks,psg,pcm);
#ifdef _WIN32
    printf(",\"midi_note_ons\":%u,\"midi_note_offs\":%u",midi_on,midi_off);
#endif
    puts("}");return 0;
}
