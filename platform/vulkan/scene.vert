#version 450
layout(location=0) in vec3 position;
layout(location=1) in vec2 uv;
layout(location=2) in uint material;
layout(constant_id=1) const bool backgroundEnabled=false;
layout(push_constant) uniform View {vec2 scale;uint anisotropic;uint skyAxes;uint skyWidth;} view;
layout(location=0) out vec2 texcoord;
layout(location=1) out float distanceZ;
layout(location=2) flat out uint mat;
void main() {
    if(backgroundEnabled){
        gl_Position=vec4(gl_VertexIndex==1?3.0:-1.0,gl_VertexIndex==2?3.0:-1.0,0.0,1.0);
        texcoord=vec2(0);distanceZ=0;mat=0u;return;
    }
    // Reversed depth retains precision in large maps. CPU clips at0.05 units.
    // Coplanar shirt priority changes only clip depth, preserving early-Z,
    // screen placement, UVs and the unbiased distance used by CPU effects.
    gl_Position=vec4(position.xy*view.scale,(material&0x40000000u)!=0u?0.050001:0.05,position.z);
    texcoord=uv; distanceZ=position.z; mat=material&0x1fffffffu;
}
