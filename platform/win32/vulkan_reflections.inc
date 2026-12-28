/* Reflected attachments stay on-device through shadow resolve and water blend.
 * Return only composed rows and counters; reflection RGB/depth stay on-device.
 * The CPU godray/resampling/indexed paths keep the existing end() contract. */
typedef struct ReflectionJob {
    const SsaWaterRender *water;uint32_t *output;unsigned key,shadows;size_t stride;unsigned resident;
} ReflectionJob;
typedef struct ReflectionPush {uint32_t width,height,first,end,key,shadows,stride;} ReflectionPush;
static int reflection_pipeline_new(SsaVulkanRenderer *v){
    VkDescriptorSetLayoutBinding bindings[2]={{0,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL},
        {1,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL}};
    VkDescriptorSetLayoutCreateInfo di={VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    VkDescriptorPoolSize size={VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,2};VkDescriptorPoolCreateInfo pool={VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    VkDescriptorSetAllocateInfo alloc={VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    VkPushConstantRange push={VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(ReflectionPush)};VkPipelineLayoutCreateInfo layout={VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    VkShaderModuleCreateInfo shader={VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};VkShaderModule module;
    VkComputePipelineCreateInfo pipeline={VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};VkResult result;
    di.bindingCount=2;di.pBindings=bindings;OK(V(CreateDescriptorSetLayout)(v->device,&di,NULL,&v->reflection_descriptors));
    pool.maxSets=1;pool.poolSizeCount=1;pool.pPoolSizes=&size;OK(V(CreateDescriptorPool)(v->device,&pool,NULL,&v->reflection_pool));
    alloc.descriptorPool=v->reflection_pool;alloc.descriptorSetCount=1;alloc.pSetLayouts=&v->reflection_descriptors;
    OK(V(AllocateDescriptorSets)(v->device,&alloc,&v->reflection_set));
    layout.setLayoutCount=1;layout.pSetLayouts=&v->reflection_descriptors;layout.pushConstantRangeCount=1;layout.pPushConstantRanges=&push;
    OK(V(CreatePipelineLayout)(v->device,&layout,NULL,&v->reflection_layout));
    shader.codeSize=sizeof ssa_reflection_comp;shader.pCode=ssa_reflection_comp;OK(V(CreateShaderModule)(v->device,&shader,NULL,&module));
    pipeline.layout=v->reflection_layout;pipeline.stage.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pipeline.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;pipeline.stage.module=module;pipeline.stage.pName="main";
    result=V(CreateComputePipelines)(v->device,VK_NULL_HANDLE,1,&pipeline,NULL,&v->reflection_pipeline);
    V(DestroyShaderModule)(v->device,module,NULL);return result==VK_SUCCESS;
}
static int reflection_prepare(SsaVulkanRenderer *v,const SsaPcRenderer *r,const ReflectionJob *job){
    VkDeviceSize region=job->stride*4,input=region*5+1024,work=region+8;
    size_t first=(size_t)(r->height-v->end_row)*r->width,bytes=(size_t)(v->end_row-v->first_row)*r->width*4;
    VkDescriptorBufferInfo buffers[2];VkWriteDescriptorSet writes[2]={{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET},{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}};
    if(!v->reflection_pipeline && !reflection_pipeline_new(v))return 0;
    if(!buffer_size(v,&v->reflection_input,input,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,BUFFER_DEVICE) ||
       !buffer_size(v,&v->reflection_work,work,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,BUFFER_DEVICE) ||
       !buffer_size(v,&v->upload,region*3+1024,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,BUFFER_UPLOAD))return 0;
    if(!job->resident)memcpy((uint8_t *)v->upload.mapped+region+first*4,job->output+first,bytes);
    memcpy((uint8_t *)v->upload.mapped+region*2+first*4,job->water->mask+first,bytes);
    for(unsigned i=0;i<256;++i)((uint32_t *)v->upload.mapped)[job->stride*3+i]=job->water->palette[i]|
        (job->water->decals && job->water->decals->lava_floor[i]?UINT32_C(0x10000):0);
    buffers[0]=(VkDescriptorBufferInfo){v->reflection_input.buffer,0,input};buffers[1]=(VkDescriptorBufferInfo){v->reflection_work.buffer,0,work};
    for(unsigned i=0;i<2;++i){writes[i].dstSet=v->reflection_set;writes[i].dstBinding=i;writes[i].descriptorCount=1;
        writes[i].descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;writes[i].pBufferInfo=&buffers[i];}
    V(UpdateDescriptorSets)(v->device,2,writes,0,NULL);return 1;
}
static void reflection_commands(SsaVulkanRenderer *v,const SsaPcRenderer *r,const ReflectionJob *job){
    VkDeviceSize region=job->stride*4,first=(VkDeviceSize)v->first_row*r->width*4;
    VkDeviceSize target=(VkDeviceSize)(r->height-v->end_row)*r->width*4,bytes=(VkDeviceSize)(v->end_row-v->first_row)*r->width*4;
    VkBufferImageCopy image={0};VkBufferCopy copy[3];VkMemoryBarrier barrier={VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    ReflectionPush push={r->width,r->height,v->first_row,v->end_row,job->key,job->shadows,(uint32_t)job->stride};
    /* Retained main color was written by the main/previous reflection pass.
     * Keep an explicit device memory dependency across those submissions. */
    barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
    V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,1,&barrier,0,NULL,0,NULL);
    image.bufferOffset=first;image.imageSubresource=(VkImageSubresourceLayers){VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
    image.imageOffset.y=(int32_t)v->first_row;image.imageExtent=(VkExtent3D){r->width,v->end_row-v->first_row,1};
    V(CmdCopyImageToBuffer)(v->commands,v->color.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,v->reflection_input.buffer,1,&image);
    image.bufferOffset=region+first*2;
    V(CmdCopyImageToBuffer)(v->commands,v->compact.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,v->reflection_input.buffer,1,&image);
    copy[0]=(VkBufferCopy){region+target,region*3+target,bytes};
    copy[1]=(VkBufferCopy){region*2+target,region*4+target,bytes};copy[2]=(VkBufferCopy){region*3,region*5,1024};
    if(job->resident){copy[0].srcOffset=target;
        V(CmdCopyBuffer)(v->commands,v->reflection_color.buffer,v->reflection_input.buffer,1,copy);
        V(CmdCopyBuffer)(v->commands,v->upload.buffer,v->reflection_input.buffer,2,copy+1);
    }else V(CmdCopyBuffer)(v->commands,v->upload.buffer,v->reflection_input.buffer,3,copy);
    V(CmdFillBuffer)(v->commands,v->reflection_work.buffer,region,8,0);
    barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT;
    V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,1,&barrier,0,NULL,0,NULL);
    V(CmdBindPipeline)(v->commands,VK_PIPELINE_BIND_POINT_COMPUTE,v->reflection_pipeline);
    V(CmdBindDescriptorSets)(v->commands,VK_PIPELINE_BIND_POINT_COMPUTE,v->reflection_layout,0,1,&v->reflection_set,0,NULL);
    V(CmdPushConstants)(v->commands,v->reflection_layout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof push,&push);
    V(CmdDispatch)(v->commands,(r->width+7)/8,(v->end_row-v->first_row+7)/8,1);
    barrier.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
    V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,1,&barrier,0,NULL,0,NULL);
    copy[0]=(VkBufferCopy){target,target,bytes};
    V(CmdCopyBuffer)(v->commands,v->reflection_work.buffer,v->readback.buffer,1,copy);
    if(job->resident){
        V(CmdCopyBuffer)(v->commands,v->reflection_work.buffer,v->reflection_color.buffer,1,copy);}
    copy[0]=(VkBufferCopy){region,region,8};V(CmdCopyBuffer)(v->commands,v->reflection_work.buffer,v->readback.buffer,1,copy);
}
static void reflection_readback(SsaVulkanRenderer *v,SsaPcRenderer *r,const ReflectionJob *job){
    size_t target=(size_t)(r->height-v->end_row)*r->width;
    size_t bytes=(size_t)(v->end_row-v->first_row)*r->width*4;const uint32_t *data=v->readback.mapped;
    memcpy(job->output+target,data+target,bytes);
    r->actor_pixels=data[job->stride];r->wall_pixels=data[job->stride+1];
}
