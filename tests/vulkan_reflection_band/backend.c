/* Test-only copy inspection, full-copy reference and unconsumed-row poisoning. */
#define ssa_vulkan_open band_original_open
#define ssa_vulkan_close band_original_close
#include "../../platform/win32/vulkan_renderer.c"
#undef ssa_vulkan_open
#undef ssa_vulkan_close
static SsaVulkanRenderer *band_owner;
static PFN_vkCmdCopyImageToBuffer original_copy;
static unsigned band_mode,band_copies,ray_copies;
static uint64_t copied_pixels,full_pixels;
static void require(int ok,const char *what)
{
    if(!ok){fprintf(stderr,"reflection band fixture: %s\n",what);exit(1);}
}
void ssa_band_mode(unsigned mode)
{
    require(mode<3,"invalid mode");
    if(band_owner)require(ssa_vulkan_flush(band_owner),"pending mode switch");
    band_mode=mode;
}
static VKAPI_ATTR void VKAPI_CALL copy_image(VkCommandBuffer c,VkImage image,VkImageLayout layout,VkBuffer buffer,uint32_t count,const VkBufferImageCopy *regions)
{
    SsaVulkanRenderer *v=band_owner;VkBufferImageCopy copy;
    if(image==v->color.image && buffer==v->effect_scratch.buffer){
        require(count==1 && v->effects_main && v->effects_main!=v->target,"reflection owner/region");
        copy=regions[0];
        require(copy.imageExtent.width==v->width && copy.imageExtent.depth==1 && !copy.imageOffset.x && !copy.imageOffset.z && !copy.bufferRowLength && !copy.bufferImageHeight,"copy layout");
        if(v->ray_count){
            require(!copy.bufferOffset && !copy.imageOffset.y && copy.imageExtent.height==v->height,"godray copy must remain full");++ray_copies;
        }else{
            require(copy.bufferOffset==(VkDeviceSize)v->first_row*v->width*4 && copy.imageOffset.y==(int32_t)v->first_row && copy.imageExtent.height==v->end_row-v->first_row,"absolute row offsets");
            require(v->first_row<v->end_row && v->end_row<=v->height,"row bounds");
            ++band_copies;full_pixels+=(uint64_t)v->width*v->height;
            if(band_mode==1){copy.bufferOffset=0;copy.imageOffset.y=0;copy.imageExtent.height=v->height;}
            else if(band_mode==2){
                v->CmdFillBuffer(c,buffer,0,(VkDeviceSize)v->width*v->height*4,0xdeadbeefu);
                VkMemoryBarrier b={VK_STRUCTURE_TYPE_MEMORY_BARRIER};b.srcAccessMask=b.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
                v->CmdPipelineBarrier(c,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,1,&b,0,NULL,0,NULL);
            }
            copied_pixels+=(uint64_t)copy.imageExtent.width*copy.imageExtent.height;
        }
        regions=&copy;
    }
    original_copy(c,image,layout,buffer,count,regions);
}
SsaVulkanRenderer *ssa_vulkan_open(void)
{
    require(!band_owner,"concurrent instance");SsaVulkanRenderer *v=band_original_open();if(!v)return NULL;
    band_owner=v;band_copies=ray_copies=0;copied_pixels=full_pixels=0;
    original_copy=v->CmdCopyImageToBuffer;v->CmdCopyImageToBuffer=copy_image;return v;
}
void ssa_vulkan_close(SsaVulkanRenderer *v)
{
    require(v==band_owner && !ssa_vulkan_validation_errors(v),"owner/validation");
#ifndef SSA_BAND_BENCH
    require(band_copies>0 && ray_copies>0,"coverage");
    require(band_mode==1?copied_pixels==full_pixels:copied_pixels<full_pixels,"copy reduction");
#endif
    fprintf(stderr,"REFLECTION_BAND mode=%u bands=%u rays=%u copied_pixels=%llu full_pixels=%llu\n",band_mode,band_copies,ray_copies,(unsigned long long)copied_pixels,(unsigned long long)full_pixels);
    band_original_close(v);band_owner=NULL;
}
