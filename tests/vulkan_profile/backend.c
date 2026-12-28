/* Isolated, single-renderer, offscreen diagnostic. Include the unchanged
 * production implementation and intercept only its private Vulkan dispatch.
 * Timestamp boundaries deliberately serialize measured ranges; normal game
 * binaries never compile this file. Use uninstrumented pairs for FPS claims. */
#define ssa_vulkan_open profile_original_open
#define ssa_vulkan_close profile_original_close
#define ssa_vulkan_timing profile_original_timing
#include "../../platform/win32/vulkan_renderer.c"
#undef ssa_vulkan_open
#undef ssa_vulkan_close
#undef ssa_vulkan_timing

enum {PROFILE_QUERIES=512,PROFILE_GROUPS=14};
static const char *const profile_names[PROFILE_GROUPS]={
    "total","scene","ao","aa","motion","ray_lookup","godrays",
    "water_bounds","water_blend","shadows","hud","legacy_reflection","transfer","other"};
#define PROFILE_HOOKS(X) X(BeginCommandBuffer) X(EndCommandBuffer) \
    X(CmdBeginRenderPass) X(CmdEndRenderPass) X(CmdBindPipeline) X(CmdDraw) X(CmdPushConstants) \
    X(CmdDispatch) X(CmdCopyBuffer) X(CmdCopyImageToBuffer) X(CmdCopyBufferToImage) \
    X(CmdFillBuffer) X(WaitForFences)
static struct {
    SsaVulkanRenderer *owner;VkQueryPool pool;VkPipeline pipeline;
    unsigned used,render_query,pass,mode,shadow,groups[PROFILE_QUERIES/2];
    unsigned sprite_min,sprite_max;uint64_t sprite_calls,sprite_vertices;
    uint64_t mask,calls[PROFILE_GROUPS];double milliseconds[PROFILE_GROUPS];
    PFN_vkCreateQueryPool CreateQueryPool;PFN_vkDestroyQueryPool DestroyQueryPool;
    PFN_vkCmdResetQueryPool CmdResetQueryPool;PFN_vkCmdWriteTimestamp CmdWriteTimestamp;
    PFN_vkGetQueryPoolResults GetQueryPoolResults;
#define PROFILE_DECLARE(name) PFN_vk##name name;
    PROFILE_HOOKS(PROFILE_DECLARE)
#undef PROFILE_DECLARE
} profile;
static void profile_require(int condition,const char *message)
{
    if(!condition){fprintf(stderr,"GPU profile failure: %s\n",message);exit(2);}
}
static void profile_collect(void)
{
    if(!profile.used)return;
    uint64_t values[PROFILE_QUERIES];SsaVulkanRenderer *v=profile.owner;
    profile_require(profile.GetQueryPoolResults(v->device,profile.pool,0,profile.used,
        profile.used*sizeof(uint64_t),values,sizeof(uint64_t),VK_QUERY_RESULT_64_BIT)==VK_SUCCESS,
        "completed timestamp results unavailable");
    for(unsigned i=0;i<profile.used;i+=2){unsigned group=profile.groups[i/2];
        uint64_t delta=(values[i+1]-values[i])&profile.mask;
        profile.milliseconds[group]+=(double)delta*v->properties.limits.timestampPeriod/1000000.0;
        ++profile.calls[group];}
    profile.used=0;
}
static unsigned profile_start(VkCommandBuffer command,unsigned group)
{
    profile_require(command==profile.owner->commands && profile.used+2<=PROFILE_QUERIES,
        "unsupported command buffer or query capacity exceeded");
    /* Drain earlier ranges before the next TOP timestamp. Otherwise a later
     * TOP timestamp can overlap an earlier BOTTOM timestamp and attribute
     * preceding work to the following range. Diagnostic serialization only. */
    profile.owner->CmdPipelineBarrier(command,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
        VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,0,NULL,0,NULL,0,NULL);
    unsigned at=profile.used;profile.used+=2;profile.groups[at/2]=group;
    profile.CmdWriteTimestamp(command,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,profile.pool,at);return at;
}
static void profile_end(VkCommandBuffer command,unsigned at)
{
    profile.CmdWriteTimestamp(command,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,profile.pool,at+1);
}
static VKAPI_ATTR VkResult VKAPI_CALL hook_BeginCommandBuffer(VkCommandBuffer c,const VkCommandBufferBeginInfo *info)
{
    profile_require(!profile.used && c==profile.owner->commands,"uncollected or presentation command buffer");
    VkResult result=profile.BeginCommandBuffer(c,info);if(result!=VK_SUCCESS)return result;
    profile.CmdResetQueryPool(c,profile.pool,0,PROFILE_QUERIES);profile_start(c,0);return result;
}
static VKAPI_ATTR VkResult VKAPI_CALL hook_EndCommandBuffer(VkCommandBuffer c)
{
    profile_end(c,0);return profile.EndCommandBuffer(c);
}
static VKAPI_ATTR void VKAPI_CALL hook_CmdBeginRenderPass(VkCommandBuffer c,const VkRenderPassBeginInfo *i,VkSubpassContents contents)
{
    profile.render_query=profile_start(c,1);profile.CmdBeginRenderPass(c,i,contents);
}
static VKAPI_ATTR void VKAPI_CALL hook_CmdEndRenderPass(VkCommandBuffer c)
{
    profile.CmdEndRenderPass(c);profile_end(c,profile.render_query);
}
static VKAPI_ATTR void VKAPI_CALL hook_CmdBindPipeline(VkCommandBuffer c,VkPipelineBindPoint point,VkPipeline pipeline)
{
    profile.pipeline=pipeline;profile.CmdBindPipeline(c,point,pipeline);
}
static VKAPI_ATTR void VKAPI_CALL hook_CmdDraw(VkCommandBuffer c,uint32_t vertices,uint32_t instances,uint32_t first,uint32_t first_instance)
{
    SsaVulkanRenderer *v=profile.owner;
    unsigned pipelines=sizeof(v->pipeline)/sizeof(v->pipeline[0]);
    unsigned resident_actor=pipelines==9?7:6;
    if(profile.pipeline==v->pipeline[1] || (pipelines>6 && profile.pipeline==v->pipeline[resident_actor])){
        if(!profile.sprite_calls || vertices<profile.sprite_min)profile.sprite_min=vertices;
        if(vertices>profile.sprite_max)profile.sprite_max=vertices;
        ++profile.sprite_calls;profile.sprite_vertices+=vertices;
    }
    profile.CmdDraw(c,vertices,instances,first,first_instance);
}
static VKAPI_ATTR void VKAPI_CALL hook_CmdPushConstants(VkCommandBuffer c,VkPipelineLayout layout,VkShaderStageFlags stages,uint32_t offset,uint32_t size,const void *data)
{
    const uint32_t *words=data;
    if(!offset && size>=16){profile.pass=words[3];profile.mode=words[2];}
    if(!offset && size>=24)profile.shadow=words[5]==UINT32_MAX;
    profile.CmdPushConstants(c,layout,stages,offset,size,data);
}
static VKAPI_ATTR void VKAPI_CALL hook_CmdDispatch(VkCommandBuffer c,uint32_t x,uint32_t y,uint32_t z)
{
    SsaVulkanRenderer *v=profile.owner;unsigned group=13;
    if((profile.pipeline==v->post_pipeline || profile.pipeline==v->post_image.pipeline) && profile.pass<3)group=2+profile.pass;
    else if(profile.pipeline==v->ray_pipeline.pipeline || profile.pipeline==v->ray_image_pipeline.pipeline)group=profile.mode?6:5;
    else if(profile.pipeline==v->water_pipeline.pipeline)group=profile.mode==0 || profile.mode==3?7:8;
    else if(profile.pipeline==v->compose_pipeline)group=profile.shadow?9:10;
    else if(profile.pipeline==v->reflection_pipeline)group=11;
    unsigned at=profile_start(c,group);profile.CmdDispatch(c,x,y,z);profile_end(c,at);
}
static VKAPI_ATTR void VKAPI_CALL hook_CmdCopyBuffer(VkCommandBuffer c,VkBuffer a,VkBuffer b,uint32_t n,const VkBufferCopy *regions)
{
    unsigned at=profile_start(c,12);profile.CmdCopyBuffer(c,a,b,n,regions);profile_end(c,at);
}
static VKAPI_ATTR void VKAPI_CALL hook_CmdCopyImageToBuffer(VkCommandBuffer c,VkImage a,VkImageLayout layout,VkBuffer b,uint32_t n,const VkBufferImageCopy *regions)
{
    unsigned at=profile_start(c,12);profile.CmdCopyImageToBuffer(c,a,layout,b,n,regions);profile_end(c,at);
}
static VKAPI_ATTR void VKAPI_CALL hook_CmdCopyBufferToImage(VkCommandBuffer c,VkBuffer a,VkImage b,VkImageLayout layout,uint32_t n,const VkBufferImageCopy *regions)
{
    unsigned at=profile_start(c,12);profile.CmdCopyBufferToImage(c,a,b,layout,n,regions);profile_end(c,at);
}
static VKAPI_ATTR void VKAPI_CALL hook_CmdFillBuffer(VkCommandBuffer c,VkBuffer b,VkDeviceSize offset,VkDeviceSize size,uint32_t data)
{
    unsigned at=profile_start(c,12);profile.CmdFillBuffer(c,b,offset,size,data);profile_end(c,at);
}
static VKAPI_ATTR VkResult VKAPI_CALL hook_WaitForFences(VkDevice device,uint32_t n,const VkFence *fences,VkBool32 all,uint64_t timeout)
{
    VkResult result=profile.WaitForFences(device,n,fences,all,timeout);
    if(result==VK_SUCCESS && (all || n==1))for(uint32_t i=0;i<n;++i)
        if(fences[i]==profile.owner->fence){profile_collect();break;}
    return result;
}
SsaVulkanRenderer *ssa_vulkan_open(void)
{
    profile_require(!profile.owner,"only one diagnostic renderer is supported");
    SsaVulkanRenderer *v=profile_original_open();if(!v)return NULL;
    /* The row table follows the unchanged 512 KiB CPU-visible metadata.
     * Exercise its descriptor limit without allocating or submitting work. */
    {SsaPcRenderer r={0};r.width=16;r.height=64;
        uint32_t saved=v->properties.limits.maxStorageBufferRange;
        unsigned enabled=v->device_effects;v->device_effects=1;
        v->properties.limits.maxStorageBufferRange=524288+64*8-1;
        profile_require(!effects_supported(v,&r),"truncated water row table admitted");
        ++v->properties.limits.maxStorageBufferRange;
        profile_require(effects_supported(v,&r),"exact water row table rejected");
        v->properties.limits.maxStorageBufferRange=saved;v->device_effects=enabled;}
    memset(&profile,0,sizeof profile);profile.owner=v;
    uint32_t count=0;v->GetPhysicalDeviceQueueFamilyProperties(v->physical,&count,NULL);
    VkQueueFamilyProperties *families=calloc(count,sizeof(*families));profile_require(families!=NULL,"queue allocation");
    v->GetPhysicalDeviceQueueFamilyProperties(v->physical,&count,families);
    unsigned bits=families[v->family].timestampValidBits;free(families);
    profile_require(bits>0 && bits<=64 && v->properties.limits.timestampPeriod>0,"timestamps unsupported");
    profile.mask=bits==64?UINT64_MAX:(UINT64_C(1)<<bits)-1;
#define PROFILE_LOAD(name) profile.name=(PFN_vk##name)v->GetDeviceProcAddr(v->device,"vk" #name);profile_require(profile.name!=NULL,#name);
    PROFILE_LOAD(CreateQueryPool) PROFILE_LOAD(DestroyQueryPool) PROFILE_LOAD(CmdResetQueryPool)
    PROFILE_LOAD(CmdWriteTimestamp) PROFILE_LOAD(GetQueryPoolResults)
#undef PROFILE_LOAD
    VkQueryPoolCreateInfo info={VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};info.queryType=VK_QUERY_TYPE_TIMESTAMP;info.queryCount=PROFILE_QUERIES;
    profile_require(profile.CreateQueryPool(v->device,&info,NULL,&profile.pool)==VK_SUCCESS,"query pool creation");
#define PROFILE_INSTALL(name) profile.name=v->name;v->name=hook_##name;
    PROFILE_HOOKS(PROFILE_INSTALL)
#undef PROFILE_INSTALL
    fprintf(stderr,"GPU profile timestamps: valid_bits=%u period_ns=%.9g\n",bits,(double)v->properties.limits.timestampPeriod);
    return v;
}
SsaVulkanTiming ssa_vulkan_timing(const SsaVulkanRenderer *v)
{
    if(v){profile_require(!profile.used,"snapshot requires completed GPU work");
        fprintf(stderr,"GPU_SPRITES {\"calls\":%llu,\"vertices\":%llu,\"min\":%u,\"max\":%u}\n",
            (unsigned long long)profile.sprite_calls,(unsigned long long)profile.sprite_vertices,profile.sprite_min,profile.sprite_max);
        profile.sprite_calls=profile.sprite_vertices=0;profile.sprite_min=profile.sprite_max=0;
        fputs("GPU_PROFILE {",stderr);
        for(unsigned i=0;i<PROFILE_GROUPS;++i)fprintf(stderr,"%s\"%s\":{\"ms\":%.9f,\"calls\":%llu}",i?",":"",profile_names[i],profile.milliseconds[i],(unsigned long long)profile.calls[i]);
        fputs("}\n",stderr);}
    return profile_original_timing(v);
}
void ssa_vulkan_close(SsaVulkanRenderer *v)
{
    if(!v)return;
    profile_require(v==profile.owner && wait_pending(v),"close must drain diagnostic work");
    profile_require(!profile.used,"uncollected close");
    profile.DestroyQueryPool(v->device,profile.pool,NULL);
#define PROFILE_RESTORE(name) v->name=profile.name;
    PROFILE_HOOKS(PROFILE_RESTORE)
#undef PROFILE_RESTORE
    profile_original_close(v);memset(&profile,0,sizeof profile);
}
