/* WSI is optional and independent of offscreen rendering. The current CPU
 * HUD/effect composition is uploaded once; future GPU composition can reuse
 * this swapchain without changing its window, resize or semaphore ownership. */
void ssa_vulkan_present_reset(SsaVulkanRenderer *v)
{
    if(!v || !v->device)return;
    if(v->swapchain || v->present_ready){
        if(V(DeviceWaitIdle)(v->device)!=VK_SUCCESS)v->failed=1;
        v->render_pending=v->present_pending=0;
    }
    for(unsigned i=0;i<v->present_count;++i)if(v->present_ready && v->present_ready[i])
        V(DestroySemaphore)(v->device,v->present_ready[i],NULL);
    free(v->present_images);free(v->present_ready);v->present_images=NULL;v->present_ready=NULL;
    if(v->swapchain)V(DestroySwapchainKHR)(v->device,v->swapchain,NULL);
    v->swapchain=VK_NULL_HANDLE;v->present_count=v->present_width=v->present_height=0;
}
static int present_target(SsaVulkanRenderer *v,HWND window,unsigned width,unsigned height,unsigned vsync)
{
    VkSurfaceCapabilitiesKHR caps;VkBool32 supported=VK_FALSE;
    VkSwapchainCreateInfoKHR create={VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    VkSemaphoreCreateInfo semaphore={VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    if(window!=v->present_window){
        ssa_vulkan_present_reset(v);
        if(v->surface)V(DestroySurfaceKHR)(v->instance,v->surface,NULL);v->surface=VK_NULL_HANDLE;
        VkWin32SurfaceCreateInfoKHR surface={VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR};
        surface.hinstance=GetModuleHandleW(NULL);surface.hwnd=window;
        OK(V(CreateWin32SurfaceKHR)(v->instance,&surface,NULL,&v->surface));v->present_window=window;
    }
    OK(V(GetPhysicalDeviceSurfaceSupportKHR)(v->physical,v->family,v->surface,&supported));if(!supported)return 0;
    OK(V(GetPhysicalDeviceSurfaceCapabilitiesKHR)(v->physical,v->surface,&caps));
    if(!(caps.supportedUsageFlags&VK_IMAGE_USAGE_TRANSFER_DST_BIT))return 0;
    if(caps.currentExtent.width!=UINT32_MAX){width=caps.currentExtent.width;height=caps.currentExtent.height;}
    else {
        if(width<caps.minImageExtent.width)width=caps.minImageExtent.width;
        if(width>caps.maxImageExtent.width)width=caps.maxImageExtent.width;
        if(height<caps.minImageExtent.height)height=caps.minImageExtent.height;
        if(height>caps.maxImageExtent.height)height=caps.maxImageExtent.height;
    }
    if(!width || !height)return 0;
    if(v->swapchain && v->present_width==width && v->present_height==height && v->present_vsync==vsync)return 1;
    ssa_vulkan_present_reset(v);
    uint32_t count=0;OK(V(GetPhysicalDeviceSurfaceFormatsKHR)(v->physical,v->surface,&count,NULL));
    if(!count)return 0;
    VkSurfaceFormatKHR *formats=malloc((size_t)count*sizeof(*formats));if(!formats)return 0;
    VkResult result=V(GetPhysicalDeviceSurfaceFormatsKHR)(v->physical,v->surface,&count,formats);int found=0;
    if(result==VK_SUCCESS)for(uint32_t i=0;i<count;++i)
        if((formats[i].format==VK_FORMAT_B8G8R8A8_UNORM || formats[i].format==VK_FORMAT_UNDEFINED) && formats[i].colorSpace==VK_COLOR_SPACE_SRGB_NONLINEAR_KHR){found=1;break;}
    free(formats);if(!found)return 0;
    VkFormatProperties format;V(GetPhysicalDeviceFormatProperties)(v->physical,VK_FORMAT_B8G8R8A8_UNORM,&format);
    if((format.optimalTilingFeatures&(VK_FORMAT_FEATURE_BLIT_SRC_BIT|VK_FORMAT_FEATURE_BLIT_DST_BIT))!=(VK_FORMAT_FEATURE_BLIT_SRC_BIT|VK_FORMAT_FEATURE_BLIT_DST_BIT))return 0;
    create.presentMode=VK_PRESENT_MODE_FIFO_KHR;
    if(!vsync && V(GetPhysicalDeviceSurfacePresentModesKHR)(v->physical,v->surface,&count,NULL)==VK_SUCCESS && count){
        VkPresentModeKHR *modes=malloc((size_t)count*sizeof(*modes));
        if(modes && V(GetPhysicalDeviceSurfacePresentModesKHR)(v->physical,v->surface,&count,modes)==VK_SUCCESS)
            for(uint32_t i=0;i<count;++i)if(modes[i]==VK_PRESENT_MODE_IMMEDIATE_KHR){create.presentMode=modes[i];break;}
        free(modes);
    }
    create.surface=v->surface;create.minImageCount=caps.minImageCount+1;
    if(caps.maxImageCount && create.minImageCount>caps.maxImageCount)create.minImageCount=caps.maxImageCount;
    create.imageFormat=VK_FORMAT_B8G8R8A8_UNORM;create.imageColorSpace=VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    create.imageExtent=(VkExtent2D){width,height};create.imageArrayLayers=1;create.imageUsage=VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    create.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE;create.preTransform=caps.currentTransform;
    create.compositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if(!(caps.supportedCompositeAlpha&create.compositeAlpha)){
        create.compositeAlpha=(VkCompositeAlphaFlagBitsKHR)(caps.supportedCompositeAlpha&(~caps.supportedCompositeAlpha+1));}
    create.clipped=VK_TRUE;
    OK(V(CreateSwapchainKHR)(v->device,&create,NULL,&v->swapchain));
    OK(V(GetSwapchainImagesKHR)(v->device,v->swapchain,&v->present_count,NULL));
    if(!v->present_count)return 0;
    v->present_images=calloc(v->present_count,sizeof(*v->present_images));v->present_ready=calloc(v->present_count,sizeof(*v->present_ready));
    if(!v->present_images || !v->present_ready)return 0;
    OK(V(GetSwapchainImagesKHR)(v->device,v->swapchain,&v->present_count,v->present_images));
    for(unsigned i=0;i<v->present_count;++i)OK(V(CreateSemaphore)(v->device,&semaphore,NULL,&v->present_ready[i]));
    if(!v->acquired)OK(V(CreateSemaphore)(v->device,&semaphore,NULL,&v->acquired));
    v->present_width=width;v->present_height=height;v->present_vsync=vsync;return 1;
}
static int present_frame(SsaVulkanRenderer *v,const uint32_t *pixels,unsigned width,unsigned height)
{
    if(pixels){if(!wait_pending(v))return 0;}
    else if(!wait_fence(v,v->present_fence,&v->present_pending))return 0;
    unsigned index;VkResult result=V(AcquireNextImageKHR)(v->device,v->swapchain,UINT64_MAX,v->acquired,VK_NULL_HANDLE,&index);
    if(result==VK_ERROR_OUT_OF_DATE_KHR){ssa_vulkan_present_reset(v);return 2;}
    if(result!=VK_SUCCESS && result!=VK_SUBOPTIMAL_KHR)return 0;
    unsigned suboptimal=result==VK_SUBOPTIMAL_KHR;
    size_t bytes=(size_t)width*height*4;
    if(pixels){
        if(!target_size(v,width,height) || !buffer_size(v,&v->upload,bytes,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,BUFFER_UPLOAD))return 0;
        memcpy(v->upload.mapped,pixels,bytes);v->timing.present_upload_bytes+=bytes;
    }
    OK(V(ResetCommandPool)(v->device,v->present_pool,0));VkCommandBufferBeginInfo begin_info={VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin_info.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;OK(V(BeginCommandBuffer)(v->present_commands,&begin_info));
    VkImageMemoryBarrier barriers[2]={{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER},{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER}};
    for(unsigned i=0;i<2;++i){barriers[i].oldLayout=VK_IMAGE_LAYOUT_UNDEFINED;barriers[i].newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barriers[i].srcQueueFamilyIndex=barriers[i].dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        barriers[i].subresourceRange=(VkImageSubresourceRange){VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};barriers[i].dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;}
    barriers[0].image=v->color.image;barriers[1].image=v->present_images[index];
    /* The acquire semaphore waits at TRANSFER. Chain the layout transition
     * through that same stage so it cannot precede swapchain acquisition. */
    V(CmdPipelineBarrier)(v->present_commands,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,pixels?2:1,barriers+(pixels?0:1));
    VkBufferImageCopy copy={0};copy.imageSubresource=(VkImageSubresourceLayers){VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};copy.imageExtent=(VkExtent3D){width,height,1};
    if(pixels)V(CmdCopyBufferToImage)(v->present_commands,v->upload.buffer,v->color.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
    VkClearColorValue black={{0,0,0,1}};
    V(CmdClearColorImage)(v->present_commands,v->present_images[index],VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&black,1,&barriers[1].subresourceRange);
    barriers[0].oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;barriers[0].newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    barriers[0].srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barriers[0].dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
    /* Order the swapchain clear before the overlapping letterboxed blit. */
    barriers[1].oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;barriers[1].srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
    V(CmdPipelineBarrier)(v->present_commands,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,pixels?2:1,barriers+(pixels?0:1));
    unsigned w=v->present_width,h=v->present_height;
    if((uint64_t)w*height>(uint64_t)h*width)w=(unsigned)((uint64_t)h*width/height);
    else h=(unsigned)((uint64_t)w*height/width);
    int x=(int)(v->present_width-w)/2,y=(int)(v->present_height-h)/2;
    VkImageBlit blit={0};blit.srcSubresource=blit.dstSubresource=copy.imageSubresource;
    blit.srcOffsets[1]=(VkOffset3D){(int)width,(int)height,1};blit.dstOffsets[0]=(VkOffset3D){x,y,0};blit.dstOffsets[1]=(VkOffset3D){x+(int)w,y+(int)h,1};
    V(CmdBlitImage)(v->present_commands,v->color.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,v->present_images[index],VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&blit,VK_FILTER_NEAREST);
    barriers[1].oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;barriers[1].newLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    barriers[1].srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barriers[1].dstAccessMask=0;
    V(CmdPipelineBarrier)(v->present_commands,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,0,0,NULL,0,NULL,1,barriers+1);
    OK(V(EndCommandBuffer)(v->present_commands));OK(V(ResetFences)(v->device,1,&v->present_fence));
    VkPipelineStageFlags stage=VK_PIPELINE_STAGE_TRANSFER_BIT;VkSubmitInfo submit_info={VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit_info.waitSemaphoreCount=1;submit_info.pWaitSemaphores=&v->acquired;submit_info.pWaitDstStageMask=&stage;
    submit_info.commandBufferCount=1;submit_info.pCommandBuffers=&v->present_commands;submit_info.signalSemaphoreCount=1;submit_info.pSignalSemaphores=&v->present_ready[index];
    OK(V(QueueSubmit)(v->queue,1,&submit_info,v->present_fence));v->present_pending=1;
    VkPresentInfoKHR present_info={VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};present_info.waitSemaphoreCount=1;present_info.pWaitSemaphores=&v->present_ready[index];
    present_info.swapchainCount=1;present_info.pSwapchains=&v->swapchain;present_info.pImageIndices=&index;
    result=V(QueuePresentKHR)(v->queue,&present_info);
    if(pixels){if(!wait_fence(v,v->present_fence,&v->present_pending))return 0;}
    else ++v->timing.deferred_presents;
    if(result==VK_ERROR_OUT_OF_DATE_KHR || result==VK_SUBOPTIMAL_KHR || suboptimal){ssa_vulkan_present_reset(v);return 2;}
    return result==VK_SUCCESS;
}
static int present_output(SsaVulkanRenderer *v,void *window,const uint32_t *pixels,unsigned width,unsigned height,unsigned vsync)
{
    RECT client;
    if(!v || !v->presentation_available || v->presentation_failed || v->failed || v->recording || !window || !width || !height)return 0;
    if(!GetClientRect(window,&client) || client.right<=0 || client.bottom<=0 || IsIconic(window))return 0;
    int ok=present_target(v,window,(unsigned)client.right,(unsigned)client.bottom,vsync);
    if(ok)ok=present_frame(v,pixels,width,height);
    if(ok==2)return 0;
    if(!ok){ssa_vulkan_present_reset(v);v->presentation_failed=1;
        fprintf(stderr,"Vulkan window presentation unavailable; retaining GDI presentation.\n");}
    return ok;
}
int ssa_vulkan_present(SsaVulkanRenderer *v,void *window,const uint32_t *pixels,unsigned width,unsigned height,unsigned vsync)
{return pixels?present_output(v,window,pixels,width,height,vsync):0;}
int ssa_vulkan_present_device(SsaVulkanRenderer *v,void *window,SsaPcRenderer *r,unsigned vsync)
{
    if(!v || !r || r->device_frame!=SSA_PC_FRAME_DEVICE || v->resident_owner!=r || v->resident_pixels!=r->pixels ||
       v->resident_width!=r->width || v->resident_height!=r->height)return 0;
    return present_output(v,window,NULL,r->width,r->height,vsync);
}
