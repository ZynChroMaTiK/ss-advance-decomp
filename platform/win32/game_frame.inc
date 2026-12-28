/* A selected frame is borrowed only for this synchronous presentation/capture.
 * Never keep it across render, resize, map handoff or backend destruction. */
typedef struct DisplayFrame {
    DisplaySource source;
    const uint32_t *pixels;
    unsigned width,height,device_faded;
    SsaPcFrame pc;
} DisplayFrame;
typedef enum WindowPresenter {WINDOW_GDI,WINDOW_VULKAN} WindowPresenter;

static DisplaySource display_source(const App *a)
{return a->frame_source;}
static int display_frame(const App *a,DisplayFrame *out)
{
    DisplayFrame frame={0};
    if(a->bitmap.bmiHeader.biWidth<=0 || a->bitmap.bmiHeader.biHeight>=0)return 0;
    frame.source=display_source(a);frame.width=(unsigned)a->bitmap.bmiHeader.biWidth;
    frame.height=(unsigned)-(int64_t)a->bitmap.bmiHeader.biHeight;
    switch(frame.source){
    case DISPLAY_PC:
        if(ssa_pc_renderer_frame(&a->renderer,&frame.pc)!=1 || frame.pc.width!=frame.width || frame.pc.height!=frame.height)return 0;
        frame.pixels=frame.pc.pixels;frame.device_faded=frame.pc.device_faded;break;
    case DISPLAY_SCREEN:frame.pixels=a->screen_pixels;break;
    case DISPLAY_NETRICSA:frame.pixels=a->net_pixels;break;
    default:frame.pixels=a->game->rgb888;break;
    }
    if(!frame.pixels && frame.source!=DISPLAY_PC)return 0;
    *out=frame;return 1;
}
static int display_materialize(App *a,DisplayFrame *frame)
{
    if(frame->source==DISPLAY_PC){SsaPcFrame current;
        if(frame->pc.owner!=&a->renderer || ssa_pc_renderer_readback(&a->renderer)!=1 ||
           ssa_pc_renderer_frame(&a->renderer,&current)!=1 || !current.pixels ||
           current.width!=frame->width || current.height!=frame->height)return 0;
        frame->pc=current;frame->pixels=current.pixels;frame->device_faded=current.device_faded;
    }
    return frame->pixels!=NULL;
}
static int display_readback(App *a)
{DisplayFrame frame;return display_frame(a,&frame) && display_materialize(a,&frame);}
/* Convenience for existing CPU consumers, after display_readback when needed.
 * Returning NULL for a device-only frame prevents accidental stale CPU reads. */
static const uint32_t *display_pixels(const App *a)
{DisplayFrame frame;return display_frame(a,&frame)?frame.pixels:NULL;}
static WindowPresenter window_presenter(const App *a)
{
    /* The window presenter survives scene-renderer switches, including menus
     * composed on the CPU after a Vulkan gameplay frame. */
    return (a->settings.renderer==SSA_RENDER_VULKAN || a->swapchain_presents) &&
        (!a->startup_test || a->smoke_presentation) && (!a->smoke || a->smoke_presentation)?WINDOW_VULKAN:WINDOW_GDI;
}
