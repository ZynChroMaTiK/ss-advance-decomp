#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "vulkan_renderer.h"
#include <stdio.h>
#include <stdlib.h>
static unsigned checks,presents;
#define CHECK(x) do {++checks;if(!(x)){fprintf(stderr,"swapchain line %d: %s\n",__LINE__,#x);exit(1);}} while(0)
int main(void)
{
    WNDCLASSW type={0};type.lpfnWndProc=DefWindowProcW;type.hInstance=GetModuleHandleW(NULL);type.lpszClassName=L"SSA swapchain validation";
    CHECK(RegisterClassW(&type));
    HWND windows[2];for(unsigned i=0;i<2;++i){windows[i]=CreateWindowW(type.lpszClassName,L"Hidden swapchain check",WS_OVERLAPPEDWINDOW,
        0,0,641,379,NULL,NULL,type.hInstance,NULL);CHECK(windows[i]);}
    SsaVulkanRenderer *v=ssa_vulkan_open();CHECK(v);
    uint32_t *pixels=malloc(800*600*4);CHECK(pixels);
    for(unsigned frame=0;frame<48;++frame){unsigned width=frame%2?321:800,height=frame%2?217:600;
        HWND window=windows[(frame/12)%2];
        if(frame%6==0)CHECK(SetWindowPos(window,NULL,0,0,frame%12?801:641,frame%12?601:379,SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOMOVE));
        for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x)
            pixels[(size_t)y*width+x]=((x+frame)&255)<<16|((y+frame)&255)<<8|((x+y)&255);
        int ok=0;for(unsigned retry=0;retry<4 && !ok;++retry)ok=ssa_vulkan_present(v,window,pixels,width,height,(frame/6)&1);
        CHECK(ok==1);++presents;
        if(frame%8==0){ssa_vulkan_present_reset(v);HDC dc=GetDC(window);RECT rect;
            CHECK(dc && GetClientRect(window,&rect));FillRect(dc,&rect,(HBRUSH)GetStockObject(BLACK_BRUSH));CHECK(GdiFlush());ReleaseDC(window,dc);}
    }
    CHECK(!ssa_vulkan_validation_errors(v));ssa_vulkan_present_reset(v);
    for(unsigned i=0;i<2;++i)CHECK(DestroyWindow(windows[i]));
    ssa_vulkan_close(v);free(pixels);CHECK(UnregisterClassW(type.lpszClassName,type.hInstance));
    printf("{\"result\":\"pass\",\"checks\":%u,\"swapchain_presents\":%u,\"validation_errors\":0,\"hidden_windows\":2}\n",checks,presents);return 0;
}
