#version 330 core
in vec3 vNormal;
in vec3 vWorldPos;
in vec2 vUV;
uniform vec3 u_Albedo;
uniform vec3 u_Tint;
uniform vec3 u_AmbientColor;
uniform vec3 u_CameraPos;
uniform bool u_UseTexture;
uniform sampler2D u_AlbedoTex;
uniform sampler2D u_NormalTex;
uniform sampler2D u_RoughnessTex;
uniform sampler2D u_MetallicTex;
uniform sampler2D u_AmbientOcclusionTex;
uniform sampler2D u_EmissionTex;
uniform sampler2D u_EnvironmentTex;
uniform sampler2D u_LightmapTex;
uniform sampler2D u_ShadowAtlas;
uniform bool u_UseEnvironmentMap;
uniform bool u_UseNormalMap;
uniform bool u_UseRoughnessMap;
uniform bool u_UseMetallicMap;
uniform bool u_UseAmbientOcclusionMap;
uniform bool u_UseEmissionMap;
uniform bool u_UseLightmap;
uniform vec2 u_LightmapUvScale;
uniform vec2 u_LightmapUvOffset;
uniform vec3 u_BakedLighting;
uniform float u_Roughness;
uniform float u_Metallic;
uniform float u_AmbientOcclusion;
uniform float u_EmissionStrength;
uniform vec2 u_MaterialTiling;
uniform vec2 u_MaterialOffset;
uniform float u_Opacity;
uniform int u_BlendMode;
uniform int u_RenderMode;
uniform bool u_RetroEnabled;
uniform bool u_ColorBanding;
uniform bool u_OrderedDithering;
uniform int u_ColorLevels;
uniform int u_DitherMatrix;
uniform int u_ShadingModel;
uniform bool u_FlatShading;
uniform bool u_AffineWarp;
uniform bool u_DistanceFog;
uniform float u_FogStart;
uniform float u_FogEnd;
uniform vec3 u_FogColor;
const int MAX_LIGHTS=16;
uniform int u_LightCount;
uniform vec4 u_LightPositionType[MAX_LIGHTS];
uniform vec4 u_LightDirectionRange[MAX_LIGHTS];
uniform vec4 u_LightColorIntensity[MAX_LIGHTS];
uniform vec4 u_LightSpotAngles[MAX_LIGHTS];
const int MAX_SHADOW_SLICES=16;
uniform int u_ShadowCount;
uniform mat4 u_ShadowMatrices[MAX_SHADOW_SLICES];
uniform vec4 u_ShadowRects[MAX_SHADOW_SLICES];
uniform vec4 u_ShadowMeta[MAX_SHADOW_SLICES];
uniform int u_ShadowFilter[MAX_SHADOW_SLICES];
out vec4 FragColor;
const float PI=3.14159265359;
float Bayer2(vec2 p){int x=int(mod(p.x,2.0)),y=int(mod(p.y,2.0));float v[4]=float[4](0,2,3,1);return v[y*2+x]/4.0-0.5;}
float Bayer4(vec2 p){int x=int(mod(p.x,4.0)),y=int(mod(p.y,4.0));float v[16]=float[16](0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5);return v[y*4+x]/16.0-0.5;}
float Dither(vec2 p){if(u_DitherMatrix<=2)return Bayer2(p);if(u_DitherMatrix>=8)return Bayer4(floor(p*0.5))+Bayer2(p)*0.25;return Bayer4(p);}
vec3 ResolveNormal(vec2 uv){vec3 N=normalize(vNormal);if(!u_UseNormalMap)return N;vec3 dp1=dFdx(vWorldPos),dp2=dFdy(vWorldPos);vec2 duv1=dFdx(uv),duv2=dFdy(uv);vec3 T=normalize(dp1*duv2.y-dp2*duv1.y);vec3 B=normalize(-dp1*duv2.x+dp2*duv1.x);vec3 map=texture(u_NormalTex,uv).xyz*2.0-1.0;return normalize(mat3(T,B,N)*map);}
float DistributionGGX(vec3 N,vec3 H,float r){float a=r*r,a2=a*a,n=max(dot(N,H),0.0),n2=n*n,d=n2*(a2-1.0)+1.0;return a2/max(PI*d*d,0.0001);}
float GeometrySchlick(float n,float r){float k=(r+1.0);k=k*k/8.0;return n/(n*(1.0-k)+k);}
vec3 Fresnel(float c,vec3 f0){return f0+(1.0-f0)*pow(clamp(1.0-c,0.0,1.0),5.0);}
vec2 EnvironmentUv(vec3 direction){direction=normalize(direction);return vec2(atan(direction.z,direction.x)/(2.0*PI)+0.5,asin(clamp(direction.y,-1.0,1.0))/PI+0.5);}
float RangeAttenuation(float distanceToLight,float range){if(distanceToLight>=range)return 0.0;float n=distanceToLight/max(range,0.001);float smoothFactor=max(1.0-n*n,0.0);return smoothFactor*smoothFactor/max(1.0+distanceToLight*distanceToLight,1.0);}
void ResolveLight(int index,out vec3 L,out vec3 radiance){
 vec4 positionType=u_LightPositionType[index];vec4 directionRange=u_LightDirectionRange[index];vec4 colorIntensity=u_LightColorIntensity[index];int type=int(positionType.w+0.5);float attenuation=1.0;
 if(type==0){L=normalize(-directionRange.xyz);}else{vec3 delta=positionType.xyz-vWorldPos;float distanceToLight=length(delta);L=distanceToLight>0.0001?delta/distanceToLight:vec3(0,1,0);attenuation=RangeAttenuation(distanceToLight,directionRange.w);if(type==2){float cone=dot(-L,normalize(directionRange.xyz));attenuation*=smoothstep(u_LightSpotAngles[index].y,u_LightSpotAngles[index].x,cone);}if(type==3)attenuation*=1.25;}
 radiance=colorIntensity.rgb*max(colorIntensity.a,0.0)*attenuation*u_LightSpotAngles[index].z;
}
float ShadowVisibility(int lightIndex,vec3 normal,vec3 lightDirection){
 for(int slice=0;slice<MAX_SHADOW_SLICES;slice++){if(slice>=u_ShadowCount)break;if(int(u_ShadowMeta[slice].x+0.5)!=lightIndex)continue;vec4 clip=u_ShadowMatrices[slice]*vec4(vWorldPos+normal*u_ShadowMeta[slice].w,1.0);if(clip.w<=0.0)continue;vec3 projected=clip.xyz/clip.w*0.5+0.5;if(projected.x<0.0||projected.x>1.0||projected.y<0.0||projected.y>1.0||projected.z<0.0||projected.z>1.0)continue;vec4 rect=u_ShadowRects[slice];vec2 atlasUv=rect.xy+projected.xy*rect.zw;float bias=max(u_ShadowMeta[slice].z*(1.0-dot(normal,lightDirection)),u_ShadowMeta[slice].z*0.25);vec2 texel=1.0/vec2(textureSize(u_ShadowAtlas,0));if(u_ShadowFilter[slice]==0)return projected.z-bias<=texture(u_ShadowAtlas,atlasUv).r?1.0:0.0;float visible=0.0;for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++)visible+=projected.z-bias<=texture(u_ShadowAtlas,atlasUv+vec2(x,y)*texel).r?1.0:0.0;return visible/9.0;}
 return 1.0;
}
void main(){
 vec2 uv=vUV*u_MaterialTiling+u_MaterialOffset;if(u_RetroEnabled&&u_AffineWarp)uv=floor(uv*128.0)/128.0;
 vec4 albedoSample=u_UseTexture?texture(u_AlbedoTex,uv):vec4(u_Albedo,1.0);vec3 baseColor=albedoSample.rgb*u_Tint;float alpha=albedoSample.a*u_Opacity;if(u_BlendMode==1&&alpha<0.5)discard;
 vec3 N=u_FlatShading?normalize(cross(dFdx(vWorldPos),dFdy(vWorldPos))):ResolveNormal(uv);N=faceforward(N,-normalize(u_CameraPos-vWorldPos),N);vec3 V=normalize(u_CameraPos-vWorldPos);
 if(u_RenderMode==1){FragColor=vec4(baseColor,alpha);return;}if(u_RenderMode==2){FragColor=vec4(abs(reflect(-V,N)),alpha);return;}if(u_RenderMode==4){FragColor=vec4(N*0.5+0.5,alpha);return;}
 if(u_RenderMode==5){float heat=clamp(length(fwidth(vWorldPos))*8.0,0.0,1.0);FragColor=vec4(heat,0.1,1.0-heat,1.0);return;}if(u_RenderMode==6){float density=clamp(length(fwidth(N))*12.0,0.0,1.0);FragColor=vec4(density,1.0-density,0.15,1.0);return;}if(u_RenderMode==7){vec2 texel=max(fwidth(uv),vec2(0.00001));float resolution=clamp(0.002/max(texel.x,texel.y),0.0,1.0);FragColor=vec4(1.0-resolution,resolution,0.2,1.0);return;}if(u_RenderMode==8){FragColor=vec4(floor(baseColor*8.0)/8.0,alpha);return;}
 float rough=clamp(u_UseRoughnessMap?texture(u_RoughnessTex,uv).r:u_Roughness,0.04,1.0);float metal=clamp(u_UseMetallicMap?texture(u_MetallicTex,uv).r:u_Metallic,0.0,1.0);float ao=clamp(u_UseAmbientOcclusionMap?texture(u_AmbientOcclusionTex,uv).r:u_AmbientOcclusion,0.0,1.0);vec3 emission=(u_UseEmissionMap?texture(u_EmissionTex,uv).rgb:baseColor)*max(u_EmissionStrength,0.0);
 vec3 environment=u_UseEnvironmentMap?texture(u_EnvironmentTex,EnvironmentUv(reflect(-V,N))).rgb:vec3(0);vec3 baked=u_UseLightmap?texture(u_LightmapTex,vUV*u_LightmapUvScale+u_LightmapUvOffset).rgb:u_BakedLighting;vec3 color=baseColor*u_AmbientColor*ao*baked+emission;
 if(u_ShadingModel==2)color=baseColor*baked+emission;else for(int i=0;i<MAX_LIGHTS;i++){if(i>=u_LightCount)break;vec3 L,radiance;ResolveLight(i,L,radiance);radiance*=ShadowVisibility(i,N,L);float nDotL=max(dot(N,L),0.0);if(nDotL<=0.0)continue;if(u_ShadingModel==1){color+=baseColor*radiance*nDotL;}else{vec3 H=normalize(V+L);vec3 f0=mix(vec3(0.04),baseColor,metal);float D=DistributionGGX(N,H,rough);float G=GeometrySchlick(max(dot(N,V),0.0),rough)*GeometrySchlick(nDotL,rough);vec3 F=Fresnel(max(dot(H,V),0.0),f0);vec3 spec=(D*G*F)/max(4.0*max(dot(N,V),0.0)*nDotL,0.001);vec3 kd=(1.0-F)*(1.0-metal);color+=(kd*baseColor/PI+spec)*radiance*nDotL;}}
 if(u_ShadingModel==0)color+=environment*mix(vec3(0.08),mix(vec3(0.04),baseColor,metal),metal)*(1.0-rough*0.7);
 if(u_DistanceFog){float amount=clamp((distance(u_CameraPos,vWorldPos)-u_FogStart)/max(u_FogEnd-u_FogStart,0.001),0.0,1.0);color=mix(color,u_FogColor,amount);}if(u_RetroEnabled&&u_ColorBanding){float levels=float(max(u_ColorLevels,2));if(u_OrderedDithering)color+=Dither(gl_FragCoord.xy)/levels;color=floor(clamp(color,0.0,1.0)*levels)/levels;}FragColor=vec4(color,clamp(alpha,0.0,1.0));
}
