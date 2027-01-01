/* Requests are stack-owned and synchronous. The world's selected local player
 * is the observer; never change it or retain the borrowed world in App. */
typedef enum SceneView {SCENE_NATIVE,SCENE_PC} SceneView;
typedef struct SceneRenderRequest {
    SsaNativeGame *world;
    SceneView view;
    double alpha;
    uint64_t epoch;
    unsigned interpolate,fade_gain,fade_scale,fade_bias;
    const SsaUiOverlay *overlay;
} SceneRenderRequest;
static SceneRenderRequest scene_request(const App *a,SsaNativeGame *world,double alpha)
{
    SceneRenderRequest request={0};request.world=world;request.alpha=alpha;request.epoch=a->presentation_epoch;
    request.view=a->original_renderer || (world->players[world->local_player].motion.movement.flags&8)?SCENE_NATIVE:SCENE_PC;
    (void)session_fade(a,&request.fade_gain,&request.fade_scale);
    /* Waiting text is composed by the window; fade that completed CPU image. */
    if(a->arena && ssa_arena_info(a->arena).state!=SSA_ARENA_RUNNING)
        request.fade_gain=request.fade_scale=0;
    request.interpolate=(!a->smoke || a->smoke_presentation) && !a->startup_test;
    return request;
}
static int render_scene(App *a,const SceneRenderRequest *request)
{
    if(!request || !request->world || (request->view!=SCENE_NATIVE && request->view!=SCENE_PC))return 0;
    const SsaUiOverlay *overlay=achievement_layer(a,request->overlay);
    SsaNativeGame *game=request->world;RECT rect;unsigned w=a->render_width,h=a->render_height;
    if(request->view==SCENE_NATIVE){a->bitmap.bmiHeader.biWidth=240;a->bitmap.bmiHeader.biHeight=-160;
        if(ssa_native_game_draw(game)!=1)return 0;
        /* A checked co-op world is borrowed only during this call. WM_PAINT
         * uses the parked App buffer after the owner releases that world. */
        if(game!=a->game)memcpy(a->game->rgb888,game->rgb888,sizeof game->rgb888);
        if(overlay)ssa_ui_overlay_draw(overlay,a->game->rgb888,240,160);
        a->frame_source=DISPLAY_NATIVE;
    }else{
    if(ssa_native_game_prepare_view(game)<0)return 0;
    if(ssa_pc_renderer_interpolate(&a->renderer,
        request->interpolate?game:NULL,
        request->alpha,request->epoch)<0)return 0;
    if(!w){if(!GetClientRect(a->window,&rect))return 0;
        if(rect.right<=0 || rect.bottom<=0)return 1;
        w=(unsigned)rect.right;h=(unsigned)rect.bottom;}
    if(a->settings.aspect_ratio==SSA_ASPECT_GBA){int x,y,width,height;
        if(!ssa_ui_viewport((int)w,(int)h,240,160,&x,&y,&width,&height))return 0;
        w=(unsigned)width;h=(unsigned)height;
    }
    if(ssa_pc_renderer_resize(&a->renderer,w,h)<0){
        fprintf(stderr,"Could not allocate render resolution %ux%u.\n",w,h);return 0;}
    a->renderer.hardware=a->settings.renderer==SSA_RENDER_VULKAN?ssa_vulkan_backend(a->vulkan):NULL;
    a->renderer.color_only=1;
    a->renderer.device_present=a->renderer.hardware && ssa_vulkan_present_available(a->vulkan) && (!a->startup_test || a->smoke_presentation) &&
        (!a->smoke || a->smoke_presentation);
    a->renderer.device_fade_gain=request->fade_gain;
    a->renderer.device_fade_scale=request->fade_scale;
    a->renderer.device_fade_bias=request->fade_bias;
    a->renderer.overlay=overlay;
    SsaPcMotionView previous_motion=a->renderer.motion;
    if(ssa_pc_renderer_draw(&a->renderer,game)<0){
        if(a->renderer.hardware){
            fprintf(stderr,"Vulkan rendering failed; returning to software.\n");
            a->renderer.hardware=NULL;if(a->renderer.reflection)a->renderer.reflection->hardware=NULL;
            ssa_vulkan_close(a->vulkan);a->vulkan=NULL;a->settings.renderer=SSA_RENDER_SOFTWARE;
            if(a->menu){a->menu->settings.renderer=SSA_RENDER_SOFTWARE;a->menu->vulkan_available=0;}
            a->menu_notice="Vulkan unavailable; using Software.";a->menu_notice_ticks=300;
            if(ssa_pc_renderer_draw(&a->renderer,game)>0)goto rendered;
        }
        a->renderer.overlay=NULL;fprintf(stderr,"PC renderer rejected frame %lu.\n",(unsigned long)game->frame_game.counter);return 0;}
rendered:
    a->renderer.overlay=NULL;
    ++a->presentation_draws;
    if(previous_motion.valid && a->renderer.motion.valid && previous_motion.frame==a->renderer.motion.frame &&
       (memcmp(previous_motion.origin,a->renderer.motion.origin,sizeof previous_motion.origin) ||
        memcmp(previous_motion.axes,a->renderer.motion.axes,sizeof previous_motion.axes)))++a->presentation_blends;
    a->bitmap.bmiHeader.biWidth=(LONG)w;a->bitmap.bmiHeader.biHeight=-(LONG)h;
    a->frame_source=DISPLAY_PC;
    }
    /* Pause hit testing follows the completed live viewport after a resize. */
    if((a->arena && a->screen_active) || a->coop.confirm_leave){
        a->screen_width=(unsigned)a->bitmap.bmiHeader.biWidth;
        a->screen_height=(unsigned)-a->bitmap.bmiHeader.biHeight;
    }
    return 1;
}
