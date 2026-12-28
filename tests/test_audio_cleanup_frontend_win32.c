/* Share the driver fault harness; embed the actual launcher and its shutdown
 * helpers. No user profiles, installed assets or physical device are touched. */
#define main audio_fault_suite
#include "test_audio_cleanup_win32.c"
#undef main
#define wmain audio_cleanup_game_entry
#include "../platform/win32/game.c"
#undef wmain
int main(int argc,char **argv)
{
    static App a;size_t size;unsigned writes;
    CHECK(argc==3);CHECK(audio_fault_suite(argc,argv)==0);
    a.rom=read_file(argv[1],&size);a.rom_size=size;a.game=calloc(1,sizeof *a.game);CHECK(a.game);
    a.settings=(SsaSettings)SSA_SETTINGS_DEFAULT;a.settings.renderer=SSA_RENDER_SOFTWARE;
    a.render_width=320;a.render_height=240;a.mute=1;
    CHECK(ssa_native_game_init_campaign(a.game,a.rom,a.rom_size,0,1,NULL)==1);
    memset(&driver,0,sizeof driver);driver.audio=&a.audio;
    CHECK(ssa_win32_audio_open(&a.audio,a.rom,a.rom_size,0,1,0));
    SsaNativeAudioOps ops={ssa_win32_audio_play,ssa_win32_audio_stop,&a.audio,
        ssa_win32_audio_play_at,ssa_win32_audio_listen,ssa_win32_audio_move,ssa_win32_audio_music,ssa_win32_audio_source};
    CHECK(ssa_native_game_bind_audio(a.game,&ops)==1);
    CHECK(ssa_win32_audio_quiesce(&a.audio));
    driver.write_fail=4;driver.reset_fail=1;
    a.audio.headers[0].dwFlags=(a.audio.headers[0].dwFlags&~WHDR_INQUEUE)|WHDR_DONE;
    audio_service(&a);CHECK(a.audio.closing && a.audio.device && a.audio.last_error==MMSYSERR_ERROR);
    CHECK(a.audio.close_error==MMSYSERR_NOTSUPPORTED && !a.game->audio_ops.context);
    writes=driver.writes;unsigned resets=driver.resets;
    audio_service(&a);CHECK(driver.resets==resets && driver.writes==writes); /* Retry is throttled. */
    CHECK(screen_completion_music_finished(&a));CHECK(begin_menu(&a) && a.menu_active);
    CHECK(begin_story(&a,6) && a.story_active);CHECK(driver.writes==writes);
    CHECK(!audio_close_for_exit(&a));CHECK(a.rom && a.audio.mixer.loaded && a.audio.buffer_event && a.audio.thread);
    CHECK(driver.resets==resets+10); /* Exit is bounded; all resources retained. */
    clear_faults();a.audio_close_retry=0;audio_service(&a);released(&a.audio);
    CHECK(audio_close_for_exit(&a) && driver.closes==1 && driver.midi_closes==1);
    a.story_active=0;CHECK(begin_menu(&a));
    ssa_pc_renderer_free(&a.renderer);ssa_native_game_free(a.game);free(a.game);free(a.menu);free(a.story);free(a.rom);
    printf("{\"result\":\"pass\",\"checks\":%u,\"cases\":%u,\"frontend_silent_transitions\":3,\"bounded_exit_retries\":10}\n",(unsigned)checks,cases);
    return 0;
}
