/* Reuse every effects assertion, including reflected rays and interrupted water. */
#define main effects_matrix
#include "../test_vulkan_effects.c"
#undef main
void ssa_ray_image_test_mode(unsigned mode);
int main(int argc,char **argv)
{
    CHECK(argc==2);
    for(unsigned mode=0;mode<4;++mode){
        checks=draws=max_planes=0;pixels=reflections=rays=0;
        ssa_ray_image_test_mode(mode);
        CHECK(effects_matrix(argc,argv)==0);
    }
    return 0;
}
