/* Optional device-only godrays and reflective water. CPU captures keep their
 * original path. Only a fixed 512 KiB plane-bounds table crosses to the CPU. */
static int effect_pipeline_new(SsaVulkanRenderer *v,EffectPipeline *p,unsigned count,const uint32_t *code,size_t bytes,unsigned image)
{
    VkDescriptorSetLayoutBinding bindings[6]={{0}};
    VkDescriptorSetLayoutCreateInfo di={VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    VkDescriptorPoolSize sizes[2]={{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,count-image},{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,1}};
    VkDescriptorPoolCreateInfo pool={VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    VkDescriptorSetAllocateInfo alloc={VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    VkPushConstantRange push={VK_SHADER_STAGE_COMPUTE_BIT,0,24};VkPipelineLayoutCreateInfo layout={VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    VkShaderModuleCreateInfo shader={VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};VkShaderModule module;
    VkComputePipelineCreateInfo pipeline={VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};VkResult result;
    for(unsigned i=0;i<count;++i)bindings[i]=(VkDescriptorSetLayoutBinding){i,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL};
    if(image)bindings[1].descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    di.bindingCount=count;di.pBindings=bindings;OK(V(CreateDescriptorSetLayout)(v->device,&di,NULL,&p->descriptors));
    pool.maxSets=1;pool.poolSizeCount=image?2:1;pool.pPoolSizes=sizes;OK(V(CreateDescriptorPool)(v->device,&pool,NULL,&p->pool));
    alloc.descriptorPool=p->pool;alloc.descriptorSetCount=1;alloc.pSetLayouts=&p->descriptors;OK(V(AllocateDescriptorSets)(v->device,&alloc,&p->set));
    layout.setLayoutCount=1;layout.pSetLayouts=&p->descriptors;layout.pushConstantRangeCount=1;layout.pPushConstantRanges=&push;
    OK(V(CreatePipelineLayout)(v->device,&layout,NULL,&p->layout));
    shader.codeSize=bytes;shader.pCode=code;OK(V(CreateShaderModule)(v->device,&shader,NULL,&module));
    pipeline.layout=p->layout;pipeline.stage.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pipeline.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;pipeline.stage.module=module;pipeline.stage.pName="main";
    result=V(CreateComputePipelines)(v->device,VK_NULL_HANDLE,1,&pipeline,NULL,&p->pipeline);
    V(DestroyShaderModule)(v->device,module,NULL);return result==VK_SUCCESS;
}
static void effect_pipeline_free(SsaVulkanRenderer *v,EffectPipeline *p)
{
    if(p->pipeline)V(DestroyPipeline)(v->device,p->pipeline,NULL);
    if(p->layout)V(DestroyPipelineLayout)(v->device,p->layout,NULL);
    if(p->pool)V(DestroyDescriptorPool)(v->device,p->pool,NULL);
    if(p->descriptors)V(DestroyDescriptorSetLayout)(v->device,p->descriptors,NULL);
}
static void effect_bind(SsaVulkanRenderer *v,EffectPipeline *p,const VkDescriptorBufferInfo *buffers,unsigned count,unsigned image)
{
    VkWriteDescriptorSet writes[6]={{0}};
    for(unsigned i=0;i<count;++i){writes[i].sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;writes[i].dstSet=p->set;writes[i].dstBinding=i;
        writes[i].descriptorCount=1;writes[i].descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;writes[i].pBufferInfo=buffers+i;}
    VkDescriptorImageInfo info={VK_NULL_HANDLE,v->aux.view,VK_IMAGE_LAYOUT_GENERAL};
    if(image){writes[1].descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;writes[1].pBufferInfo=NULL;writes[1].pImageInfo=&info;}
    V(UpdateDescriptorSets)(v->device,count,writes,0,NULL);
}
static void effect_dispatch(SsaVulkanRenderer *v,const EffectPipeline *p,const uint32_t push[6],unsigned x,unsigned y)
{
    V(CmdBindPipeline)(v->commands,VK_PIPELINE_BIND_POINT_COMPUTE,p->pipeline);
    V(CmdBindDescriptorSets)(v->commands,VK_PIPELINE_BIND_POINT_COMPUTE,p->layout,0,1,&p->set,0,NULL);
    V(CmdPushConstants)(v->commands,p->layout,VK_SHADER_STAGE_COMPUTE_BIT,0,24,push);
    V(CmdDispatch)(v->commands,(x+7)/8,(y+7)/8,1);
}
static void effect_barrier(SsaVulkanRenderer *v)
{
    VkMemoryBarrier b={VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    b.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT|VK_ACCESS_TRANSFER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT|VK_ACCESS_SHADER_READ_BIT;
    b.dstAccessMask=b.srcAccessMask;
    V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_TRANSFER_BIT|VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
        VK_PIPELINE_STAGE_TRANSFER_BIT|VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,1,&b,0,NULL,0,NULL);
}
static int effects_supported(void *context,const SsaPcRenderer *r)
{
    SsaVulkanRenderer *v=context;uint64_t n=(uint64_t)r->width*r->height;
    return v->device_effects && !v->failed && r->width && r->height && n<=UINT32_MAX &&
        n*20<=v->properties.limits.maxStorageBufferRange &&
        524288+(uint64_t)r->height*8<=v->properties.limits.maxStorageBufferRange &&
        (r->width+7)/8<=v->properties.limits.maxComputeWorkGroupCount[0] && (r->height+7)/8<=v->properties.limits.maxComputeWorkGroupCount[1];
}
static int device_godray(void *context,SsaPcRenderer *r,const SsaPcGodray *ray,const uint16_t *palette,const uint8_t *table)
{
    SsaVulkanRenderer *v=context;unsigned slot;
    if(!v->recording || v->target!=r || !ray || !palette || !table || !effects_supported(v,r) ||
       !ray->count || ray->y>=r->height || ray->x>=r->width || ray->count>r->width-ray->x || v->ray_count>=262144)return -1;
    if(!v->ray_count)memcpy(v->ray_palette,palette,sizeof v->ray_palette);
    else if(memcmp(v->ray_palette,palette,sizeof v->ray_palette))return -1;
    for(slot=0;slot<v->ray_table_count;++slot)if(!memcmp(v->ray_tables+(size_t)slot*4352,table,4352))break;
    if(slot==v->ray_table_count){
        if(slot>=257 || !grow((void **)&v->ray_tables,&v->ray_table_capacity,(size_t)(slot+1)*4352,1))return -1;
        memcpy(v->ray_tables+(size_t)slot*4352,table,4352);++v->ray_table_count;
    }
    if(!grow((void **)&v->device_rays,&v->ray_capacity,v->ray_count+1,sizeof(DeviceRay)))return -1;
    uint32_t *w=v->device_rays[v->ray_count++].words;memset(w,0,32*4);
    w[0]=ray->x;w[1]=ray->y;w[2]=ray->count;w[3]=(uint32_t)ray->bottom;w[4]=(uint32_t)ray->top;
    w[5]=256+slot*1088;w[6]=ray->upward;
    int64_t fixed[6]={ray->q,ray->vq,ray->uq,ray->dq,ray->dvq,ray->duq};double plane[3]={ray->numerator,ray->denominator,ray->step};
    memcpy(w+8,fixed,sizeof fixed);memcpy(w+20,plane,sizeof plane);return 1;
}
static int rays_prepare(SsaVulkanRenderer *v,SsaPcRenderer *r,Buffer *pixels,Buffer *samples,unsigned shadows)
{
    if(!ray_bins(&v->ray_bins,v->device_rays,v->ray_count,v->ray_palette,v->ray_tables,v->ray_table_count,
        r->width,r->height,v->properties.limits.maxStorageBufferRange/4))return 0;
    size_t words=v->ray_bins.count;
    VkDeviceSize bytes=(VkDeviceSize)r->width*r->height*4;
    if(words>v->properties.limits.maxStorageBufferRange/4)return 0;
    /* A resumed water main view uses its retained samples; aux belongs to the
     * latest reflection. Other views can read their current attachment. */
    v->ray_image=v->aux_storage && v->effects_main!=r;
    EffectPipeline *pipeline=v->ray_image?&v->ray_image_pipeline:&v->ray_pipeline;
    if(!pipeline->pipeline && !effect_pipeline_new(v,pipeline,4,
        v->ray_image?ssa_rays_image_comp:ssa_rays_comp,
        v->ray_image?sizeof ssa_rays_image_comp:sizeof ssa_rays_comp,v->ray_image))return 0;
    if(!buffer_size(v,&v->ray_data,words*4,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,BUFFER_UPLOAD) ||
       !buffer_size(v,&v->ray_lookup,32768*4,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,BUFFER_DEVICE))return 0;
    memcpy(v->ray_data.mapped,v->ray_bins.words,words*4);
    VkDescriptorBufferInfo buffers[4]={{pixels->buffer,0,bytes},{samples->buffer,0,bytes*4},
        {v->ray_data.buffer,0,words*4},{v->ray_lookup.buffer,0,32768*4}};
    effect_bind(v,pipeline,buffers,4,v->ray_image);
    v->ray_push[0]=r->width;v->ray_push[1]=r->height;v->ray_push[2]=1;v->ray_push[3]=shadows;
    v->ray_push[4]=v->ray_bins.rows;v->ray_push[5]=v->ray_bins.commands;
    v->ray_lookup_dirty=v->ray_count && (!v->ray_palette_valid || memcmp(v->ray_palette,v->ray_lookup_palette,sizeof v->ray_palette));
    return 1;
}
static void rays_commands(SsaVulkanRenderer *v,SsaPcRenderer *r)
{
    EffectPipeline *pipeline=v->ray_image?&v->ray_image_pipeline:&v->ray_pipeline;
    VkImageMemoryBarrier image={VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    if(v->ray_image){
        image.image=v->aux.image;image.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;image.newLayout=VK_IMAGE_LAYOUT_GENERAL;
        image.srcQueueFamilyIndex=image.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        image.subresourceRange=(VkImageSubresourceRange){VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
        image.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_TRANSFER_READ_BIT;image.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
        V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,0,NULL,0,NULL,1,&image);
    }
    effect_barrier(v);
    if(v->ray_lookup_dirty){uint32_t push[6];memcpy(push,v->ray_push,sizeof push);push[2]=0;
        effect_dispatch(v,pipeline,push,256,128);effect_barrier(v);
        memcpy(v->ray_lookup_palette,v->ray_palette,sizeof v->ray_palette);v->ray_palette_valid=1;
    }
    effect_dispatch(v,pipeline,v->ray_push,r->width,r->height);effect_barrier(v);
    if(v->ray_image){
        image.oldLayout=VK_IMAGE_LAYOUT_GENERAL;image.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        image.srcAccessMask=VK_ACCESS_SHADER_READ_BIT;image.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
        V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&image);
    }
    v->timing.device_godray_spans+=v->ray_count;
}
static int water_prepare(SsaVulkanRenderer *v,SsaPcRenderer *r,unsigned mode)
{
    VkDeviceSize bytes=(VkDeviceSize)r->width*r->height*4;
    if(!v->water_pipeline.pipeline && !effect_pipeline_new(v,&v->water_pipeline,6,ssa_water_device_comp,sizeof ssa_water_device_comp,0))return 0;
    if(!buffer_size(v,&v->resident,bytes,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,BUFFER_DEVICE) ||
       !buffer_size(v,&v->main_samples,bytes*4,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,BUFFER_DEVICE) ||
       !buffer_size(v,&v->water_mask,bytes,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,BUFFER_DEVICE) ||
       !buffer_size(v,&v->water_meta,524288+(VkDeviceSize)r->height*8,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,BUFFER_DEVICE))return 0;
    if(mode && !buffer_size(v,&v->effect_scratch,bytes,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,BUFFER_DEVICE))return 0;
    if(mode && v->ray_count){
        if((!v->aux_storage && !buffer_size(v,&v->ray_samples,bytes*4,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,BUFFER_DEVICE)) ||
           !rays_prepare(v,r,&v->effect_scratch,&v->ray_samples,r->device_shadows))return 0;
    }
    VkDescriptorBufferInfo buffers[6]={{mode?v->effect_scratch.buffer:v->resident.buffer,0,bytes},{v->main_samples.buffer,0,bytes*4},
        {v->water_mask.buffer,0,bytes},{v->water_meta.buffer,0,524288+(VkDeviceSize)r->height*8},{v->water_info.buffer,0,264*4},{v->resident.buffer,0,bytes}};
    effect_bind(v,&v->water_pipeline,buffers,6,0);
    v->water_push[0]=r->width;v->water_push[1]=r->height;v->water_push[2]=mode;
    if(!mode)v->water_push[3]=v->water_row_prepass;
    v->water_push[4]=v->first_row;v->water_push[5]=v->end_row;return 1;
}
static void water_commands(SsaVulkanRenderer *v,SsaPcRenderer *r,unsigned mode)
{
    VkBufferImageCopy image={0};image.imageSubresource=(VkImageSubresourceLayers){VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
    image.imageExtent=(VkExtent3D){r->width,r->height,1};
    /* Blending and shadow resolution read only this reflection's row band.
     * Godrays still dispatch over the complete image and need the full copy. */
    if(mode && !v->ray_count){
        image.bufferOffset=(VkDeviceSize)v->first_row*r->width*4;
        image.imageOffset.y=(int32_t)v->first_row;image.imageExtent.height=v->end_row-v->first_row;
    }
    V(CmdCopyImageToBuffer)(v->commands,v->color.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,mode?v->effect_scratch.buffer:v->resident.buffer,1,&image);
    if(!mode){
        V(CmdCopyImageToBuffer)(v->commands,v->aux.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,v->main_samples.buffer,1,&image);
        V(CmdFillBuffer)(v->commands,v->water_meta.buffer,0,262144,UINT32_MAX);
        V(CmdFillBuffer)(v->commands,v->water_meta.buffer,262144,262144,0);
    }else if(v->ray_count){
        if(!v->ray_image)V(CmdCopyImageToBuffer)(v->commands,v->aux.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,v->ray_samples.buffer,1,&image);
        rays_commands(v,r);
    }else if(r->device_shadows){uint32_t push[6];memcpy(push,v->water_push,sizeof push);push[2]=2;
        effect_barrier(v);effect_dispatch(v,&v->water_pipeline,push,r->width,v->end_row-v->first_row);
    }
    if(!mode && v->water_row_prepass){uint32_t push[6];memcpy(push,v->water_push,sizeof push);push[2]=3;push[4]=0;push[5]=r->height;
        effect_barrier(v);effect_dispatch(v,&v->water_pipeline,push,1,r->height);}
    effect_barrier(v);effect_dispatch(v,&v->water_pipeline,v->water_push,r->width,v->end_row-v->first_row);effect_barrier(v);
    if(!mode){VkBufferCopy copy={0,0,524288};V(CmdCopyBuffer)(v->commands,v->water_meta.buffer,v->readback.buffer,1,&copy);}
}
static int plane_order(const void *a,const void *b)
{
    const SsaPcReflectionPlane *x=a,*y=b;return x->first<y->first?-1:x->first>y->first;
}
static int water_store(void *context,SsaPcRenderer *r,const SsaWaterRender *water,const double camera[4],const SsaPcReflectionPlane **planes,unsigned *count)
{
    SsaVulkanRenderer *v=context;const SsaPcSample *unused=NULL;
    if(!v->recording || v->target!=r || !effects_supported(v,r) || !water || !water->palette || !camera || !planes || !count)return -1;
    if(!wait_pending(v))return -1;
    if(!v->water_planes){v->water_planes=malloc(65536*sizeof(*v->water_planes));if(!v->water_planes)return -1;}
    if(!buffer_size(v,&v->water_info,264*4,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,BUFFER_UPLOAD))return -1;
    uint32_t *info=v->water_info.mapped;
    for(unsigned i=0;i<256;++i)info[i]=water->palette[i]|(water->decals && water->decals->lava_floor[i]?65536u:0u);
    memcpy(info+256,camera,4*sizeof(double));
    v->effects_focal=v->scene_focal;
    int result=submit(v,r,&unused,NULL,4);v->recording=0;v->target=NULL;
    if(!result){v->failed=1;return -1;}
    const uint32_t *meta=v->readback.mapped;unsigned n=0;
    for(unsigned i=0;i<65536;++i)if(meta[i]!=UINT32_MAX)v->water_planes[n++]=(SsaPcReflectionPlane){i,meta[i],meta[65536+i]};
    qsort(v->water_planes,n,sizeof(*v->water_planes),plane_order);
    for(unsigned i=0;i<n;++i){v->water_planes[i].first/=r->width;v->water_planes[i].last/=r->width;}
    /* No visible water normally makes the bounds pass cheap. Avoid the extra
     * dispatch there; newly visible water still uses the exact per-pixel path. */
    v->water_row_prepass=n!=0;
    v->effects_main=r;v->effects_width=r->width;v->effects_height=r->height;*planes=v->water_planes;*count=n;return 1;
}
static int water_reflect(void *context,SsaPcRenderer *r,unsigned key)
{
    SsaVulkanRenderer *v=context;const SsaPcSample *unused=NULL;
    if(!v->recording || v->target!=r || !v->effects_main || key>65535 || r->width!=v->effects_width || r->height!=v->effects_height)return -1;
    v->water_push[3]=key;int result=submit(v,r,&unused,NULL,5);v->recording=0;v->target=NULL;
    if(!result){v->failed=1;return -1;}++v->timing.device_reflections;v->timing.device_reflection_rays+=v->ray_count;return 1;
}
static int effects_resume(void *context,SsaPcRenderer *r)
{
    SsaVulkanRenderer *v=context;
    if(v->failed || v->recording || v->effects_main!=r || r->width!=v->effects_width || r->height!=v->effects_height)return -1;
    v->recording=1;v->target=r;v->first_row=0;v->end_row=r->height;v->scene_focal=v->effects_focal;
    v->ray_count=v->ray_table_count=0;v->overlay_count=0;return 1;
}
