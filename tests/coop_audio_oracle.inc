#ifndef SSA_TEST_COOP_AUDIO_ORACLE
#define SSA_TEST_COOP_AUDIO_ORACLE
#include "ssa/audio.h"
/* Optional oracle bank for the replacement integration gate. Production sessions
 * independently admit the bank from their ZIP; no environment lookup in product. */
static SsaSoundBank test_original_sounds;
static unsigned test_original_sounds_loaded;
static void test_original_sounds_free(void){ssa_sound_bank_free(&test_original_sounds);}
static int test_audio_init(SsaAudio *m,const uint8_t *rom,size_t size,unsigned rate){
    if(!test_original_sounds_loaded){
#ifdef _WIN32
        const wchar_t *path=_wgetenv(L"SSA_TEST_ORIGINAL_SOUNDS");
#else
        const char *path=getenv("SSA_TEST_ORIGINAL_SOUNDS");
#endif
        if(path && *path){FILE *f=open_input(path);long n;uint8_t *data;
            CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=SSA_SOUND_BANK_MAX);rewind(f);
            data=malloc((size_t)n);CHECK(data && fread(data,1,(size_t)n,f)==(size_t)n);fclose(f);
            CHECK(ssa_sound_bank_load(&test_original_sounds,data,(size_t)n,SSA_SOUND_TARGETS)==1);free(data);
            CHECK(atexit(test_original_sounds_free)==0);
        }
        test_original_sounds_loaded=1;
    }
    int result=ssa_audio_init(m,rom,size,rate);
    if(result==1 && test_original_sounds.storage)ssa_audio_set_sound_bank(m,&test_original_sounds);
    return result;
}
#define ssa_audio_init test_audio_init
#endif
