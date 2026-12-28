#define main effects_matrix
#include "../test_vulkan_effects.c"
#undef main
void ssa_band_mode(unsigned mode);
int main(int argc,char **argv)
{
    CHECK(argc==2);
    for(unsigned mode=0;mode<3;++mode){
        checks=draws=max_planes=0;pixels=reflections=rays=0;
        ssa_band_mode(mode);CHECK(effects_matrix(argc,argv)==0);
    }
    return 0;
}
