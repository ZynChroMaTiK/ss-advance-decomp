/* Private capability/dispatch instrumentation, never linked into the game. */
#define ssa_vulkan_open ray_original_open
#define ssa_vulkan_close ray_original_close
#include "../../platform/win32/vulkan_renderer.c"
#undef ssa_vulkan_open
#undef ssa_vulkan_close
static unsigned test_mode,image_binds,plain_binds,reflected_binds,retained_binds,buffer_binds,sample_copies;
static unsigned format_queries,image_queries;
static SsaVulkanRenderer *test_owner;
static PFN_vkGetPhysicalDeviceFormatProperties original_format;
static PFN_vkGetPhysicalDeviceImageFormatProperties original_image_format;
static PFN_vkCmdBindPipeline original_bind;
static PFN_vkCmdCopyImageToBuffer original_copy;
static void require(int ok,const char *what)
{
    if(!ok){fprintf(stderr,"ray image fixture: %s\n",what);exit(1);}
}
static VKAPI_ATTR void VKAPI_CALL format_properties(VkPhysicalDevice p,VkFormat f,VkFormatProperties *out)
{
    original_format(p,f,out);
    if(f==VK_FORMAT_R32G32B32A32_SFLOAT){++format_queries;if(test_mode==1)out->optimalTilingFeatures&=~VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT;}
}
static VKAPI_ATTR VkResult VKAPI_CALL image_properties(VkPhysicalDevice p,VkFormat f,VkImageType t,VkImageTiling tiling,VkImageUsageFlags usage,VkImageCreateFlags flags,VkImageFormatProperties *out)
{
    VkResult result=original_image_format(p,f,t,tiling,usage,flags,out);
    if(f==VK_FORMAT_R32G32B32A32_SFLOAT && (usage&VK_IMAGE_USAGE_STORAGE_BIT)){
        ++image_queries;
        if(test_mode==2)return VK_ERROR_FORMAT_NOT_SUPPORTED;
        if(test_mode==3 && result==VK_SUCCESS)out->maxExtent.width=31;
    }
    return result;
}
static VKAPI_ATTR void VKAPI_CALL bind_pipeline(VkCommandBuffer c,VkPipelineBindPoint point,VkPipeline pipeline)
{
    SsaVulkanRenderer *v=test_owner;
    if(pipeline && pipeline==v->ray_image_pipeline.pipeline){
        require(v->ray_image && v->aux_storage && v->effects_main!=v->target,"image selected for stale attachment");
        ++image_binds;if(v->effects_main)++reflected_binds;else ++plain_binds;
    }
    if(pipeline && pipeline==v->ray_pipeline.pipeline){
        require(!v->ray_image,"buffer/image selection mismatch");++buffer_binds;
        if(v->effects_main==v->target)++retained_binds;
    }
    original_bind(c,point,pipeline);
}
static VKAPI_ATTR void VKAPI_CALL copy_samples(VkCommandBuffer c,VkImage image,VkImageLayout layout,VkBuffer buffer,uint32_t count,const VkBufferImageCopy *regions)
{
    if(image==test_owner->aux.image && buffer==test_owner->ray_samples.buffer){
        require(!test_owner->ray_image,"redundant sample copy on image path");++sample_copies;
    }
    original_copy(c,image,layout,buffer,count,regions);
}
void ssa_ray_image_test_mode(unsigned mode){require(!test_owner,"mode changed while open");test_mode=mode;}
SsaVulkanRenderer *ssa_vulkan_open(void)
{
    require(!test_owner,"concurrent fixture instance");
    SsaVulkanRenderer *v=ray_original_open();if(!v)return NULL;
    test_owner=v;image_binds=plain_binds=reflected_binds=retained_binds=buffer_binds=sample_copies=format_queries=image_queries=0;
    original_format=v->GetPhysicalDeviceFormatProperties;v->GetPhysicalDeviceFormatProperties=format_properties;
    original_image_format=v->GetPhysicalDeviceImageFormatProperties;v->GetPhysicalDeviceImageFormatProperties=image_properties;
    original_bind=v->CmdBindPipeline;v->CmdBindPipeline=bind_pipeline;
    original_copy=v->CmdCopyImageToBuffer;v->CmdCopyImageToBuffer=copy_samples;
    return v;
}
void ssa_vulkan_close(SsaVulkanRenderer *v)
{
    require(v==test_owner,"wrong fixture instance");
    require(format_queries>0,"capability query missing");
    require((test_mode==1)==(image_queries==0),"combined usage query policy");
    require(retained_binds>0 && buffer_binds>0,"retained main-view path missing");
    require(test_mode?(!image_binds && sample_copies>0):(plain_binds>0 && reflected_binds>0 && !sample_copies),"selected backend not exercised");
    require(ssa_vulkan_validation_errors(v)==0,"validation errors");
    printf("RAY_IMAGE_MODE %u image=%u plain=%u reflected=%u retained=%u buffer=%u copies=%u format_queries=%u image_queries=%u\n",
        test_mode,image_binds,plain_binds,reflected_binds,retained_binds,buffer_binds,sample_copies,format_queries,image_queries);
    ray_original_close(v);test_owner=NULL;
}
