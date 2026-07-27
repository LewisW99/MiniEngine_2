#version 330 core
layout(location=0) in vec3 aPos;
layout(location=3) in ivec4 aBoneIndices;
layout(location=4) in vec4 aBoneWeights;
uniform mat4 u_Model;
uniform mat4 u_LightViewProj;
uniform bool u_SkinningEnabled;
uniform mat4 u_Bones[64];
void main()
{
    mat4 skin=mat4(1.0);
    if(u_SkinningEnabled && dot(aBoneWeights,vec4(1.0))>0.0)
    {
        skin=mat4(0.0);
        for(int index=0;index<4;++index) if(aBoneIndices[index]>=0 && aBoneWeights[index]>0.0) skin+=u_Bones[aBoneIndices[index]]*aBoneWeights[index];
    }
    gl_Position=u_LightViewProj*u_Model*skin*vec4(aPos,1.0);
}
