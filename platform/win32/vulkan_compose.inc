/* Exact integer HUD operations, binned in painter order into 32px tiles.
 * Default/capture/software callers never enter this optional device path. */
static int compose_pipeline_new(SsaVulkanRenderer *v)
{
    VkDescriptorSetLayoutBinding bindings[2]={{0,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL},
        {1,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL}};
    VkDescriptorSetLayoutCreateInfo di={VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    VkDescriptorPoolSize size={VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,2};VkDescriptorPoolCreateInfo pool={VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    VkDescriptorSetAllocateInfo alloc={VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    VkPushConstantRange push={VK_SHADER_STAGE_COMPUTE_BIT,0,36};VkPipelineLayoutCreateInfo layout={VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    VkShaderModuleCreateInfo shader={VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};VkShaderModule module;
    VkComputePipelineCreateInfo pipeline={VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};VkResult result;
    di.bindingCount=2;di.pBindings=bindings;OK(V(CreateDescriptorSetLayout)(v->device,&di,NULL,&v->compose_descriptors));
    pool.maxSets=1;pool.poolSizeCount=1;pool.pPoolSizes=&size;OK(V(CreateDescriptorPool)(v->device,&pool,NULL,&v->compose_pool));
    alloc.descriptorPool=v->compose_pool;alloc.descriptorSetCount=1;alloc.pSetLayouts=&v->compose_descriptors;
    OK(V(AllocateDescriptorSets)(v->device,&alloc,&v->compose_set));
    layout.setLayoutCount=1;layout.pSetLayouts=&v->compose_descriptors;layout.pushConstantRangeCount=1;layout.pPushConstantRanges=&push;
    OK(V(CreatePipelineLayout)(v->device,&layout,NULL,&v->compose_layout));
    shader.codeSize=sizeof ssa_compose_comp;shader.pCode=ssa_compose_comp;OK(V(CreateShaderModule)(v->device,&shader,NULL,&module));
    pipeline.layout=v->compose_layout;pipeline.stage.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pipeline.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;pipeline.stage.module=module;pipeline.stage.pName="main";
    result=V(CreateComputePipelines)(v->device,VK_NULL_HANDLE,1,&pipeline,NULL,&v->compose_pipeline);
    V(DestroyShaderModule)(v->device,module,NULL);return result==VK_SUCCESS;
}
static int compose_prepare(SsaVulkanRenderer *v,SsaPcRenderer *r)
{
    OverlayBins *bins=&v->overlay_bins;
    if(r->device_fade_scale && (r->device_fade_scale>255 || r->device_fade_gain>r->device_fade_scale ||
       r->device_fade_bias>=r->device_fade_scale))return 0;
    if(!overlay_bins(bins,v->overlay_rects,v->overlay_count,r->width,r->height,v->properties.limits.maxStorageBufferRange/4))return 0;
    VkDeviceSize bytes=(VkDeviceSize)r->width*r->height*4;
    if(!v->compose_pipeline && !compose_pipeline_new(v))return 0;
    if(!buffer_size(v,&v->resident,bytes,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT,BUFFER_DEVICE) ||
       !buffer_size(v,&v->overlay,bins->count*4,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,BUFFER_UPLOAD))return 0;
    memcpy(v->overlay.mapped,bins->words,bins->count*4);
    VkDescriptorBufferInfo buffers[2]={{v->resident.buffer,0,bytes},{v->overlay.buffer,0,bins->count*4}};
    VkWriteDescriptorSet writes[2]={{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET},{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}};
    for(unsigned i=0;i<2;++i){writes[i].dstSet=v->compose_set;writes[i].dstBinding=i;writes[i].descriptorCount=1;
        writes[i].descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;writes[i].pBufferInfo=buffers+i;}
    V(UpdateDescriptorSets)(v->device,2,writes,0,NULL);
    v->compose_push[0]=r->width;v->compose_push[1]=r->height;v->compose_push[2]=bins->tiles_x;
    v->compose_push[3]=r->device_shadows;v->compose_push[4]=bins->bin_offset;v->compose_push[5]=bins->list_offset;
    v->compose_push[6]=r->device_fade_gain;v->compose_push[7]=r->device_fade_scale;v->compose_push[8]=r->device_fade_bias;
    v->timing.overlay_upload_bytes+=bins->count*4;return 1;
}
static int device_post_prepare(SsaVulkanRenderer *v,SsaPcRenderer *r)
{
    size_t n=(size_t)r->width*r->height;VkDeviceSize bytes=n*4;
    unsigned ao=(r->hardware_features&SSA_PC_AO)!=0,aa=(r->hardware_features&SSA_PC_AA)!=0;
    v->device_post_time=wall_time();v->device_post=(PostPush){r->width,r->height,r->hardware_features,0,(float)v->scene_focal,0,0,0,{{0}}};
    if(r->hardware_features&SSA_PC_MOTION)motion_push(v,r,&v->device_post,v->device_post_time);
    unsigned motion=v->device_post.exposure>0;
    v->device_post_passes=ao+aa+motion;v->device_post_samples=ao || motion;
    v->device_post_image=0;
    if(!v->device_post_passes)return 1;
    VkDeviceSize input=v->device_post_samples?((bytes+15)&~(VkDeviceSize)15)+n*sizeof(SsaPcSample):bytes;
    VkDeviceSize work=bytes*(v->device_post_passes>1?2:1);
    if(input>v->properties.limits.maxStorageBufferRange || work>v->properties.limits.maxStorageBufferRange)return 0;
    v->device_post_image=v->device_post_samples && v->aux_storage && v->effects_main!=r;
    if(v->device_post_image){if(!v->post_image.pipeline && !post_pipeline_new(v,1))return 0;}
    else if(!v->post_pipeline && !post_pipeline_new(v,0))return 0;
    /* RGB is already resident. Water and godrays already retained the main
     * chart as well; bind those immutable samples instead of copying them.
     * Plain views can read the attachment directly when its combined usage
     * is supported. Reflections must retain their separate main-view chart.
     * The ordinary capture path keeps its own combined input layout. */
    Buffer *samples=&v->resident;VkDeviceSize sample_bytes=bytes;
    if(v->device_post_samples && !v->device_post_image){sample_bytes=n*sizeof(SsaPcSample);
        if(v->effects_main==r)samples=&v->main_samples;
        else if(v->ray_count)samples=&v->ray_samples;
        else {samples=&v->post_input;
            if(!buffer_size(v,samples,sample_bytes,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,BUFFER_DEVICE))return 0;}}
    if(!buffer_size(v,&v->post_work,work,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT,BUFFER_DEVICE))return 0;
    VkDescriptorBufferInfo buffers[3]={{v->resident.buffer,0,bytes},{v->post_work.buffer,0,work},{samples->buffer,0,sample_bytes}};
    VkWriteDescriptorSet writes[3]={{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET},{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET},{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}};
    for(unsigned i=0;i<3;++i){writes[i].dstSet=v->device_post_image?v->post_image.set:v->post_set;writes[i].dstBinding=i;writes[i].descriptorCount=1;
        writes[i].descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;writes[i].pBufferInfo=buffers+i;}
    VkDescriptorImageInfo image={VK_NULL_HANDLE,v->aux.view,VK_IMAGE_LAYOUT_GENERAL};
    if(v->device_post_image){writes[2].descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;writes[2].pBufferInfo=NULL;writes[2].pImageInfo=&image;}
    V(UpdateDescriptorSets)(v->device,3,writes,0,NULL);return 1;
}
static void compose_dispatch(SsaVulkanRenderer *v,SsaPcRenderer *r,const uint32_t push[9])
{
    V(CmdBindPipeline)(v->commands,VK_PIPELINE_BIND_POINT_COMPUTE,v->compose_pipeline);
    V(CmdBindDescriptorSets)(v->commands,VK_PIPELINE_BIND_POINT_COMPUTE,v->compose_layout,0,1,&v->compose_set,0,NULL);
    V(CmdPushConstants)(v->commands,v->compose_layout,VK_SHADER_STAGE_COMPUTE_BIT,0,36,push);
    V(CmdDispatch)(v->commands,(r->width+7)/8,(r->height+7)/8,1);
}
static int compose_all_prepare(SsaVulkanRenderer *v,SsaPcRenderer *r)
{
    if(!compose_prepare(v,r))return 0;
    if(v->ray_count){VkDeviceSize bytes=(VkDeviceSize)r->width*r->height*sizeof(SsaPcSample);
        Buffer *samples=v->effects_main==r?&v->main_samples:&v->ray_samples;
        if(((!v->aux_storage || v->effects_main==r) && !buffer_size(v,samples,bytes,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT,BUFFER_DEVICE)) ||
           !rays_prepare(v,r,&v->resident,samples,r->device_shadows))return 0;}
    return device_post_prepare(v,r);
}
static void device_post_commands(SsaVulkanRenderer *v,SsaPcRenderer *r)
{
    VkDeviceSize bytes=(VkDeviceSize)r->width*r->height*4;VkBufferCopy copy={0,0,bytes};
    VkMemoryBarrier barrier={VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT|VK_ACCESS_SHADER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
    V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_TRANSFER_BIT|VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,1,&barrier,0,NULL,0,NULL);
    if(v->device_post_samples && !v->device_post_image && v->effects_main!=r && !v->ray_count){VkBufferImageCopy sample={0};
        sample.imageSubresource=(VkImageSubresourceLayers){VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};sample.imageExtent=(VkExtent3D){r->width,r->height,1};
        V(CmdCopyImageToBuffer)(v->commands,v->aux.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,v->post_input.buffer,1,&sample);}
    barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT|VK_ACCESS_SHADER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
    V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_TRANSFER_BIT|VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,1,&barrier,0,NULL,0,NULL);
    VkImageMemoryBarrier image={VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    if(v->device_post_image){
        image.image=v->aux.image;image.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;image.newLayout=VK_IMAGE_LAYOUT_GENERAL;
        image.srcQueueFamilyIndex=image.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        image.subresourceRange=(VkImageSubresourceRange){VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
        image.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_TRANSFER_READ_BIT;image.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
        V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,0,NULL,0,NULL,1,&image);
    }
    VkPipelineLayout layout=v->device_post_image?v->post_image.layout:v->post_layout;
    VkDescriptorSet set=v->device_post_image?v->post_image.set:v->post_set;
    V(CmdBindPipeline)(v->commands,VK_PIPELINE_BIND_POINT_COMPUTE,v->device_post_image?v->post_image.pipeline:v->post_pipeline);
    V(CmdBindDescriptorSets)(v->commands,VK_PIPELINE_BIND_POINT_COMPUTE,layout,0,1,&set,0,NULL);
    unsigned enabled[3]={(r->hardware_features&SSA_PC_AO)!=0,(r->hardware_features&SSA_PC_AA)!=0,v->device_post.exposure>0},dispatched=0;
    for(unsigned pass=0;pass<3;++pass)if(enabled[pass]){
        if(dispatched){barrier.srcAccessMask=barrier.dstAccessMask=VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT;
            V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,1,&barrier,0,NULL,0,NULL);}
        v->device_post.pass=pass;V(CmdPushConstants)(v->commands,layout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof v->device_post,&v->device_post);
        V(CmdDispatch)(v->commands,(r->width+7)/8,(r->height+7)/8,1);++dispatched;
    }
    barrier.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT|VK_ACCESS_SHADER_READ_BIT;barrier.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT|VK_ACCESS_TRANSFER_WRITE_BIT;
    V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,1,&barrier,0,NULL,0,NULL);
    if(v->device_post_image){
        image.oldLayout=VK_IMAGE_LAYOUT_GENERAL;image.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        image.srcAccessMask=VK_ACCESS_SHADER_READ_BIT;image.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
        V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&image);
    }
    copy.srcOffset=bytes*((v->device_post_passes-1)&1);V(CmdCopyBuffer)(v->commands,v->post_work.buffer,v->resident.buffer,1,&copy);
    barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT;
    V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,1,&barrier,0,NULL,0,NULL);
    v->timing.post_passes+=dispatched;
}
static void compose_commands(SsaVulkanRenderer *v,SsaPcRenderer *r)
{
    VkBufferImageCopy copy={0};copy.imageSubresource=(VkImageSubresourceLayers){VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
    copy.imageExtent=(VkExtent3D){r->width,r->height,1};
    if(v->effects_main!=r)V(CmdCopyImageToBuffer)(v->commands,v->color.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,v->resident.buffer,1,&copy);
    if(v->ray_count){
        if(v->effects_main!=r && !v->ray_image)V(CmdCopyImageToBuffer)(v->commands,v->aux.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,v->ray_samples.buffer,1,&copy);
        rays_commands(v,r);v->compose_push[3]=0;
    }
    VkMemoryBarrier barrier={VK_STRUCTURE_TYPE_MEMORY_BARRIER};barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT;
    V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,1,&barrier,0,NULL,0,NULL);
    if(v->device_post_passes){
        if(v->compose_push[3]){uint32_t shadow[9];memcpy(shadow,v->compose_push,sizeof shadow);shadow[5]=UINT32_MAX;compose_dispatch(v,r,shadow);}
        device_post_commands(v,r);v->compose_push[3]=0;
    }
    compose_dispatch(v,r,v->compose_push);
    /* Empty overlay bins retain the preceding transfer's bytes. Publish both
     * those writes and the pixels actually changed by compute composition. */
    barrier.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT|VK_ACCESS_TRANSFER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
    VkImageMemoryBarrier image={VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};image.image=v->color.image;
    image.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;image.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    image.srcQueueFamilyIndex=image.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;image.subresourceRange=(VkImageSubresourceRange){VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    image.srcAccessMask=VK_ACCESS_TRANSFER_READ_BIT;image.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
    V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT|VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,1,&barrier,0,NULL,1,&image);
    V(CmdCopyBufferToImage)(v->commands,v->resident.buffer,v->color.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
    image.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;image.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    image.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;image.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
    V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&image);
}
static int defer(void *context,SsaPcRenderer *r,unsigned no_cpu_surfaces)
{
    SsaVulkanRenderer *v=context;
    if(!v->recording || v->target!=r)return -1;
    if(!v->sky_background || r->effect_samples || v->first_row || v->end_row!=r->height ||
       (!no_cpu_surfaces && !v->cpu_surfaces[0]) ||
       (uint64_t)r->width*r->height*4>v->properties.limits.maxStorageBufferRange ||
       (r->width+7)/8>v->properties.limits.maxComputeWorkGroupCount[0] ||
       (r->height+7)/8>v->properties.limits.maxComputeWorkGroupCount[1])return 0;
    v->overlay_count=0;return 1;
}
static int overlay_rect(void *context,SsaPcRenderer *r,unsigned left,unsigned top,unsigned right,unsigned bottom,uint32_t color,unsigned mode)
{
    SsaVulkanRenderer *v=context;
    if(!v->recording || v->target!=r || r->device_frame!=SSA_PC_FRAME_COMPOSING || mode>258 || left>=right || top>=bottom || right>r->width || bottom>r->height)return -1;
    if(mode==2)return 1;
    if(v->overlay_count>=262144 || !grow((void **)&v->overlay_rects,&v->overlay_rect_capacity,v->overlay_count+1,sizeof(OverlayRect)))return -1;
    v->overlay_rects[v->overlay_count++]=(OverlayRect){left,top,right,bottom,color,mode,0,0};return 1;
}
static int finish_stored(SsaVulkanRenderer *v,SsaPcRenderer *r)
{
    if(!wait_pending(v))return 0;
    double start=wall_time();
    if(!compose_all_prepare(v,r))return 0;
    VkCommandBufferBeginInfo begin_info={VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};begin_info.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    OK(V(ResetCommandPool)(v->device,v->pool,0));OK(V(BeginCommandBuffer)(v->commands,&begin_info));
    effect_barrier(v);compose_commands(v,r);
    OK(V(EndCommandBuffer)(v->commands));OK(V(ResetFences)(v->device,1,&v->fence));
    VkSubmitInfo info={VK_STRUCTURE_TYPE_SUBMIT_INFO};info.commandBufferCount=1;info.pCommandBuffers=&v->commands;
    double submitted=wall_time();OK(V(QueueSubmit)(v->queue,1,&info,v->fence));v->render_pending=1;++v->timing.deferred_submissions;
    v->timing.prepare+=submitted-start;v->timing.wait+=wall_time()-submitted;++v->timing.passes;return 1;
}
static int finish(void *context,SsaPcRenderer *r)
{
    SsaVulkanRenderer *v=context;const SsaPcSample *unused=NULL;
    if(!v->recording || v->target!=r || r->device_frame!=SSA_PC_FRAME_COMPOSING)return -1;
    int result=v->effects_main==r?finish_stored(v,r):submit(v,r,&unused,NULL,3);v->recording=0;v->target=NULL;v->effects_main=NULL;
    if(!result){v->failed=1;return -1;}
    v->resident_owner=r;v->resident_pixels=r->pixels;v->resident_width=r->width;v->resident_height=r->height;
    if(r->hardware_features&(SSA_PC_AA|SSA_PC_AO|SSA_PC_MOTION))post_complete(v,r,(float)v->scene_focal,v->device_post_time);
    r->device_frame=SSA_PC_FRAME_DEVICE;r->frame_fade_applied=r->device_fade_scale!=0;++v->timing.resident_frames;return 1;
}
static int resident_readback(void *context,SsaPcRenderer *r)
{
    SsaVulkanRenderer *v=context;
    if(v->recording || v->failed || v->resident_owner!=r || v->resident_pixels!=r->pixels || v->resident_width!=r->width || v->resident_height!=r->height)return -1;
    if(!wait_pending(v))return -1;
    VkDeviceSize bytes=(VkDeviceSize)r->width*r->height*4;
    if(!buffer_size(v,&v->readback,bytes,VK_BUFFER_USAGE_TRANSFER_DST_BIT,BUFFER_READBACK))return -1;
    VkCommandBufferBeginInfo begin_info={VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};begin_info.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    OK(V(ResetCommandPool)(v->device,v->pool,0));OK(V(BeginCommandBuffer)(v->commands,&begin_info));
    VkBufferCopy copy={0,0,bytes};V(CmdCopyBuffer)(v->commands,v->resident.buffer,v->readback.buffer,1,&copy);
    VkMemoryBarrier barrier={VK_STRUCTURE_TYPE_MEMORY_BARRIER};barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_HOST_READ_BIT;
    V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&barrier,0,NULL,0,NULL);
    OK(V(EndCommandBuffer)(v->commands));OK(V(ResetFences)(v->device,1,&v->fence));
    VkSubmitInfo info={VK_STRUCTURE_TYPE_SUBMIT_INFO};info.commandBufferCount=1;info.pCommandBuffers=&v->commands;
    OK(V(QueueSubmit)(v->queue,1,&info,v->fence));OK(V(WaitForFences)(v->device,1,&v->fence,VK_TRUE,UINT64_MAX));
    if(!(v->readback.flags&VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)){VkMappedMemoryRange range={VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE};
        range.memory=v->readback.memory;range.size=VK_WHOLE_SIZE;OK(V(InvalidateMappedMemoryRanges)(v->device,1,&range));}
    memcpy(r->pixels,v->readback.mapped,(size_t)bytes);r->device_frame=SSA_PC_FRAME_READBACK;v->timing.materialize_bytes+=bytes;return 1;
}
