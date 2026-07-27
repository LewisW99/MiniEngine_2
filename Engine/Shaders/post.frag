#version 330 core
in vec2 vUV;
uniform sampler2D u_SceneTexture;
uniform sampler2D u_LutTexture;
uniform float u_Gamma;
uniform float u_Exposure;
uniform float u_Contrast;
uniform float u_Saturation;
uniform bool u_Vignette;
uniform float u_VignetteStrength;
uniform float u_ChromaticAberration;
uniform bool u_RetroEnabled;
uniform bool u_ColorBanding;
uniform bool u_OrderedDithering;
uniform int u_ColorLevels;
uniform int u_ToneMapping;
uniform bool u_BloomEnabled;
uniform float u_BloomIntensity;
uniform float u_BloomThreshold;
uniform float u_BloomSoftKnee;
uniform int u_BloomLevels;
uniform bool u_Fxaa;
uniform vec2 u_InverseResolution;
uniform bool u_UseLut;
uniform float u_LutIntensity;
uniform float u_LutSize;
out vec4 FragColor;
float Luma(vec3 c){return dot(c,vec3(0.2126,0.7152,0.0722));}
vec3 Scene(vec2 uv){return texture(u_SceneTexture,clamp(uv,vec2(0),vec2(1))).rgb;}
vec3 Fxaa(vec2 uv){vec3 m=Scene(uv);float lM=Luma(m),lN=Luma(Scene(uv+vec2(0,-u_InverseResolution.y))),lS=Luma(Scene(uv+vec2(0,u_InverseResolution.y))),lW=Luma(Scene(uv+vec2(-u_InverseResolution.x,0))),lE=Luma(Scene(uv+vec2(u_InverseResolution.x,0)));float low=min(lM,min(min(lN,lS),min(lW,lE))),high=max(lM,max(max(lN,lS),max(lW,lE)));if(high-low<max(0.0312,high*0.125))return m;vec2 dir=vec2(-(lN-lS),lW-lE);dir=clamp(dir/max(abs(dir.x)+abs(dir.y),0.0001),vec2(-1),vec2(1))*u_InverseResolution;return 0.5*(Scene(uv+dir*0.5)+Scene(uv-dir*0.5));}
vec3 ToneMap(vec3 color){color=max(color*u_Exposure,vec3(0));if(u_ToneMapping==0)return clamp(color,0,1);if(u_ToneMapping==1)return color/(color+vec3(1));if(u_ToneMapping==2){vec3 x=max(color-0.004,0);return clamp((x*(6.2*x+0.5))/(x*(6.2*x+1.7)+0.06),0,1);}return clamp((color*(2.51*color+0.03))/(color*(2.43*color+0.59)+0.14),0,1);}
vec3 Lut(vec3 color){float size=max(u_LutSize,2);float blue=clamp(color.b,0,1)*(size-1);float low=floor(blue),high=min(low+1,size-1);float width=size*size;vec2 uvLow=vec2((clamp(color.r,0,1)*(size-1)+low*size+0.5)/width,(clamp(color.g,0,1)*(size-1)+0.5)/size);vec2 uvHigh=vec2((clamp(color.r,0,1)*(size-1)+high*size+0.5)/width,uvLow.y);return mix(texture(u_LutTexture,uvLow).rgb,texture(u_LutTexture,uvHigh).rgb,fract(blue));}
float Bayer4(vec2 p){int x=int(mod(p.x,4)),y=int(mod(p.y,4));float v[16]=float[16](0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5);return v[y*4+x]/16.0-0.5;}
void main(){float chroma=clamp(u_ChromaticAberration,0,0.03);vec2 offset=(vUV-0.5)*chroma;vec3 color;if(chroma>0){color.r=Scene(vUV+offset).r;color.g=Scene(vUV).g;color.b=Scene(vUV-offset).b;}else color=u_Fxaa?Fxaa(vUV):Scene(vUV);
 if(u_BloomEnabled&&u_BloomLevels>0){vec3 bloom=vec3(0);float total=0;for(int level=1;level<=5;level++){if(level>u_BloomLevels)break;float lod=float(level);vec2 offset=u_InverseResolution*exp2(lod);vec3 samples[5]=vec3[5](textureLod(u_SceneTexture,vUV,lod).rgb,textureLod(u_SceneTexture,vUV+vec2(offset.x,0),lod).rgb,textureLod(u_SceneTexture,vUV-vec2(offset.x,0),lod).rgb,textureLod(u_SceneTexture,vUV+vec2(0,offset.y),lod).rgb,textureLod(u_SceneTexture,vUV-vec2(0,offset.y),lod).rgb);for(int tap=0;tap<5;tap++){vec3 sampleColor=samples[tap];float brightness=max(max(sampleColor.r,sampleColor.g),sampleColor.b);float knee=max(u_BloomThreshold*u_BloomSoftKnee,0.0001);float soft=clamp((brightness-u_BloomThreshold+knee)/(2.0*knee),0,1);float contribution=max(brightness-u_BloomThreshold,0)+soft*soft*knee;float weight=(tap==0?2.0:1.0)/exp2(lod-1.0);bloom+=sampleColor*(contribution/max(brightness,0.0001))*weight;total+=weight;}}color+=bloom/max(total,0.0001)*u_BloomIntensity;}
 color=ToneMap(color);color=(color-0.5)*max(u_Contrast,0)+0.5;float luminance=Luma(color);color=mix(vec3(luminance),color,max(u_Saturation,0));if(u_UseLut)color=mix(color,Lut(color),clamp(u_LutIntensity,0,1));if(u_Vignette){vec2 centered=vUV*2-1;float factor=1-dot(centered,centered)*clamp(u_VignetteStrength,0,1.5);color*=clamp(factor,0.35,1);}if(u_RetroEnabled&&u_ColorBanding){float levels=float(max(u_ColorLevels,2));if(u_OrderedDithering)color+=Bayer4(gl_FragCoord.xy)/levels;color=floor(clamp(color,0,1)*levels)/levels;}color=pow(max(color,vec3(0)),vec3(1.0/max(u_Gamma,0.0001)));FragColor=vec4(color,1);}
