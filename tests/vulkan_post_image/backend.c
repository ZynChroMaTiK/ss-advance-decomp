/* Private capability fault injection, never linked into the game. */
#define ssa_vulkan_open image_original_open
#define ssa_vulkan_close image_original_close
#include "../../platform/win32/vulkan_renderer.c"
#undef ssa_vulkan_open
#undef ssa_vulkan_close
static unsigned test_mode,image_binds,sample_copies,format_queries,image_queries;
static SsaVulkanRenderer *test_owner;
static PFN_vkGetPhysicalDeviceFormatProperties original_format;
static PFN_vkGetPhysicalDeviceImageFormatProperties original_image_format;
static PFN_vkCmdBindPipeline original_bind;
static PFN_vkCmdCopyImageToBuffer original_copy;
static void require(int ok,const char *what)
{
    if(!ok){fprintf(stderr,"post image fixture: %s\n",what);exit(1);}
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
    if(pipeline==test_owner->post_image.pipeline && pipeline)++image_binds;
    original_bind(c,point,pipeline);
}
static VKAPI_ATTR void VKAPI_CALL copy_samples(VkCommandBuffer c,VkImage image,VkImageLayout layout,VkBuffer buffer,uint32_t count,const VkBufferImageCopy *regions)
{
    if(image==test_owner->aux.image && buffer==test_owner->post_input.buffer)++sample_copies;
    original_copy(c,image,layout,buffer,count,regions);
}
void ssa_post_image_test_mode(unsigned mode){require(!test_owner,"mode changed while open");test_mode=mode;}
SsaVulkanRenderer *ssa_vulkan_open(void)
{
    require(!test_owner,"concurrent fixture instance");
    SsaVulkanRenderer *v=image_original_open();if(!v)return NULL;
    test_owner=v;image_binds=sample_copies=format_queries=image_queries=0;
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
    require(test_mode?(!image_binds && sample_copies>0):(image_binds>0),"selected backend not exercised");
    require(ssa_vulkan_validation_errors(v)==0,"validation errors");
    printf("POST_IMAGE_MODE %u binds=%u copies=%u format_queries=%u image_queries=%u\n",test_mode,image_binds,sample_copies,format_queries,image_queries);
    image_original_close(v);test_owner=NULL;
}
