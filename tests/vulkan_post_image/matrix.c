/* Preserve every existing composition assertion, exercise capability fallbacks. */
#define main composition_matrix
#include "../test_vulkan_compose.c"
#undef main
void ssa_post_image_test_mode(unsigned mode);
int main(int argc,char **argv)
{
    CHECK(argc==2);
    for(unsigned mode=0;mode<4;++mode){
        ssa_post_image_test_mode(mode);
        CHECK(composition_matrix(argc,argv)==0);
    }
    return 0;
}
