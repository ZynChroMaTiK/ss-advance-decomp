#include "vulkan_renderer.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <float.h>
#include <limits.h>
#ifdef SSA_HAVE_VULKAN
#define WIN32_LEAN_AND_MEAN
#define VK_NO_PROTOTYPES
#define VK_USE_PLATFORM_WIN32_KHR
#include <windows.h>
#include <vulkan/vulkan.h>
#include "ssa_scene_vert.h"
#include "ssa_scene_frag.h"
#include "ssa_post_comp.h"
#include "ssa_post_image_comp.h"
#include "ssa_reflection_comp.h"
#include "ssa_compose_comp.h"
#include "ssa_rays_comp.h"
#include "ssa_rays_image_comp.h"
#include "ssa_water_device_comp.h"

#define INSTANCE_FUNCTIONS(X) \
 X(DestroyInstance) X(EnumeratePhysicalDevices) X(GetPhysicalDeviceProperties) \
 X(GetPhysicalDeviceFeatures) X(GetPhysicalDeviceMemoryProperties) X(GetPhysicalDeviceQueueFamilyProperties) \
 X(GetPhysicalDeviceFormatProperties) X(GetPhysicalDeviceImageFormatProperties) X(CreateDevice) X(GetDeviceProcAddr) X(EnumerateDeviceExtensionProperties)
#define PRESENT_INSTANCE_FUNCTIONS(X) \
 X(CreateWin32SurfaceKHR) X(DestroySurfaceKHR) X(GetPhysicalDeviceSurfaceSupportKHR) \
 X(GetPhysicalDeviceSurfaceCapabilitiesKHR) X(GetPhysicalDeviceSurfaceFormatsKHR) X(GetPhysicalDeviceSurfacePresentModesKHR)
#define PRESENT_DEVICE_FUNCTIONS(X) \
 X(CreateSwapchainKHR) X(DestroySwapchainKHR) X(GetSwapchainImagesKHR) X(AcquireNextImageKHR) X(QueuePresentKHR) \
 X(CreateSemaphore) X(DestroySemaphore) X(CmdBlitImage) X(CmdClearColorImage)
#define DEVICE_FUNCTIONS(X) \
 X(DestroyDevice) X(DeviceWaitIdle) X(GetDeviceQueue) X(CreateBuffer) X(DestroyBuffer) \
 X(GetBufferMemoryRequirements) X(AllocateMemory) X(FreeMemory) X(BindBufferMemory) X(MapMemory) X(UnmapMemory) X(InvalidateMappedMemoryRanges) \
 X(CreateImage) X(DestroyImage) X(GetImageMemoryRequirements) X(BindImageMemory) X(CreateImageView) X(DestroyImageView) \
 X(CreateRenderPass) X(DestroyRenderPass) X(CreateFramebuffer) X(DestroyFramebuffer) \
 X(CreateDescriptorSetLayout) X(DestroyDescriptorSetLayout) X(CreateDescriptorPool) X(DestroyDescriptorPool) \
 X(AllocateDescriptorSets) X(UpdateDescriptorSets) X(CreatePipelineLayout) X(DestroyPipelineLayout) \
 X(CreateShaderModule) X(DestroyShaderModule) X(CreateGraphicsPipelines) X(CreateComputePipelines) X(DestroyPipeline) \
 X(CreateCommandPool) X(DestroyCommandPool) X(AllocateCommandBuffers) X(ResetCommandPool) \
 X(BeginCommandBuffer) X(EndCommandBuffer) X(CmdPipelineBarrier) X(CmdCopyBufferToImage) X(CmdCopyImageToBuffer) \
 X(CmdBeginRenderPass) X(CmdEndRenderPass) X(CmdBindPipeline) X(CmdBindDescriptorSets) X(CmdBindVertexBuffers) \
 X(CmdPushConstants) X(CmdSetViewport) X(CmdSetScissor) X(CmdDraw) X(CmdDispatch) X(CmdCopyBuffer) X(CmdFillBuffer) \
 X(CreateFence) X(DestroyFence) X(ResetFences) X(WaitForFences) X(QueueSubmit)
typedef enum BufferMemory {BUFFER_UPLOAD,BUFFER_READBACK,BUFFER_DEVICE} BufferMemory;
typedef struct Buffer {VkBuffer buffer;VkDeviceMemory memory;void *mapped;VkDeviceSize size;VkMemoryPropertyFlags flags;} Buffer;
typedef struct Image {VkImage image;VkDeviceMemory memory;VkImageView view;} Image;
typedef struct Vertex {float x,y,z,u,v;uint32_t material;} Vertex;
typedef struct Material {uint32_t offset,width,height,code;uint32_t mips[2][4],surface[4];} Material;
#include "../../src/pc_overlay_bins.inc"
#include "../../src/pc_ray_bins.inc"
typedef struct PostPush {uint32_t width,height,flags,pass;float focal,previous_focal,exposure;uint32_t sample_offset;float previous[3][4];} PostPush;
typedef struct EffectPipeline {VkPipeline pipeline;VkPipelineLayout layout;VkDescriptorSetLayout descriptors;VkDescriptorPool pool;VkDescriptorSet set;} EffectPipeline;
enum { LOOKUP_BUCKETS=1024, TEXTURE_CACHE_TEXELS=4*1024*1024, TEXTURE_CACHE_ENTRIES=4096 };
typedef struct TextureEntry {
    uintptr_t address;uint8_t *copy;size_t count;
    unsigned width,height,offset,next,seen,dirty;
} TextureEntry;
struct SsaVulkanRenderer {
    HMODULE loader;PFN_vkGetInstanceProcAddr get;
#define DECLARE(name) PFN_vk##name name;
    INSTANCE_FUNCTIONS(DECLARE) DEVICE_FUNCTIONS(DECLARE)
    PRESENT_INSTANCE_FUNCTIONS(DECLARE) PRESENT_DEVICE_FUNCTIONS(DECLARE)
#undef DECLARE
    VkInstance instance;VkPhysicalDevice physical;VkDevice device;VkQueue queue;
    unsigned presentation_available,presentation_failed,present_width,present_height,present_vsync,present_count;
    HWND present_window;VkSurfaceKHR surface;VkSwapchainKHR swapchain;
    VkImage *present_images;VkSemaphore acquired,*present_ready;
    VkPhysicalDeviceMemoryProperties memory;VkPhysicalDeviceProperties properties;
    VkDebugUtilsMessengerEXT debug;PFN_vkDestroyDebugUtilsMessengerEXT destroy_debug;
    unsigned errors,width,height,family,recording,first_row,end_row;int failed;
    VkRenderPass pass;VkFramebuffer framebuffer;VkPipelineLayout layout;VkPipeline pipeline[9];
    VkDescriptorSetLayout descriptors;VkDescriptorPool descriptor_pool;VkDescriptorSet set;
    VkCommandPool pool,present_pool;VkCommandBuffer commands,present_commands;VkFence fence,present_fence;
    unsigned render_pending,present_pending;
    Image color,aux,depth,compact;
    VkPipeline post_pipeline;VkPipelineLayout post_layout;VkDescriptorSetLayout post_descriptors;
    VkDescriptorPool post_pool;VkDescriptorSet post_set;Buffer post_input,post_work;
    EffectPipeline post_image;unsigned aux_storage,device_post_image;
    VkPipeline reflection_pipeline;VkPipelineLayout reflection_layout;VkDescriptorSetLayout reflection_descriptors;
    VkDescriptorPool reflection_pool;VkDescriptorSet reflection_set;Buffer reflection_input,reflection_work,reflection_color;
    SsaPcRenderer *reflection_captured,*reflection_source;unsigned capture_reflection;
    unsigned reflection_width,reflection_height;
    SsaPcRenderer *post_target;unsigned post_width,post_height; /* Borrowed until consumed; GPU samples survive reflections. */
    SsaPcRenderer *motion_target;SsaPcMotionView motion_previous;
    double motion_time;float motion_focal;unsigned motion_width,motion_height;
    Buffer vertices,textures,materials,upload,readback,surfaces;
    VkPipeline compose_pipeline;VkPipelineLayout compose_layout;VkDescriptorSetLayout compose_descriptors;
    VkDescriptorPool compose_pool;VkDescriptorSet compose_set;Buffer resident,overlay;
    OverlayRect *overlay_rects;size_t overlay_count,overlay_rect_capacity;
    uint32_t compose_push[9];OverlayBins overlay_bins;
    SsaPcRenderer *resident_owner;const uint32_t *resident_pixels;unsigned resident_width,resident_height;
    PostPush device_post;double device_post_time,scene_focal;unsigned device_post_passes,device_post_samples;
    unsigned device_effects,ray_palette_valid,ray_lookup_dirty,ray_table_count;
    uint16_t ray_palette[256],ray_lookup_palette[256];
    DeviceRay *device_rays;size_t ray_count,ray_capacity;
    RayBins ray_bins;
    uint8_t *ray_tables;size_t ray_table_capacity;
    uint32_t ray_push[6],water_push[6];
    EffectPipeline ray_pipeline,ray_image_pipeline,water_pipeline;unsigned ray_image;
    Buffer ray_data,ray_lookup,ray_samples,main_samples,effect_scratch,water_mask,water_meta,water_info;
    SsaPcRenderer *effects_main;double effects_focal;unsigned effects_width,effects_height;
    SsaPcReflectionPlane *water_planes;
    unsigned water_row_prepass; /* Workload hint only; either path recomputes the exact projection. */
    uint8_t *default_decals[15];size_t surface_words,surface_capacity;uint32_t *cpu_surfaces;
    SsaPcSample *cpu_samples;size_t sample_capacity;
    Vertex *cpu_vertices;size_t vertex_count,vertex_capacity;
    Material *cpu_materials;SsaPcMaterial *keys;size_t material_count,material_capacity;
    uint32_t *cpu_textures;size_t texture_count,texture_capacity;
    uint32_t *sky_axes;size_t sky_capacity;unsigned sky_background;
    unsigned material_buckets[LOOKUP_BUCKETS],*material_next;
    unsigned texture_buckets[LOOKUP_BUCKETS],texture_epoch;
    TextureEntry *texture_entries;size_t entry_count,entry_capacity;
    SsaPcRenderer *target;float scale[2];SsaPcHardware backend;
    SsaVulkanTiming timing;
    PTP_POOL workers;TP_CALLBACK_ENVIRON worker_environment;unsigned worker_count;
};
#define V(name) v->name
static double wall_time(void){LARGE_INTEGER t,f;QueryPerformanceCounter(&t);QueryPerformanceFrequency(&f);return (double)t.QuadPart/f.QuadPart;}
#define OK(call) do{VkResult ssa_vk_result=(call);if(ssa_vk_result!=VK_SUCCESS){fprintf(stderr,"Vulkan %s failed (%d)\n",#call,(int)ssa_vk_result);return 0;}}while(0)
/* Only GPU-owned storage is pending. Scene preparation writes detached CPU
 * arrays until the next upload boundary. Presentation has its own command
 * pool, so enqueueing the blit never resets an executing render command. */
static int wait_fence(SsaVulkanRenderer *v,VkFence fence,unsigned *pending)
{
    if(!*pending)return 1;
    double start=wall_time();VkResult result=V(WaitForFences)(v->device,1,&fence,VK_TRUE,UINT64_MAX);
    v->timing.wait+=wall_time()-start;++v->timing.fence_waits;
    if(result!=VK_SUCCESS){v->failed=1;fprintf(stderr,"Vulkan pending fence failed (%d)\n",(int)result);return 0;}
    *pending=0;return 1;
}
static int wait_pending(SsaVulkanRenderer *v)
{
    return wait_fence(v,v->fence,&v->render_pending) && wait_fence(v,v->present_fence,&v->present_pending);
}
static VKAPI_ATTR VkBool32 VKAPI_CALL debug_message(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT type,const VkDebugUtilsMessengerCallbackDataEXT *data,void *context)
{
    SsaVulkanRenderer *v=context;(void)type;
    if(severity&VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT){++v->errors;fprintf(stderr,"Vulkan validation: %s\n",data->pMessage);}
    return VK_FALSE;
}
static int memory_type(SsaVulkanRenderer *v,uint32_t bits,VkMemoryPropertyFlags flags,uint32_t *index)
{
    uint32_t i;for(i=0;i<v->memory.memoryTypeCount;++i)if((bits&(1u<<i)) && (v->memory.memoryTypes[i].propertyFlags&flags)==flags){*index=i;return 1;}
    return 0;
}
static void buffer_free(SsaVulkanRenderer *v,Buffer *b)
{
    if(b->mapped)V(UnmapMemory)(v->device,b->memory);
    if(b->buffer)V(DestroyBuffer)(v->device,b->buffer,NULL);
    if(b->memory)V(FreeMemory)(v->device,b->memory,NULL);
    memset(b,0,sizeof(*b));
}
static int buffer_size(SsaVulkanRenderer *v,Buffer *b,VkDeviceSize size,VkBufferUsageFlags usage,BufferMemory memory)
{
    VkBufferCreateInfo ci={VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};VkMemoryRequirements req;
    VkMemoryAllocateInfo ai={VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};VkDeviceSize capacity=65536;
    if(b->size>=size)return 1;
    /* Turning exposes more materials/triangles. Grow geometrically, not once
     * per newly visible triangle, and only after the preceding fence completed. */
    while(capacity<size){if(capacity>UINT64_MAX/2)return 0;capacity*=2;}
    buffer_free(v,b);ci.size=capacity;ci.usage=usage;ci.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
    OK(V(CreateBuffer)(v->device,&ci,NULL,&b->buffer));V(GetBufferMemoryRequirements)(v->device,b->buffer,&req);
    ai.allocationSize=req.size;
    /* Upload memory can be uncached/write-combined. Reading each sample from
     * that mapping stalls the CPU repeatedly; downloads need HOST_CACHED.
     * Prefer coherent cached memory, but support cached non-coherent heaps. */
    if(memory==BUFFER_DEVICE){
        if(!memory_type(v,req.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,&ai.memoryTypeIndex))return 0;
    }else if(!(memory==BUFFER_READBACK &&
         (memory_type(v,req.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_CACHED_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,&ai.memoryTypeIndex) ||
          memory_type(v,req.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_CACHED_BIT,&ai.memoryTypeIndex))) &&
       !memory_type(v,req.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,&ai.memoryTypeIndex))return 0;
    b->flags=v->memory.memoryTypes[ai.memoryTypeIndex].propertyFlags;
    OK(V(AllocateMemory)(v->device,&ai,NULL,&b->memory));OK(V(BindBufferMemory)(v->device,b->buffer,b->memory,0));
    if(memory!=BUFFER_DEVICE){OK(V(MapMemory)(v->device,b->memory,0,VK_WHOLE_SIZE,0,&b->mapped));}
    b->size=capacity;return 1;
}
static void image_free(SsaVulkanRenderer *v,Image *i)
{
    if(i->view)V(DestroyImageView)(v->device,i->view,NULL);
    if(i->image)V(DestroyImage)(v->device,i->image,NULL);
    if(i->memory)V(FreeMemory)(v->device,i->memory,NULL);memset(i,0,sizeof(*i));
}
static int image_new(SsaVulkanRenderer *v,Image *i,VkFormat format,VkImageUsageFlags usage,VkImageAspectFlags aspect)
{
    VkImageCreateInfo ci={VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};VkMemoryRequirements req;
    VkMemoryAllocateInfo ai={VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};VkImageViewCreateInfo vi={VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    ci.imageType=VK_IMAGE_TYPE_2D;ci.format=format;ci.extent=(VkExtent3D){v->width,v->height,1};
    ci.mipLevels=ci.arrayLayers=1;ci.samples=VK_SAMPLE_COUNT_1_BIT;ci.tiling=VK_IMAGE_TILING_OPTIMAL;ci.usage=usage;
    OK(V(CreateImage)(v->device,&ci,NULL,&i->image));V(GetImageMemoryRequirements)(v->device,i->image,&req);
    ai.allocationSize=req.size;if(!memory_type(v,req.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,&ai.memoryTypeIndex))return 0;
    OK(V(AllocateMemory)(v->device,&ai,NULL,&i->memory));OK(V(BindImageMemory)(v->device,i->image,i->memory,0));
    vi.image=i->image;vi.viewType=VK_IMAGE_VIEW_TYPE_2D;vi.format=format;vi.subresourceRange=(VkImageSubresourceRange){aspect,0,1,0,1};
    OK(V(CreateImageView)(v->device,&vi,NULL,&i->view));return 1;
}
static int target_size(SsaVulkanRenderer *v,unsigned w,unsigned h)
{
    VkFramebufferCreateInfo fi={VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};VkImageView views[4];
    if(v->framebuffer && w==v->width && h==v->height)return 1;
    if(!w || !h || w>v->properties.limits.maxFramebufferWidth || h>v->properties.limits.maxFramebufferHeight)return 0;
    if(v->framebuffer)V(DestroyFramebuffer)(v->device,v->framebuffer,NULL);v->framebuffer=VK_NULL_HANDLE;
    image_free(v,&v->color);image_free(v,&v->aux);image_free(v,&v->depth);image_free(v,&v->compact);v->width=w;v->height=h;
    /* Query the exact combined usage; unsupported formats/extents keep the
     * original attachment and buffer postprocessing path. */
    VkImageUsageFlags aux_usage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    VkFormatProperties format;VkImageFormatProperties image;
    V(GetPhysicalDeviceFormatProperties)(v->physical,VK_FORMAT_R32G32B32A32_SFLOAT,&format);
    v->aux_storage=(format.optimalTilingFeatures&VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT) &&
        V(GetPhysicalDeviceImageFormatProperties)(v->physical,VK_FORMAT_R32G32B32A32_SFLOAT,VK_IMAGE_TYPE_2D,
            VK_IMAGE_TILING_OPTIMAL,aux_usage|VK_IMAGE_USAGE_STORAGE_BIT,0,&image)==VK_SUCCESS &&
        w<=image.maxExtent.width && h<=image.maxExtent.height && (image.sampleCounts&VK_SAMPLE_COUNT_1_BIT);
    if(v->aux_storage)aux_usage|=VK_IMAGE_USAGE_STORAGE_BIT;
    if(!image_new(v,&v->color,VK_FORMAT_B8G8R8A8_UNORM,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT,VK_IMAGE_ASPECT_COLOR_BIT) ||
       !image_new(v,&v->aux,VK_FORMAT_R32G32B32A32_SFLOAT,aux_usage,VK_IMAGE_ASPECT_COLOR_BIT) ||
       !image_new(v,&v->compact,VK_FORMAT_R32G32_SFLOAT,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT,VK_IMAGE_ASPECT_COLOR_BIT) ||
       !image_new(v,&v->depth,VK_FORMAT_D32_SFLOAT,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,VK_IMAGE_ASPECT_DEPTH_BIT))return 0;
    views[0]=v->color.view;views[1]=v->aux.view;views[2]=v->depth.view;views[3]=v->compact.view;
    fi.renderPass=v->pass;fi.attachmentCount=4;fi.pAttachments=views;fi.width=w;fi.height=h;fi.layers=1;
    OK(V(CreateFramebuffer)(v->device,&fi,NULL,&v->framebuffer));return 1;
}
static int pipeline_new(SsaVulkanRenderer *v)
{
    VkAttachmentDescription attachments[4]={0};VkAttachmentReference colors[3]={{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},{1,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},{3,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}};
    VkAttachmentReference depth={2,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};VkSubpassDescription sub={0};
    VkSubpassDependency deps[2]={0};VkRenderPassCreateInfo rp={VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    VkDescriptorSetLayoutBinding bindings[3]={{0,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,NULL},{1,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,NULL},{2,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,NULL}};
    VkDescriptorSetLayoutCreateInfo di={VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    VkDescriptorPoolSize pool_size={VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,3};VkDescriptorPoolCreateInfo dp={VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    VkDescriptorSetAllocateInfo da={VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};VkPushConstantRange push={VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,20};
    VkPipelineLayoutCreateInfo pl={VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};VkShaderModule shaders[2]={0};unsigned i;
    VkPipelineShaderStageCreateInfo stages[2]={{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO},{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}};
    VkVertexInputBindingDescription vb={0,sizeof(Vertex),VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription va[3]={{0,0,VK_FORMAT_R32G32B32_SFLOAT,0},{1,0,VK_FORMAT_R32G32_SFLOAT,12},{2,0,VK_FORMAT_R32_UINT,20}};
    VkPipelineVertexInputStateCreateInfo vi={VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia={VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    VkPipelineViewportStateCreateInfo vp={VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    VkPipelineRasterizationStateCreateInfo rs={VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    VkPipelineMultisampleStateCreateInfo ms={VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    VkPipelineDepthStencilStateCreateInfo ds={VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    VkPipelineColorBlendAttachmentState blend[3]={0};VkPipelineColorBlendStateCreateInfo cb={VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    VkDynamicState dynamic[2]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};VkPipelineDynamicStateCreateInfo dy={VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    VkGraphicsPipelineCreateInfo pi={VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};VkResult result;
    for(i=0;i<4;++i){attachments[i].samples=VK_SAMPLE_COUNT_1_BIT;attachments[i].loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;
        attachments[i].storeOp=VK_ATTACHMENT_STORE_OP_STORE;attachments[i].stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;attachments[i].stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
        attachments[i].initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;attachments[i].finalLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;}
    attachments[0].format=VK_FORMAT_B8G8R8A8_UNORM;attachments[0].loadOp=VK_ATTACHMENT_LOAD_OP_LOAD;attachments[0].initialLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    attachments[1].format=VK_FORMAT_R32G32B32A32_SFLOAT;attachments[2].format=VK_FORMAT_D32_SFLOAT;attachments[3].format=VK_FORMAT_R32G32_SFLOAT;
    attachments[2].finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    sub.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;sub.colorAttachmentCount=3;sub.pColorAttachments=colors;sub.pDepthStencilAttachment=&depth;
    deps[0].srcSubpass=VK_SUBPASS_EXTERNAL;deps[0].dstSubpass=0;deps[0].srcStageMask=VK_PIPELINE_STAGE_TRANSFER_BIT;
    deps[0].dstStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    deps[0].srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;deps[0].dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    deps[1].srcSubpass=0;deps[1].dstSubpass=VK_SUBPASS_EXTERNAL;deps[1].srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    deps[1].dstStageMask=VK_PIPELINE_STAGE_TRANSFER_BIT;deps[1].srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;deps[1].dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
    rp.attachmentCount=4;rp.pAttachments=attachments;rp.subpassCount=1;rp.pSubpasses=&sub;rp.dependencyCount=2;rp.pDependencies=deps;
    OK(V(CreateRenderPass)(v->device,&rp,NULL,&v->pass));
    di.bindingCount=3;di.pBindings=bindings;OK(V(CreateDescriptorSetLayout)(v->device,&di,NULL,&v->descriptors));
    dp.maxSets=1;dp.poolSizeCount=1;dp.pPoolSizes=&pool_size;OK(V(CreateDescriptorPool)(v->device,&dp,NULL,&v->descriptor_pool));
    da.descriptorPool=v->descriptor_pool;da.descriptorSetCount=1;da.pSetLayouts=&v->descriptors;OK(V(AllocateDescriptorSets)(v->device,&da,&v->set));
    pl.setLayoutCount=1;pl.pSetLayouts=&v->descriptors;pl.pushConstantRangeCount=1;pl.pPushConstantRanges=&push;OK(V(CreatePipelineLayout)(v->device,&pl,NULL,&v->layout));
    for(i=0;i<2;++i){VkShaderModuleCreateInfo sm={VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        sm.codeSize=i?sizeof(ssa_scene_frag):sizeof(ssa_scene_vert);sm.pCode=i?ssa_scene_frag:ssa_scene_vert;
        result=V(CreateShaderModule)(v->device,&sm,NULL,&shaders[i]);if(result!=VK_SUCCESS){if(shaders[0])V(DestroyShaderModule)(v->device,shaders[0],NULL);return 0;}
        stages[i].stage=i?VK_SHADER_STAGE_FRAGMENT_BIT:VK_SHADER_STAGE_VERTEX_BIT;stages[i].module=shaders[i];stages[i].pName="main";}
    vi.vertexBindingDescriptionCount=1;vi.pVertexBindingDescriptions=&vb;vi.vertexAttributeDescriptionCount=3;vi.pVertexAttributeDescriptions=va;
    ia.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;vp.viewportCount=vp.scissorCount=1;
    rs.polygonMode=VK_POLYGON_MODE_FILL;rs.cullMode=VK_CULL_MODE_NONE;rs.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE;rs.lineWidth=1;
    ms.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;ds.depthTestEnable=ds.depthWriteEnable=VK_TRUE;ds.depthCompareOp=VK_COMPARE_OP_GREATER_OR_EQUAL;
    blend[0].blendEnable=VK_TRUE;blend[0].srcColorBlendFactor=VK_BLEND_FACTOR_SRC_ALPHA;blend[0].dstColorBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    /* RGB still uses shader coverage; store zero alpha for the CPU RGB buffer
     * directly, avoiding a full-frame mask after the download. */
    blend[0].srcAlphaBlendFactor=VK_BLEND_FACTOR_ZERO;blend[0].dstAlphaBlendFactor=VK_BLEND_FACTOR_ZERO;
    blend[0].colorWriteMask=blend[1].colorWriteMask=15;
    cb.attachmentCount=3;cb.pAttachments=blend;dy.dynamicStateCount=2;dy.pDynamicStates=dynamic;
    pi.stageCount=2;pi.pStages=stages;pi.pVertexInputState=&vi;pi.pInputAssemblyState=&ia;pi.pViewportState=&vp;
    pi.pRasterizationState=&rs;pi.pMultisampleState=&ms;pi.pDepthStencilState=&ds;pi.pColorBlendState=&cb;pi.pDynamicState=&dy;pi.layout=v->layout;pi.renderPass=v->pass;
    /* The last three pipelines omit compact CPU surface output in resident
     * world, actor and surface passes. Shader specialization stays identical. */
    for(i=0;i<9;++i){unsigned type=i<6?i:i==8?4:i-6,kind=type&3;VkBool32 enabled[2]={type==4,type==5};
        VkSpecializationMapEntry entries[2]={{0,0,sizeof(VkBool32)},{1,sizeof(VkBool32),sizeof(VkBool32)}};
        VkSpecializationInfo specialization={2,entries,sizeof enabled,enabled};
        stages[0].pSpecializationInfo=stages[1].pSpecializationInfo=&specialization;
        /* Sprite triangles already obey the GBA wall silhouettes. Testing
         * world planes again would slice death/explosion art at the floor. */
        ds.depthTestEnable=(kind&1)?VK_FALSE:VK_TRUE;
        ds.depthWriteEnable=kind?VK_FALSE:VK_TRUE;
        /* Shadows retain destination RGB and surface metadata until the CPU
         * has composed decals/reflections. Alpha accumulates multiply coverage. */
        blend[0].colorWriteMask=kind>=2?VK_COLOR_COMPONENT_A_BIT:15;
        blend[1].colorWriteMask=kind>=2?0:15;blend[2].colorWriteMask=kind>=2 || i>=6?0:3;
        blend[0].srcAlphaBlendFactor=kind>=2?VK_BLEND_FACTOR_ONE:VK_BLEND_FACTOR_ZERO;
        blend[0].dstAlphaBlendFactor=kind>=2?VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA:VK_BLEND_FACTOR_ZERO;
        if(type==5){ds.depthTestEnable=ds.depthWriteEnable=VK_FALSE;
            blend[1].colorWriteMask=blend[2].colorWriteMask=0;}
        result=V(CreateGraphicsPipelines)(v->device,VK_NULL_HANDLE,1,&pi,NULL,&v->pipeline[i]);
        if(result!=VK_SUCCESS)break;
    }
    for(i=0;i<2;++i)V(DestroyShaderModule)(v->device,shaders[i],NULL);return result==VK_SUCCESS;
}
static int grow(void **owner,size_t *capacity,size_t count,size_t stride)
{
    size_t n;void *p;if(count<=*capacity)return 1;n=*capacity?*capacity:256;
    while(n<count){if(n>SIZE_MAX/2)return 0;n*=2;}if(n>SIZE_MAX/stride)return 0;
    p=realloc(*owner,n*stride);if(!p)return 0;*owner=p;*capacity=n;return 1;
}
/* Lookup tables preserve triangle submission order. Texture pointers are only
 * keys: contents are compared on first use each pass, so borrowed stack art,
 * palette-independent mip changes and allocator address reuse remain safe. */
static unsigned lookup_mix(uintptr_t value)
{
    uint64_t x=(uint64_t)value;x^=x>>33;x*=UINT64_C(0xff51afd7ed558ccd);x^=x>>33;
    return (unsigned)x;
}
static unsigned material_bucket(const SsaPcMaterial *m)
{
    unsigned h=lookup_mix((uintptr_t)m->pixels)^m->width*31u^m->height*131u;
    h^=m->fade*16381u^m->color*197u^m->transparent*257u^m->actor*521u^m->sky*1031u^m->decals*2053u^m->shadow*4093u;
    for(unsigned i=0;i<2;++i)h^=lookup_mix((uintptr_t)m->mip_pixels[i])^m->mip_width[i]*4099u^m->mip_height[i]*8191u;
    return h&(LOOKUP_BUCKETS-1);
}
static int material_equal(const SsaPcMaterial *k,const SsaPcMaterial *m)
{
    return k->fade==m->fade && k->pixels==m->pixels && k->width==m->width && k->height==m->height && k->color==m->color &&
        k->transparent==m->transparent && k->actor==m->actor && k->sky==m->sky && k->decals==m->decals && k->depth_test==m->depth_test && k->shadow==m->shadow && k->height_z==m->height_z &&
        !memcmp(k->mip_pixels,m->mip_pixels,sizeof m->mip_pixels) &&
        !memcmp(k->mip_width,m->mip_width,sizeof m->mip_width) && !memcmp(k->mip_height,m->mip_height,sizeof m->mip_height);
}
static void texture_cache_clear(SsaVulkanRenderer *v)
{
    for(size_t i=0;i<v->entry_count;++i)free(v->texture_entries[i].copy);
    v->entry_count=0;v->texture_count=256;memset(v->texture_buckets,0,sizeof v->texture_buckets);
}
static int texture_offset(SsaVulkanRenderer *v,const uint8_t *pixels,unsigned width,unsigned height,uint32_t *offset)
{
    size_t count=(size_t)width*height;TextureEntry *e;
    unsigned bucket=(lookup_mix((uintptr_t)pixels)^width*31u^height*131u)&(LOOKUP_BUCKETS-1),link=v->texture_buckets[bucket];
    if(!pixels || !count || count/width!=height)return 0;
    while(link){e=&v->texture_entries[link-1];
        if(e->address==(uintptr_t)pixels && e->width==width && e->height==height)break;
        link=e->next;}
    if(!link){uint8_t *copy;
        if(count>UINT32_MAX-v->texture_count || v->entry_count>=UINT_MAX ||
           !grow((void **)&v->cpu_textures,&v->texture_capacity,v->texture_count+count,sizeof(uint32_t)) ||
           !grow((void **)&v->texture_entries,&v->entry_capacity,v->entry_count+1,sizeof(TextureEntry)))return 0;
        copy=malloc(count);if(!copy)return 0;
        e=&v->texture_entries[v->entry_count++];
        *e=(TextureEntry){(uintptr_t)pixels,copy,count,width,height,(unsigned)v->texture_count,v->texture_buckets[bucket],0,1};
        v->texture_buckets[bucket]=(unsigned)v->entry_count;v->texture_count+=count;
    }else e=&v->texture_entries[link-1];
    if(e->seen!=v->texture_epoch){
        if(e->dirty || memcmp(e->copy,pixels,count)){
            memcpy(e->copy,pixels,count);
            for(size_t i=0;i<count;++i)v->cpu_textures[e->offset+i]=pixels[i];
            e->dirty=1;
        }
        e->seen=v->texture_epoch;
    }
    *offset=e->offset;return 1;
}
#include "vulkan_surfaces.inc"
static int background(void *context,SsaPcRenderer *r,const uint32_t *columns,
    const uint32_t *rows,const uint8_t *const art[180])
{
    SsaVulkanRenderer *v=context;uint32_t offsets[180];
    if(!v->recording || v->target!=r)return -1;
    if(!grow((void **)&v->sky_axes,&v->sky_capacity,(size_t)r->width+r->height,sizeof(uint32_t)))return -1;
    for(unsigned i=0;i<180;++i)offsets[i]=UINT32_MAX;
    memcpy(v->sky_axes,columns,(size_t)r->width*sizeof(uint32_t));
    for(unsigned y=v->first_row;y<v->end_row;++y){unsigned row=rows[y];
        if(row>=180 || !art[row])return -1;
        if(offsets[row]==UINT32_MAX && !texture_offset(v,art[row],640,1,&offsets[row]))return -1;
        v->sky_axes[r->width+y]=offsets[row];
    }
    v->sky_background=1;return 1;
}
static int begin(void *context,SsaPcRenderer *r,const uint32_t palette[256],double focal,unsigned first,unsigned row_end)
{
    SsaVulkanRenderer *v=context;
    if(v->failed || v->recording || first>=row_end || row_end>r->height)return -1;
    /* A new main scene abandons any stored frame left by a caller-side
     * failure before reflection/resume. Never finish stale scene pixels. */
    if(v->effects_main==r)v->effects_main=NULL;
    v->resident_owner=NULL;v->resident_pixels=NULL;
    if(v->post_target==r)v->post_target=NULL;
    if(v->motion_target==r && !(r->hardware_features&SSA_PC_MOTION))v->motion_target=NULL;
    v->first_row=first;v->end_row=row_end;
    v->sky_background=0;
    if(!grow((void **)&v->cpu_surfaces,&v->surface_capacity,4,sizeof(uint32_t)))return -1;
    memset(v->cpu_surfaces,0,16);v->surface_words=4;
    v->timing.overlapping_prepares+=v->render_pending || v->present_pending;
    v->capture_reflection=0;v->reflection_captured=NULL;v->ray_count=0;v->ray_table_count=0;
    if(!grow((void **)&v->cpu_textures,&v->texture_capacity,256,sizeof(uint32_t)))return -1;
    /* These cache arrays are CPU-only. Their previous GPU copy stays untouched
     * until the next upload waits for all users of that storage. */
    if(v->texture_count>TEXTURE_CACHE_TEXELS || v->entry_count>TEXTURE_CACHE_ENTRIES)texture_cache_clear(v);
    if(!v->texture_count)v->texture_count=256;
    if(!++v->texture_epoch){for(size_t i=0;i<v->entry_count;++i)v->texture_entries[i].seen=0;v->texture_epoch=1;}
    memcpy(v->cpu_textures,palette,256*sizeof(uint32_t));v->vertex_count=v->material_count=0;
    memset(v->material_buckets,0,sizeof v->material_buckets);
    v->scene_focal=focal;v->scale[0]=(float)(2*focal/r->width);v->scale[1]=(float)(-2*focal/r->height);v->target=r;v->recording=1;return 1;
}
static int triangle(void *context,const SsaPcVertex points[3],const SsaPcMaterial *m)
{
    SsaVulkanRenderer *v=context;size_t i,index;unsigned bucket,link;
    if(!v->recording)return -1;
    bucket=material_bucket(m);link=v->material_buckets[bucket];
    while(link && !material_equal(&v->keys[link-1],m))link=v->material_next[link-1];
    index=link?link-1:v->material_count;
    if(index==v->material_count){Material mat={0};
        if(v->material_count>=UINT32_C(0x1fffffff))return -1;
        if(v->material_count==v->material_capacity){size_t cap=v->material_capacity?v->material_capacity*2:256;
            Material *materials=realloc(v->cpu_materials,cap*sizeof(*materials));SsaPcMaterial *keys;unsigned *next;
            if(!materials)return -1;v->cpu_materials=materials;keys=realloc(v->keys,cap*sizeof(*keys));if(!keys)return -1;v->keys=keys;
            next=realloc(v->material_next,cap*sizeof(*next));if(!next)return -1;v->material_next=next;v->material_capacity=cap;}
        mat.code=m->color|(m->decals<<8)|(m->sky<<10)|(m->actor<<11)|(m->pixels?4096u:0u)|(m->transparent?8192u:0u)|(m->transparent==2?16384u:0u)|(m->shadow?32768u:0u);
        if(m->pixels){mat.width=m->width;mat.height=m->height;
            if(!texture_offset(v,m->pixels,m->width,m->height,&mat.offset))return -1;}
        if(m->mip_pixels[0])for(unsigned level=0;level<2;++level){
            mat.mips[level][1]=m->mip_width[level];mat.mips[level][2]=m->mip_height[level];
            if(!texture_offset(v,m->mip_pixels[level],m->mip_width[level],m->mip_height[level],&mat.mips[level][0]))return -1;}
        {float height=(float)m->height_z;memcpy(mat.surface,&height,4);}
        mat.surface[1]=m->fade;
        v->cpu_materials[index]=mat;v->keys[index]=*m;
        v->material_next[index]=v->material_buckets[bucket];v->material_buckets[bucket]=(unsigned)++v->material_count;
    }
    if(v->vertex_count>UINT32_MAX-3 || !grow((void **)&v->cpu_vertices,&v->vertex_capacity,v->vertex_count+3,sizeof(Vertex)))return -1;
    if(index>UINT32_C(0x1fffffff))return -1;
    for(i=0;i<3;++i){const SsaPcVertex *p=&points[i];v->cpu_vertices[v->vertex_count++]=(Vertex){(float)p->x,(float)p->y,(float)p->z,(float)p->u,(float)p->v,
        (uint32_t)index|(m->shadow?UINT32_C(0x20000000):0)|(m->actor && !m->depth_test?UINT32_C(0x80000000):0)|(m->depth_test==2?UINT32_C(0x40000000):0)};}
    return 1;
}
static uint32_t draw_flags(const SsaVulkanRenderer *v,size_t at){
    uint32_t m=v->cpu_vertices[at].material,flags=m&UINT32_C(0xa0000000);
    if(!flags && v->cpu_surfaces[0] &&
       (v->cpu_materials[m&UINT32_C(0x1fffffff)].code&768))flags|=UINT32_C(0x10000000);
    return flags;
}
#include "vulkan_reflections.inc"
#include "vulkan_post.inc"
static int submit(SsaVulkanRenderer *,SsaPcRenderer *,const SsaPcSample **,const ReflectionJob *,unsigned);
#include "vulkan_effects.inc"
#include "vulkan_compose.inc"
static int submit(SsaVulkanRenderer *v,SsaPcRenderer *r,const SsaPcSample **samples,const ReflectionJob *reflection,unsigned compact)
{
    if(!wait_pending(v))return 0;
    double start=wall_time(),submitted,completed;
    size_t texture_words=v->texture_count+(v->sky_background?(size_t)r->width+r->height:0);
    int new_textures=v->textures.size<texture_words*4;
    int composing=reflection!=NULL;
    int retain_surface=compact<3 && !composing && (r->hardware_features&(SSA_PC_AO|SSA_PC_MOTION)) && v->first_row==0 && v->end_row==r->height;
    unsigned cpu_copy=compact!=3 && compact!=5;
    size_t n=(size_t)r->width*r->height;VkDeviceSize colors=n*4,aux_offset=(colors+15)&~(VkDeviceSize)15,bytes=aux_offset+n*sizeof(SsaPcSample),zero=0;
    size_t first_pixel=(size_t)v->first_row*r->width,row_pixels=(size_t)(v->end_row-v->first_row)*r->width;
    VkDescriptorBufferInfo buffers[3];VkWriteDescriptorSet writes[3]={{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET},{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET},{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}};
    VkCommandBufferBeginInfo bi={VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};VkImageMemoryBarrier barrier={VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    VkBufferImageCopy copy={0};VkRenderPassBeginInfo pass={VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};VkClearValue clear[4]={0};
    VkViewport viewport={0,0,(float)r->width,(float)r->height,0,1};
    VkRect2D scissor={{0,(int32_t)v->first_row},{r->width,v->end_row-v->first_row}};
    VkMemoryBarrier host={VK_STRUCTURE_TYPE_MEMORY_BARRIER};VkSubmitInfo si={VK_STRUCTURE_TYPE_SUBMIT_INFO};unsigned i;
    if(compact==4)bytes=524288;else if(reflection)bytes=reflection->stride*4+8;else if(compact==2)bytes=colors;else if(compact)bytes=aux_offset+n*sizeof(SsaPcCompactSample);
    if(!target_size(v,r->width,r->height) || texture_words*4>v->properties.limits.maxStorageBufferRange ||
       v->material_count*sizeof(Material)>v->properties.limits.maxStorageBufferRange)return 0;
    if(!buffer_size(v,&v->surfaces,v->surface_words*4,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,BUFFER_UPLOAD) ||
       !buffer_size(v,&v->vertices,(v->vertex_count?v->vertex_count:1)*sizeof(Vertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,BUFFER_UPLOAD) ||
       !buffer_size(v,&v->textures,texture_words*4,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,BUFFER_UPLOAD) ||
       !buffer_size(v,&v->materials,(v->material_count?v->material_count:1)*sizeof(Material),VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,BUFFER_UPLOAD) ||
       !buffer_size(v,&v->upload,colors,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,BUFFER_UPLOAD) ||
       (cpu_copy && !buffer_size(v,&v->readback,bytes,VK_BUFFER_USAGE_TRANSFER_DST_BIT,BUFFER_READBACK)))return 0;
    if(compact==3 && !compose_all_prepare(v,r))return 0;
    if(compact>=4 && !water_prepare(v,r,compact==5))return 0;
    if(reflection && !reflection_prepare(v,r,reflection))return 0;
    if(v->capture_reflection && !buffer_size(v,&v->reflection_color,colors,
       VK_BUFFER_USAGE_TRANSFER_SRC_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,BUFFER_DEVICE))return 0;
    /* Preserve the main-view chart on the device before reflected views reuse
     * the attachments. Postprocessing only needs to upload composed RGB. */
    if(retain_surface && (aux_offset+n*sizeof(SsaPcSample)>v->properties.limits.maxStorageBufferRange ||
       !buffer_size(v,&v->post_input,aux_offset+n*sizeof(SsaPcSample),VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,BUFFER_DEVICE)))return 0;
    memcpy(v->surfaces.mapped,v->cpu_surfaces,v->surface_words*4);
    if(v->vertex_count)memcpy(v->vertices.mapped,v->cpu_vertices,v->vertex_count*sizeof(Vertex));
    if(new_textures)memcpy(v->textures.mapped,v->cpu_textures,v->texture_count*4);
    else memcpy(v->textures.mapped,v->cpu_textures,256*sizeof(uint32_t));
    for(size_t t=0;t<v->entry_count;++t){TextureEntry *e=&v->texture_entries[t];
        if(e->dirty && !new_textures)memcpy((uint32_t *)v->textures.mapped+e->offset,v->cpu_textures+e->offset,e->count*4);
        e->dirty=0;
    }
    if(v->material_count)memcpy(v->materials.mapped,v->cpu_materials,v->material_count*sizeof(Material));
    if(v->sky_background)memcpy((uint32_t *)v->textures.mapped+v->texture_count,v->sky_axes,((size_t)r->width+r->height)*4);
    else memcpy((uint8_t *)v->upload.mapped+first_pixel*4,r->pixels+first_pixel,row_pixels*4);
    buffers[0]=(VkDescriptorBufferInfo){v->textures.buffer,0,texture_words*4};
    buffers[1]=(VkDescriptorBufferInfo){v->materials.buffer,0,(v->material_count?v->material_count:1)*sizeof(Material)};
    buffers[2]=(VkDescriptorBufferInfo){v->surfaces.buffer,0,v->surface_words*4};
    for(i=0;i<3;++i){writes[i].dstSet=v->set;writes[i].dstBinding=i;writes[i].descriptorCount=1;writes[i].descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;writes[i].pBufferInfo=&buffers[i];}
    V(UpdateDescriptorSets)(v->device,3,writes,0,NULL);OK(V(ResetCommandPool)(v->device,v->pool,0));
    bi.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;OK(V(BeginCommandBuffer)(v->commands,&bi));
    barrier.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED;barrier.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;barrier.image=v->color.image;
    barrier.subresourceRange=(VkImageSubresourceRange){VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};barrier.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
    V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&barrier);
    copy.imageSubresource=(VkImageSubresourceLayers){VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
    copy.bufferOffset=first_pixel*4;copy.imageOffset.y=(int32_t)v->first_row;
    copy.imageExtent=(VkExtent3D){r->width,v->end_row-v->first_row,1};
    if(!v->sky_background)V(CmdCopyBufferToImage)(v->commands,v->upload.buffer,v->color.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
    barrier.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;barrier.newLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,0,0,NULL,0,NULL,1,&barrier);
    clear[3].color.float32[0]=FLT_MAX;clear[1].color.float32[2]=FLT_MAX;clear[2].depthStencil.depth=0;
    pass.renderPass=v->pass;pass.framebuffer=v->framebuffer;pass.renderArea=scissor;pass.clearValueCount=4;pass.pClearValues=clear;
    V(CmdBeginRenderPass)(v->commands,&pass,VK_SUBPASS_CONTENTS_INLINE);
    V(CmdSetViewport)(v->commands,0,1,&viewport);V(CmdSetScissor)(v->commands,0,1,&scissor);
    V(CmdBindDescriptorSets)(v->commands,VK_PIPELINE_BIND_POINT_GRAPHICS,v->layout,0,1,&v->set,0,NULL);
    V(CmdBindVertexBuffers)(v->commands,0,1,&v->vertices.buffer,&zero);{
        struct {float scale[2];uint32_t anisotropic,sky_axes,sky_width;} view={{v->scale[0],v->scale[1]},(r->hardware_features&SSA_PC_AF)!=0,(uint32_t)v->texture_count,r->width};
        V(CmdPushConstants)(v->commands,v->layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof view,&view);}
    if(v->sky_background){V(CmdBindPipeline)(v->commands,VK_PIPELINE_BIND_POINT_GRAPHICS,v->pipeline[5]);V(CmdDraw)(v->commands,3,1,0,0);}

    /* Complete world depth first, then preserve the caller's sorted actor
     * order. Normal scene submissions are just one draw per pass. */
    for(i=0;i<2;++i){size_t first=0;
        while(first<v->vertex_count){size_t last=first+3;uint32_t flags=draw_flags(v,first);
            unsigned actor=flags>>31,pipeline=(flags&UINT32_C(0x10000000))?4:actor+((flags>>28)&2);
            /* Resident passes consume full surface samples, never the CPU's
             * duplicate compact attachment. Keep all original capture paths. */
            if(compact>=3){if(pipeline<2)pipeline+=6;else if(pipeline==4)pipeline=8;}
            while(last<v->vertex_count && draw_flags(v,last)==flags)last+=3;
            if(actor==i){V(CmdBindPipeline)(v->commands,VK_PIPELINE_BIND_POINT_GRAPHICS,v->pipeline[pipeline]);
                V(CmdDraw)(v->commands,(uint32_t)(last-first),1,(uint32_t)first,0);}
            first=last;
        }
    }
    V(CmdEndRenderPass)(v->commands);
    if(compact>=4)water_commands(v,r,compact==5);
    else if(compact==3)compose_commands(v,r);
    else if(reflection)reflection_commands(v,r,reflection);
    else {
    V(CmdCopyImageToBuffer)(v->commands,v->color.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,v->readback.buffer,1,&copy);
    if(v->capture_reflection)V(CmdCopyImageToBuffer)(v->commands,v->color.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,v->reflection_color.buffer,1,&copy);
    copy.bufferOffset=aux_offset+first_pixel*(compact?sizeof(SsaPcCompactSample):sizeof(SsaPcSample));
    if(compact!=2)V(CmdCopyImageToBuffer)(v->commands,compact?v->compact.image:v->aux.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,v->readback.buffer,1,&copy);
    copy.bufferOffset=aux_offset+first_pixel*sizeof(SsaPcSample);
    if(retain_surface)V(CmdCopyImageToBuffer)(v->commands,v->aux.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,v->post_input.buffer,1,&copy);
    }
    host.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;host.dstAccessMask=VK_ACCESS_HOST_READ_BIT;
    V(CmdPipelineBarrier)(v->commands,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&host,0,NULL,0,NULL);
    OK(V(EndCommandBuffer)(v->commands));OK(V(ResetFences)(v->device,1,&v->fence));si.commandBufferCount=1;si.pCommandBuffers=&v->commands;
    submitted=wall_time();OK(V(QueueSubmit)(v->queue,1,&si,v->fence));v->render_pending=1;
    v->timing.wait+=wall_time()-submitted;
    if(cpu_copy){if(!wait_pending(v))return 0;}else ++v->timing.deferred_submissions;
    completed=wall_time();
    if(cpu_copy && !(v->readback.flags&VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)){
        VkMappedMemoryRange range={VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE};
        range.memory=v->readback.memory;range.size=VK_WHOLE_SIZE;
        OK(V(InvalidateMappedMemoryRanges)(v->device,1,&range));
    }
    if(compact>=3){/* Only water plane metadata is exposed; RGB stays on-device. */}
    else if(composing)reflection_readback(v,r,reflection);
    else if(compact){
        memcpy(r->pixels+first_pixel,(const uint8_t *)v->readback.mapped+first_pixel*4,row_pixels*4);
        if(retain_surface){v->post_target=r;v->post_width=r->width;v->post_height=r->height;}
        if(v->capture_reflection){v->reflection_captured=r;v->reflection_width=r->width;v->reflection_height=r->height;}
    }else {
    memcpy(r->pixels+first_pixel,(const uint8_t *)v->readback.mapped+first_pixel*4,row_pixels*4);
    *samples=(const SsaPcSample *)((const uint8_t *)v->readback.mapped+aux_offset);
    /* Unusual devices without cached host memory still get a bulk copy into
     * ordinary RAM before the scene performs per-component sample reads. */
    if(!(v->readback.flags&VK_MEMORY_PROPERTY_HOST_CACHED_BIT)){
        if(!grow((void **)&v->cpu_samples,&v->sample_capacity,n,sizeof(SsaPcSample)))return 0;
        memcpy(v->cpu_samples+first_pixel,*samples+first_pixel,row_pixels*sizeof(SsaPcSample));*samples=v->cpu_samples;
    }
    if(retain_surface){v->post_target=r;v->post_width=r->width;v->post_height=r->height;}
    if(v->capture_reflection){v->reflection_captured=r;v->reflection_width=r->width;v->reflection_height=r->height;}
    }
    v->timing.prepare+=submitted-start;v->timing.readback+=wall_time()-completed;++v->timing.passes;
    v->timing.reflection_passes+=composing;v->timing.compact_passes+=compact==1;v->timing.color_passes+=compact==2;
    v->timing.scene_readback_bytes+=compact==4?524288:!cpu_copy?0:row_pixels*(composing || compact==2?4:compact?12:20)+(composing?8:0);
    v->timing.effects_metadata_bytes+=compact==4?524288:0;
    v->timing.scene_upload_bytes+=row_pixels*(composing?(reflection->resident?4:8):0)+(composing?1024:0)+
        (v->sky_background?((size_t)r->width+r->height)*4:row_pixels*4);
    return 1;
}
static int end(void *context,SsaPcRenderer *r,const SsaPcSample **samples)
{
    SsaVulkanRenderer *v=context;int result;
    if(!v->recording || v->target!=r)return -1;
    result=submit(v,r,samples,NULL,0);v->recording=0;v->target=NULL;
    if(!result){v->failed=1;return -1;}return 1;
}
static int end_compact(void *context,SsaPcRenderer *r,unsigned no_cpu_surfaces,const SsaPcCompactSample **samples){
    SsaVulkanRenderer *v=context;const SsaPcSample *unused=NULL;size_t stride=((size_t)r->width*r->height+3)&~(size_t)3;
    if(!v->recording || v->target!=r)return -1;
    if(!no_cpu_surfaces && !v->cpu_surfaces[0])return 0;
    int result=submit(v,r,&unused,NULL,1);v->recording=0;v->target=NULL;
    if(!result){v->failed=1;return -1;}
    *samples=(const SsaPcCompactSample *)((const uint8_t *)v->readback.mapped+stride*4);
    if(!(v->readback.flags&VK_MEMORY_PROPERTY_HOST_CACHED_BIT)){
        size_t n=(size_t)r->width*r->height,first=(size_t)v->first_row*r->width,count=(size_t)(v->end_row-v->first_row)*r->width;
        if(!grow((void **)&v->cpu_samples,&v->sample_capacity,n,sizeof(SsaPcSample))){v->failed=1;return -1;}
        SsaPcCompactSample *copy=(SsaPcCompactSample *)v->cpu_samples;
        memcpy(copy+first,*samples+first,count*sizeof(*copy));*samples=copy;
    }
    return 1;
}
static int end_color(void *context,SsaPcRenderer *r,unsigned no_cpu_surfaces){
    SsaVulkanRenderer *v=context;const SsaPcSample *unused=NULL;
    if(!v->recording || v->target!=r)return -1;
    if(!no_cpu_surfaces && !v->cpu_surfaces[0])return 0;
    int result=submit(v,r,&unused,NULL,2);v->recording=0;v->target=NULL;
    if(!result){v->failed=1;return -1;}return 1;
}
static int reflection_end(void *context,SsaPcRenderer *r,const SsaWaterRender *water,
    uint32_t *output,unsigned key,unsigned shadows,unsigned decals){
    SsaVulkanRenderer *v=context;const SsaPcSample *unused=NULL;
    size_t stride=((size_t)r->width*r->height+3)&~(size_t)3;
    if(!v->recording || v->target!=r)return -1;
    /* Explicit compatibility fallback before touching the active pass. */
    if(!water || !output || !water->palette || water->distance_dither || water->width!=r->width || water->height!=r->height ||
       (decals && !v->cpu_surfaces[0]) || stride>(v->properties.limits.maxStorageBufferRange-1024)/20 ||
       (r->width+7)/8>v->properties.limits.maxComputeWorkGroupCount[0] ||
       (v->end_row-v->first_row+7)/8>v->properties.limits.maxComputeWorkGroupCount[1])return 0;
    unsigned resident=v->reflection_source && v->reflection_source->pixels==output &&
        v->reflection_width==r->width && v->reflection_height==r->height;
    ReflectionJob job={water,output,key,shadows,stride,resident};int result=submit(v,r,&unused,&job,0);
    v->recording=0;v->target=NULL;if(!result){v->failed=1;return -1;}return 1;
}
static void reflection_source(void *context,SsaPcRenderer *r){
    SsaVulkanRenderer *v=context;v->reflection_source=r && v->reflection_captured==r?r:NULL;
    v->reflection_captured=NULL;
}
typedef struct RowJob {SsaPcRows run;void *context;volatile LONG next;unsigned end;} RowJob;
static void row_job(RowJob *job)
{
    for(;;){unsigned first=(unsigned)InterlockedExchangeAdd(&job->next,16),end;
        if(first>=job->end)break;end=first+16;if(end>job->end)end=job->end;
        job->run(job->context,first,end);}
}
static void CALLBACK row_worker(PTP_CALLBACK_INSTANCE instance,void *context,PTP_WORK work)
{(void)instance;(void)work;row_job(context);}
static void rows(void *context,unsigned first,unsigned end,SsaPcRows run,void *data)
{
    SsaVulkanRenderer *v=context;RowJob job={run,data,(LONG)first,end};PTP_WORK work;double start=wall_time();
    if(!v->workers || end-first<64){run(data,first,end);v->timing.effects+=wall_time()-start;return;}
    work=CreateThreadpoolWork(row_worker,&job,&v->worker_environment);
    if(!work){run(data,first,end);v->timing.effects+=wall_time()-start;return;}
    /* Bounded workers plus the render thread. Jobs never call Vulkan,
     * gameplay or audio and cannot survive the current synchronous frame. */
    for(unsigned i=0;i<v->worker_count;++i)SubmitThreadpoolWork(work);
    row_job(&job);WaitForThreadpoolWorkCallbacks(work,FALSE);CloseThreadpoolWork(work);
    v->timing.effects+=wall_time()-start;
}
#include "vulkan_present.inc"
static int initialize(SsaVulkanRenderer *v)
{
    PFN_vkCreateInstance create;VkApplicationInfo app={VK_STRUCTURE_TYPE_APPLICATION_INFO};VkInstanceCreateInfo ci={VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    VkDebugUtilsMessengerCreateInfoEXT debug={VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
    const char *layer="VK_LAYER_KHRONOS_validation";
    const char *extensions[]={VK_KHR_SURFACE_EXTENSION_NAME,VK_KHR_WIN32_SURFACE_EXTENSION_NAME,VK_EXT_DEBUG_UTILS_EXTENSION_NAME};
    VkPhysicalDevice *devices;uint32_t count=0,i,best=0;float priority=1;VkPhysicalDeviceFeatures features={0};
    VkDeviceQueueCreateInfo qi={VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};VkDeviceCreateInfo di={VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    VkCommandPoolCreateInfo cp={VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};VkCommandBufferAllocateInfo ca={VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};VkFenceCreateInfo fi={VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    int validation=GetEnvironmentVariableA("SSA_VULKAN_VALIDATION",NULL,0)!=0;
    v->loader=LoadLibraryW(L"vulkan-1.dll");if(!v->loader)return 0;
    v->get=(PFN_vkGetInstanceProcAddr)(void *)GetProcAddress(v->loader,"vkGetInstanceProcAddr");if(!v->get)return 0;
    create=(PFN_vkCreateInstance)v->get(NULL,"vkCreateInstance");if(!create)return 0;
    app.pApplicationName="Serious Sam Advance PC";app.apiVersion=VK_API_VERSION_1_0;ci.pApplicationInfo=&app;
    ci.enabledExtensionCount=validation?3:2;ci.ppEnabledExtensionNames=extensions;v->presentation_available=1;
    if(validation){ci.enabledLayerCount=1;ci.ppEnabledLayerNames=&layer;
        debug.messageSeverity=VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;debug.messageType=VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT|VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT|VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        debug.pfnUserCallback=debug_message;debug.pUserData=v;ci.pNext=&debug;}
    if(create(&ci,NULL,&v->instance)!=VK_SUCCESS){
        ci.enabledExtensionCount=validation?1:0;ci.ppEnabledExtensionNames=extensions+2;v->presentation_available=0;
        OK(create(&ci,NULL,&v->instance));}
#define LOAD_INSTANCE(name) v->name=(PFN_vk##name)v->get(v->instance,"vk" #name);if(!v->name)return 0;
    INSTANCE_FUNCTIONS(LOAD_INSTANCE)
    if(v->presentation_available){PRESENT_INSTANCE_FUNCTIONS(LOAD_INSTANCE)}
#undef LOAD_INSTANCE
    if(validation){PFN_vkCreateDebugUtilsMessengerEXT fn=(PFN_vkCreateDebugUtilsMessengerEXT)v->get(v->instance,"vkCreateDebugUtilsMessengerEXT");
        v->destroy_debug=(PFN_vkDestroyDebugUtilsMessengerEXT)v->get(v->instance,"vkDestroyDebugUtilsMessengerEXT");
        if(!fn || !v->destroy_debug)return 0;OK(fn(v->instance,&debug,NULL,&v->debug));}
    OK(V(EnumeratePhysicalDevices)(v->instance,&count,NULL));if(!count)return 0;devices=calloc(count,sizeof(*devices));if(!devices)return 0;
    if(V(EnumeratePhysicalDevices)(v->instance,&count,devices)!=VK_SUCCESS){free(devices);return 0;}
    for(i=0;i<count;++i){VkPhysicalDeviceProperties p;VkPhysicalDeviceFeatures f;VkQueueFamilyProperties *queues;uint32_t n=0,j;unsigned score;
        V(GetPhysicalDeviceProperties)(devices[i],&p);V(GetPhysicalDeviceFeatures)(devices[i],&f);
        if(!f.independentBlend || p.deviceType==VK_PHYSICAL_DEVICE_TYPE_CPU)continue;
        V(GetPhysicalDeviceQueueFamilyProperties)(devices[i],&n,NULL);queues=calloc(n,sizeof(*queues));if(!queues)continue;
        V(GetPhysicalDeviceQueueFamilyProperties)(devices[i],&n,queues);
        for(j=0;j<n;++j)if(queues[j].queueCount && ((queues[j].queueFlags&(VK_QUEUE_GRAPHICS_BIT|VK_QUEUE_COMPUTE_BIT))==(VK_QUEUE_GRAPHICS_BIT|VK_QUEUE_COMPUTE_BIT)))break;free(queues);if(j==n)continue;
        score=p.deviceType==VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU?3:p.deviceType==VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU?2:1;
        if(score>best){best=score;v->physical=devices[i];v->family=j;v->properties=p;}}
    free(devices);if(!v->physical)return 0;
    {const VkFormat formats[]={VK_FORMAT_B8G8R8A8_UNORM,VK_FORMAT_R32G32B32A32_SFLOAT,VK_FORMAT_D32_SFLOAT};
        const VkFormatFeatureFlags flags[]={VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT|VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT,VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT,VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT};
        for(i=0;i<3;++i){VkFormatProperties p;V(GetPhysicalDeviceFormatProperties)(v->physical,formats[i],&p);if((p.optimalTilingFeatures&flags[i])!=flags[i])return 0;}}
    V(GetPhysicalDeviceMemoryProperties)(v->physical,&v->memory);features.independentBlend=VK_TRUE;
    {VkPhysicalDeviceFeatures available;V(GetPhysicalDeviceFeatures)(v->physical,&available);
        v->device_effects=available.shaderFloat64 && available.shaderInt64 && v->properties.limits.maxPerStageDescriptorStorageBuffers>=6;
        if(v->device_effects)features.shaderFloat64=features.shaderInt64=VK_TRUE;}
    qi.queueFamilyIndex=v->family;qi.queueCount=1;qi.pQueuePriorities=&priority;di.queueCreateInfoCount=1;di.pQueueCreateInfos=&qi;di.pEnabledFeatures=&features;
    const char *swap_extension=VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    if(v->presentation_available){uint32_t n=0;v->presentation_available=0;
        if(V(EnumerateDeviceExtensionProperties)(v->physical,NULL,&n,NULL)==VK_SUCCESS && n){
            VkExtensionProperties *list=malloc((size_t)n*sizeof(*list));
            if(list && V(EnumerateDeviceExtensionProperties)(v->physical,NULL,&n,list)==VK_SUCCESS)
                for(uint32_t j=0;j<n;++j)if(!strcmp(list[j].extensionName,swap_extension))v->presentation_available=1;
            free(list);}
        if(v->presentation_available){di.enabledExtensionCount=1;di.ppEnabledExtensionNames=&swap_extension;}}
    OK(V(CreateDevice)(v->physical,&di,NULL,&v->device));
#define LOAD_DEVICE(name) v->name=(PFN_vk##name)v->GetDeviceProcAddr(v->device,"vk" #name);if(!v->name)return 0;
    DEVICE_FUNCTIONS(LOAD_DEVICE)
    if(v->presentation_available){PRESENT_DEVICE_FUNCTIONS(LOAD_DEVICE)}
#undef LOAD_DEVICE
    V(GetDeviceQueue)(v->device,v->family,0,&v->queue);if(!pipeline_new(v))return 0;
    cp.queueFamilyIndex=v->family;OK(V(CreateCommandPool)(v->device,&cp,NULL,&v->pool));
    ca.commandPool=v->pool;ca.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;ca.commandBufferCount=1;OK(V(AllocateCommandBuffers)(v->device,&ca,&v->commands));
    OK(V(CreateFence)(v->device,&fi,NULL,&v->fence));
    if(v->presentation_available){
        OK(V(CreateCommandPool)(v->device,&cp,NULL,&v->present_pool));ca.commandPool=v->present_pool;
        OK(V(AllocateCommandBuffers)(v->device,&ca,&v->present_commands));
        OK(V(CreateFence)(v->device,&fi,NULL,&v->present_fence));}
    {SYSTEM_INFO info;GetSystemInfo(&info);
        unsigned threads=info.dwNumberOfProcessors/2;if(threads>8)threads=8;
        v->worker_count=threads>1?threads-1:0;
        if(v->worker_count)v->workers=CreateThreadpool(NULL);}
    if(v->workers){InitializeThreadpoolEnvironment(&v->worker_environment);
        SetThreadpoolThreadMaximum(v->workers,v->worker_count);SetThreadpoolCallbackPool(&v->worker_environment,v->workers);}
    v->backend=(SsaPcHardware){v,begin,triangle,end,postprocess,rows,surfaces,reflection_end,reflection_source,end_compact,background,end_color,
        defer,overlay_rect,finish,resident_readback,effects_supported,device_godray,water_store,water_reflect,effects_resume};return 1;
}
SsaVulkanRenderer *ssa_vulkan_open(void)
{
    SsaVulkanRenderer *v=calloc(1,sizeof(*v));if(!v)return NULL;
    if(!initialize(v)){ssa_vulkan_close(v);return NULL;}
    fprintf(stderr,"Vulkan hardware renderer: %s\n",v->properties.deviceName);return v;
}
void ssa_vulkan_close(SsaVulkanRenderer *v)
{
    if(!v)return;
    if(v->workers){DestroyThreadpoolEnvironment(&v->worker_environment);CloseThreadpool(v->workers);}
    if(v->device && V(DeviceWaitIdle))V(DeviceWaitIdle)(v->device);
    if(v->device)ssa_vulkan_present_reset(v);
    if(v->acquired)V(DestroySemaphore)(v->device,v->acquired,NULL);
    if(v->surface)V(DestroySurfaceKHR)(v->instance,v->surface,NULL);
    for(unsigned i=0;i<15;++i)free(v->default_decals[i]);
    buffer_free(v,&v->surfaces);free(v->cpu_surfaces);
    if(v->fence)V(DestroyFence)(v->device,v->fence,NULL);
    if(v->pool)V(DestroyCommandPool)(v->device,v->pool,NULL);
    if(v->present_fence)V(DestroyFence)(v->device,v->present_fence,NULL);
    if(v->present_pool)V(DestroyCommandPool)(v->device,v->present_pool,NULL);
    if(v->framebuffer)V(DestroyFramebuffer)(v->device,v->framebuffer,NULL);
    image_free(v,&v->color);image_free(v,&v->aux);image_free(v,&v->depth);image_free(v,&v->compact);
    buffer_free(v,&v->vertices);buffer_free(v,&v->textures);buffer_free(v,&v->materials);buffer_free(v,&v->upload);buffer_free(v,&v->readback);
    for(unsigned i=0;i<9;++i)if(v->pipeline[i])V(DestroyPipeline)(v->device,v->pipeline[i],NULL);
    buffer_free(v,&v->post_input);buffer_free(v,&v->post_work);
    effect_pipeline_free(v,&v->ray_pipeline);effect_pipeline_free(v,&v->ray_image_pipeline);effect_pipeline_free(v,&v->water_pipeline);
    effect_pipeline_free(v,&v->post_image);
    buffer_free(v,&v->ray_data);buffer_free(v,&v->ray_lookup);buffer_free(v,&v->ray_samples);buffer_free(v,&v->main_samples);
    buffer_free(v,&v->effect_scratch);buffer_free(v,&v->water_mask);buffer_free(v,&v->water_meta);buffer_free(v,&v->water_info);
    free(v->device_rays);free(v->ray_tables);free(v->water_planes);free(v->ray_bins.words);
    buffer_free(v,&v->resident);buffer_free(v,&v->overlay);free(v->overlay_rects);free(v->overlay_bins.words);
    if(v->compose_pipeline)V(DestroyPipeline)(v->device,v->compose_pipeline,NULL);
    if(v->compose_layout)V(DestroyPipelineLayout)(v->device,v->compose_layout,NULL);
    if(v->compose_pool)V(DestroyDescriptorPool)(v->device,v->compose_pool,NULL);
    if(v->compose_descriptors)V(DestroyDescriptorSetLayout)(v->device,v->compose_descriptors,NULL);
    buffer_free(v,&v->reflection_input);buffer_free(v,&v->reflection_work);
    buffer_free(v,&v->reflection_color);
    if(v->reflection_pipeline)V(DestroyPipeline)(v->device,v->reflection_pipeline,NULL);
    if(v->reflection_layout)V(DestroyPipelineLayout)(v->device,v->reflection_layout,NULL);
    if(v->reflection_pool)V(DestroyDescriptorPool)(v->device,v->reflection_pool,NULL);
    if(v->reflection_descriptors)V(DestroyDescriptorSetLayout)(v->device,v->reflection_descriptors,NULL);
    if(v->post_pipeline)V(DestroyPipeline)(v->device,v->post_pipeline,NULL);
    if(v->post_layout)V(DestroyPipelineLayout)(v->device,v->post_layout,NULL);
    if(v->post_pool)V(DestroyDescriptorPool)(v->device,v->post_pool,NULL);
    if(v->post_descriptors)V(DestroyDescriptorSetLayout)(v->device,v->post_descriptors,NULL);
    if(v->layout)V(DestroyPipelineLayout)(v->device,v->layout,NULL);
    if(v->descriptor_pool)V(DestroyDescriptorPool)(v->device,v->descriptor_pool,NULL);
    if(v->descriptors)V(DestroyDescriptorSetLayout)(v->device,v->descriptors,NULL);
    if(v->pass)V(DestroyRenderPass)(v->device,v->pass,NULL);
    if(v->device && V(DestroyDevice))V(DestroyDevice)(v->device,NULL);
    if(v->debug && v->destroy_debug)v->destroy_debug(v->instance,v->debug,NULL);
    if(v->instance && V(DestroyInstance))V(DestroyInstance)(v->instance,NULL);
    if(v->loader)FreeLibrary(v->loader);
    texture_cache_clear(v);free(v->texture_entries);free(v->material_next);free(v->sky_axes);
    free(v->cpu_vertices);free(v->cpu_materials);free(v->keys);free(v->cpu_textures);free(v->cpu_samples);free(v);
}
const SsaPcHardware *ssa_vulkan_backend(SsaVulkanRenderer *v){return v?&v->backend:NULL;}
const char *ssa_vulkan_device(const SsaVulkanRenderer *v){return v?v->properties.deviceName:"unavailable";}
unsigned ssa_vulkan_validation_errors(const SsaVulkanRenderer *v){return v?v->errors:0;}
unsigned ssa_vulkan_present_available(const SsaVulkanRenderer *v){return v && v->presentation_available && !v->presentation_failed && !v->failed;}
SsaVulkanTiming ssa_vulkan_timing(const SsaVulkanRenderer *v){return v?v->timing:(SsaVulkanTiming){0};}
int ssa_vulkan_flush(SsaVulkanRenderer *v){return v && !v->failed && wait_pending(v);}
#else
SsaVulkanRenderer *ssa_vulkan_open(void){return NULL;}
void ssa_vulkan_close(SsaVulkanRenderer *v){(void)v;}
const SsaPcHardware *ssa_vulkan_backend(SsaVulkanRenderer *v){(void)v;return NULL;}
const char *ssa_vulkan_device(const SsaVulkanRenderer *v){(void)v;return "not built";}
unsigned ssa_vulkan_validation_errors(const SsaVulkanRenderer *v){(void)v;return 0;}
unsigned ssa_vulkan_present_available(const SsaVulkanRenderer *v){(void)v;return 0;}
SsaVulkanTiming ssa_vulkan_timing(const SsaVulkanRenderer *v){(void)v;return (SsaVulkanTiming){0};}
int ssa_vulkan_flush(SsaVulkanRenderer *v){(void)v;return 0;}
int ssa_vulkan_present(SsaVulkanRenderer *v,void *window,const uint32_t *pixels,unsigned w,unsigned h,unsigned vsync)
{(void)v;(void)window;(void)pixels;(void)w;(void)h;(void)vsync;return 0;}
void ssa_vulkan_present_reset(SsaVulkanRenderer *v){(void)v;}
int ssa_vulkan_present_device(SsaVulkanRenderer *v,void *window,SsaPcRenderer *r,unsigned vsync)
{(void)v;(void)window;(void)r;(void)vsync;return 0;}
#endif
