#pragma once
// GLES3 screen-space renderer for Lucent. The god-ray detector/scatter shaders are
// adapted from GodRays 1.0.4 by TheRealBatu (used with permission, GPLv3).
// Exposure metering is adapted from Auto-Exposure by Electrocharge; the GL import
// patching approach is from Custom Buffers by chr (chromehaert), MIT (see NOTICES.md).
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <ctime>
#include "config.hpp"
namespace lucent {
inline void log(const char* text){__android_log_print(ANDROID_LOG_INFO,"Lucent","%s",text);}
inline constexpr const char* vertex=R"GLSL(#version 300 es
precision highp float;
out vec2 uv;
void main(){vec2 p=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));uv=p;gl_Position=vec4(p*2.0-1.0,0.0,1.0);}
)GLSL";
// Source detection: compact bright sun/moon candidate with sky context and HUD exclusion.
inline constexpr const char* locate=R"GLSL(#version 300 es
precision highp float;
in vec2 uv;out vec4 frag;uniform sampler2D scene,previous;uniform highp sampler2D depthTex;uniform float threshold,historyValid,historyBlend,depthValid,depthClear;
bool usableDepth=false;
float farDepth(vec2 p){return 1.-smoothstep(.0001,.0015,abs(texelFetch(depthTex,clamp(ivec2(p*vec2(textureSize(depthTex,0))),ivec2(0),textureSize(depthTex,0)-1),0).r-depthClear));}
float sourceDepth(vec2 p){return usableDepth?farDepth(p):1.;}
float packRadius(float r){return r+(usableDepth?.5:0.);}
float lum(vec3 c){return dot(c,vec3(.2126,.7152,.0722));}
float sky(vec3 c){float blue=smoothstep(.035,.13,c.b-c.r)*smoothstep(.025,.10,c.b-c.g)*smoothstep(.22,.45,c.b)*smoothstep(.29,.45,c.r)*smoothstep(.40,.56,lum(c));float warm=smoothstep(.09,.22,c.r-c.g)*smoothstep(.055,.17,c.g-c.b)*smoothstep(.35,.55,c.r);float night=smoothstep(.10,.32,c.b)*smoothstep(.15,.5,lum(c))*(1.-smoothstep(.05,.25,c.r-c.b));return max(max(blue,warm),night);}
float core(vec3 c){float white=smoothstep(max(.78,threshold-.12),.99,min(c.r,min(c.g,c.b)));float tint=smoothstep(max(.68,threshold-.16),.96,max(c.r,max(c.g,c.b)))*smoothstep(.50,.86,lum(c))*smoothstep(.40,.72,min(c.r,min(c.g,c.b)));return max(white,tint*.8);}
vec3 at(vec2 p){ivec2 sz=textureSize(scene,0);return texelFetch(scene,clamp(ivec2(p*vec2(sz)),ivec2(0),sz-1),0).rgb;}
bool hud(vec2 p){return (p.x<.285&&p.y>.81)||(p.x>.435&&p.x<.555&&p.y>.945)||(p.y<.085&&p.x>.32&&p.x<.68)||(p.x<.245&&p.y<.57)||(p.x>.855&&p.y<.43);}
vec3 skyContext(vec2 p,vec2 invAspect){float n=0.,brightness=0.;for(int j=0;j<8;j++){float a=float(j)*.785398;vec2 d=vec2(cos(a),sin(a))*invAspect;vec3 a0=at(p+d*.065),a1=at(p+d*.115);float s0=sky(a0),s1=sky(a1);float q=.85*s0+.15*s1;n+=q;brightness+=lum(a0)*.85*s0+lum(a1)*.15*s1;}return vec3(n/8.,brightness/max(n,.001),0.);}
void main(){vec4 old=historyValid>.5?texture(previous,vec2(.5)):vec4(.5,.5,0,0);vec2 asp=vec2(float(textureSize(scene,0).x)/float(textureSize(scene,0).y),1);vec2 invAspect=1.0/asp;
 if(depthValid>.5){int farCount=0,nearCount=0;for(int y=0;y<12;y++)for(int x=0;x<20;x++){vec2 p=(vec2(float(x),float(y))+.5)/vec2(20,12);float d=farDepth(p);if(d>.95)farCount++;if(d<.05)nearCount++;}usableDepth=farCount>=3&&nearCount>=3;}
 old.a=old.a>=.5?old.a-.5:old.a;float best=0.;vec2 peak=old.xy;
 for(int y=0;y<96;y++)for(int x=0;x<160;x++){vec2 p=(vec2(float(x),float(y))+.5)/vec2(160,96);if(hud(p))continue;vec3 c=at(p);float q=core(c)*sourceDepth(p);if(q<.10)continue;vec3 sc=skyContext(p,invAspect);float distance=length((p-old.xy)*asp);float prior=(old.a>.01&&distance<max(.06,old.a*1.8))?1.0:0.0;float contrast=lum(c)-.25*(lum(at(p+vec2(.08,0)*invAspect))+lum(at(p-vec2(.08,0)*invAspect))+lum(at(p+vec2(0,.08)))+lum(at(p-vec2(0,.08))));float score=q*max(smoothstep(.10,.45,sc.x),prior*.78)*smoothstep(.03,.20,contrast)*max(smoothstep(.78,.97,min(c.r,min(c.g,c.b))),prior);if(score>best){best=score;peak=p;}}
 if(old.a>.01){float search=max(.055,old.a*1.55);for(int y=-16;y<=16;y++)for(int x=-16;x<=16;x++){vec2 d=vec2(float(x),float(y))*search/16.;if(length(d)>search)continue;vec2 p=old.xy+d*invAspect;if(any(lessThan(p,vec2(0)))||any(greaterThan(p,vec2(1)))||hud(p))continue;vec3 c=at(p);float q=core(c)*sourceDepth(p);if(q<.10)continue;float contrast=lum(c)-.25*(lum(at(p+vec2(.08,0)*invAspect))+lum(at(p-vec2(.08,0)*invAspect))+lum(at(p+vec2(0,.08)))+lum(at(p-vec2(0,.08))));float score=q*.82*smoothstep(.03,.20,contrast);if(score>best){best=score;peak=p;}}}
 if(best<.045){frag=vec4(old.xy,0.0,packRadius(old.a*.82));return;}
 vec2 sum=vec2(0);float mass=0.;for(int y=-10;y<=10;y++)for(int x=-10;x<=10;x++){vec2 d=vec2(float(x),float(y))*.12/10.;if(length(d)>.12)continue;vec2 p=peak+d*invAspect;if(any(lessThan(p,vec2(0)))||any(greaterThan(p,vec2(1)))||hud(p))continue;vec3 sampleColor=at(p);float q=core(sampleColor)*sourceDepth(p);if(q<.12)continue;float weight=q*exp(-dot(d,d)*95.);sum+=p*weight;mass+=weight;}
 if(mass<.35){frag=vec4(old.xy,0.,packRadius(old.a*.82));return;}
 vec2 center=sum/mass;float radius=clamp(sqrt(mass)*.012*.65,.018,.105);bool nearOld=old.a>.01&&length((center-old.xy)*asp)<max(.075,old.a*1.6);if(nearOld){radius=max(radius,old.a*.985);center=mix(old.xy,center,mix(historyBlend,.85,smoothstep(.025,.075,length((center-old.xy)*asp))));}
 float visibility=clamp(mass/max(1.,4.*pow(radius/.012,2.))*1.8,0.,1.)*smoothstep(.045,.32,best)*clamp(core(at(peak)),0.,1.);if(nearOld&&old.z>.004&&visibility>.004)visibility=mix(old.z,visibility,.55);
 frag=vec4(center,visibility,packRadius(radius));
}
)GLSL";
inline constexpr const char* scatter=R"GLSL(#version 300 es
precision highp float;
in vec2 uv;out vec4 frag;uniform sampler2D scene;uniform sampler2D sourceTex;uniform highp sampler2D depthTex;uniform float density,decay,depthValid,depthClear;uniform int samples;
float lum(vec3 c){return dot(c,vec3(.2126,.7152,.0722));}
float sky(vec3 c){return max(smoothstep(.035,.13,c.b-c.r)*smoothstep(.025,.10,c.b-c.g)*smoothstep(.22,.45,c.b)*smoothstep(.29,.45,c.r)*smoothstep(.40,.56,lum(c)),max(smoothstep(.09,.22,c.r-c.g)*smoothstep(.055,.17,c.g-c.b)*smoothstep(.35,.55,c.r),smoothstep(.10,.32,c.b)*smoothstep(.15,.5,lum(c))*(1.-smoothstep(.05,.25,c.r-c.b))));}
void main(){vec4 light=texture(sourceTex,vec2(.5));if(light.z<.004){frag=vec4(0);return;}vec2 aspect=vec2(float(textureSize(scene,0).x)/float(textureSize(scene,0).y),1);vec2 delta=light.xy-uv;float radius=length(delta*aspect);vec2 stepUv=delta*density/float(samples);vec2 p=uv;float energy=0.,total=0.,w=1.;
 bool useDepth=depthValid>.5&&light.a>=.5;float aperture=max(light.a-(light.a>=.5?.5:0.),.02);float halo=max(.16,aperture*3.2);
 for(int i=0;i<64;i++){if(i>=samples)break;p+=stepUv;if(any(lessThan(p,vec2(0)))||any(greaterThan(p,vec2(1))))break;vec3 c=texture(scene,p).rgb;float d=length((p-light.xy)*aspect);float disk=(1.-smoothstep(aperture*.8,aperture*1.6,d))*smoothstep(.65,.92,min(c.r,min(c.g,c.b)));float air=sky(c)*exp(-d*d/(halo*halo));float transmission=useDepth?1.-smoothstep(.0001,.0015,abs(texelFetch(depthTex,clamp(ivec2(p*vec2(textureSize(depthTex,0))),ivec2(0),textureSize(depthTex,0)-1),0).r-depthClear)):1.;energy+=max(disk,air*.7)*transmission*w;total+=w;w*=decay;}
 float falloff=exp(-radius*2.25/max(.45,density));vec3 sun=texture(scene,light.xy).rgb;vec3 tint=mix(vec3(1.,.91,.77),vec3(.90,.96,1.),smoothstep(.04,.32,sun.b-sun.r));frag=vec4(tint*energy/max(total,.001)*light.z*falloff,1.);
}
)GLSL";
inline constexpr const char* bright=R"GLSL(#version 300 es
precision highp float;in vec2 uv;out vec4 frag;uniform sampler2D scene;uniform float threshold;
void main(){vec3 c=texture(scene,uv).rgb;float l=dot(c,vec3(.2126,.7152,.0722));frag=vec4(c*smoothstep(threshold,min(1.,threshold+.25),l),1.);}
)GLSL";
inline constexpr const char* blur=R"GLSL(#version 300 es
precision highp float;in vec2 uv;out vec4 frag;uniform sampler2D scene;uniform vec2 direction;
void main(){vec2 px=direction/vec2(textureSize(scene,0));vec3 c=texture(scene,uv).rgb*.227027;c+=texture(scene,uv+px*1.384615).rgb*.316216;c+=texture(scene,uv-px*1.384615).rgb*.316216;c+=texture(scene,uv+px*3.230769).rgb*.070270;c+=texture(scene,uv-px*3.230769).rgb*.070270;frag=vec4(c,1.);}
)GLSL";
// Final pass: sun/moon rays + bloom + screen-space fog blend + tint/temperature/contrast/saturation/exposure.
inline constexpr const char* finalShader=R"GLSL(#version 300 es
precision highp float;
in vec2 uv;
out vec4 frag;
uniform sampler2D scene,rays,bloomTex;
uniform float intensity,bloomIntensity,fogDensity,contrast,saturation,temperature,exposure,tintOn,highlightRoll;
uniform vec3 fogColor,tint;
vec3 grade(vec3 c){
 // Temperature (neutral at 0).
 vec3 warm=vec3(1.12,1.0,0.88);
 vec3 cool=vec3(0.90,0.99,1.15);
 vec3 temp=mix(cool,warm,clamp(temperature*0.5+0.5,0.0,1.0));
 c*=mix(vec3(1.0),temp,clamp(abs(temperature),0.0,1.0));

 // Ambient tint is multiplicative; neutral when tintOn==0 or tint==1,1,1.
 c*=mix(vec3(1.0),max(tint,vec3(0.0)),clamp(tintOn,0.0,1.0));

 // Exposure in linear-ish space. At neutral (exposure==1, highlightRoll==0) this is identity for 0..1.
 vec3 lin=pow(max(c,vec3(0.0)),vec3(2.2))*max(exposure,0.0);
 float hr=clamp(highlightRoll,0.0,1.0);
 if(hr>0.0001){
  float t=mix(4.0,1.0,hr);
  vec3 over=max(lin-vec3(t),vec3(0.0));
  float denom=max(1.0-t,0.0001);
  vec3 shoulder=vec3(t)+denom*(1.0-exp(-over/denom));
  lin=mix(lin,shoulder,step(vec3(t),lin));
 }
 c=pow(clamp(lin,vec3(0.0),vec3(1.0)),vec3(1.0/2.2));

 // Contrast/saturation (neutral at 1.0).
 c=(c-0.5)*contrast+0.5;
 float l=dot(c,vec3(0.2126,0.7152,0.0722));
 c=mix(vec3(l),c,saturation);
 return clamp(c,0.0,1.0);
}
void main(){
 vec4 sceneColor=texture(scene,uv);
 vec3 col=clamp(sceneColor.rgb,0.0,1.0);
 vec3 glow=texture(rays,uv).rgb*max(intensity,0.0)*(1.0-col)+texture(bloomTex,uv).rgb*max(bloomIntensity,0.0);
 col=clamp(col+glow,0.0,1.0);
 float fogAmount=clamp(fogDensity*(1.15-0.35*dot(col,vec3(0.2126,0.7152,0.0722))),0.0,0.85);
 col=mix(col,clamp(fogColor,vec3(0.0),vec3(1.0)),fogAmount);
 frag=vec4(grade(col),sceneColor.a);
}
)GLSL";
inline GLuint shader(GLenum type,const char* source){GLuint s=glCreateShader(type);if(!s)return 0;glShaderSource(s,1,&source,nullptr);glCompileShader(s);GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok){char m[512]{};glGetShaderInfoLog(s,sizeof(m),nullptr,m);__android_log_print(ANDROID_LOG_ERROR,"Lucent","shader: %s",m);glDeleteShader(s);return 0;}return s;}
inline GLuint program(const char* fs){GLuint v=shader(GL_VERTEX_SHADER,vertex),f=shader(GL_FRAGMENT_SHADER,fs);if(!v||!f){if(v)glDeleteShader(v);if(f)glDeleteShader(f);return 0;}GLuint p=glCreateProgram();if(!p){glDeleteShader(v);glDeleteShader(f);return 0;}glAttachShader(p,v);glAttachShader(p,f);glLinkProgram(p);glDeleteShader(v);glDeleteShader(f);GLint ok=0;glGetProgramiv(p,GL_LINK_STATUS,&ok);if(!ok){char m[512]{};glGetProgramInfoLog(p,sizeof(m),nullptr,m);__android_log_print(ANDROID_LOG_ERROR,"Lucent","program: %s",m);glDeleteProgram(p);return 0;}return p;}
struct State {
 GLint draw=0, read=0, prog=0, vao=0, active=0, viewport[4]{};
 GLint tex0=0, tex1=0, tex2=0, pbo=0;
 GLboolean masks[4]{}, caps[10]{};
 static constexpr GLenum flags[] = {GL_BLEND, GL_DEPTH_TEST, GL_STENCIL_TEST, GL_CULL_FACE, GL_SCISSOR_TEST,
                                    GL_RASTERIZER_DISCARD, GL_DITHER, GL_SAMPLE_ALPHA_TO_COVERAGE,
                                    GL_SAMPLE_COVERAGE, GL_POLYGON_OFFSET_FILL};
 State() {
  glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
  glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
  glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
  glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
  glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
  glGetIntegerv(GL_VIEWPORT, viewport);
  glGetBooleanv(GL_COLOR_WRITEMASK, masks);
  glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pbo);
  glActiveTexture(GL_TEXTURE0); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
  glActiveTexture(GL_TEXTURE1); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex1);
  glActiveTexture(GL_TEXTURE2); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex2);
  glActiveTexture(static_cast<GLenum>(active));
  for (int i = 0; i < 10; ++i) { caps[i] = glIsEnabled(flags[i]); glDisable(flags[i]); }
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
 }
 ~State() {
  glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(read));
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(draw));
  glUseProgram(static_cast<GLuint>(prog));
  glBindVertexArray(static_cast<GLuint>(vao));
  glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
  glColorMask(masks[0], masks[1], masks[2], masks[3]);
  for (int i = 0; i < 10; ++i) { if (caps[i]) glEnable(flags[i]); else glDisable(flags[i]); }
  glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(tex0));
  glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(tex1));
  glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(tex2));
  glActiveTexture(static_cast<GLenum>(active));
  glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(pbo));
 }
};
struct Target {GLuint texture=0,fbo=0;int w=0,h=0;GLenum format=0;
 void release(){if(fbo)glDeleteFramebuffers(1,&fbo);if(texture)glDeleteTextures(1,&texture);*this={};}
 bool resize(int width,int height,GLenum fmt=GL_RGBA8){if(texture&&w==width&&h==height&&format==fmt)return true;release();glGenTextures(1,&texture);glBindTexture(GL_TEXTURE_2D,texture);glTexStorage2D(GL_TEXTURE_2D,1,fmt,width,height);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);glGenFramebuffers(1,&fbo);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,fbo);glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture,0);if(glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){release();return false;}w=width;h=height;format=fmt;return true;}
};
struct DepthTarget {
 GLuint texture=0,fbo=0;int w=0,h=0;GLenum format=0;
 void release(){if(fbo)glDeleteFramebuffers(1,&fbo);if(texture)glDeleteTextures(1,&texture);*this={};}
 bool resize(int width,int height,GLenum fmt){if(texture&&w==width&&h==height&&format==fmt)return true;release();glGenTextures(1,&texture);glBindTexture(GL_TEXTURE_2D,texture);glTexStorage2D(GL_TEXTURE_2D,1,fmt,width,height);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);glGenFramebuffers(1,&fbo);glBindFramebuffer(GL_FRAMEBUFFER,fbo);glFramebufferTexture2D(GL_FRAMEBUFFER,fmt==GL_DEPTH24_STENCIL8?GL_DEPTH_STENCIL_ATTACHMENT:GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,texture,0);GLenum none=GL_NONE;glDrawBuffers(1,&none);glReadBuffer(GL_NONE);if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){release();return false;}w=width;h=height;format=fmt;return true;}
 bool capture(int width,int height,GLint samples,float& clear){glBindFramebuffer(GL_READ_FRAMEBUFFER,0);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);GLint bits=0,stencil=0;glGetIntegerv(GL_DEPTH_BITS,&bits);glGetIntegerv(GL_STENCIL_BITS,&stencil);glGetFloatv(GL_DEPTH_CLEAR_VALUE,&clear);if(samples>0||!(clear<.001f||clear>.999f))return false;GLenum fmt=bits==16&&stencil==0?GL_DEPTH_COMPONENT16:bits==24&&stencil==0?GL_DEPTH_COMPONENT24:bits==24&&stencil==8?GL_DEPTH24_STENCIL8:0;if(!fmt||!resize(width,height,fmt))return false;glBindFramebuffer(GL_READ_FRAMEBUFFER,0);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,fbo);glBlitFramebuffer(0,0,width,height,0,0,width,height,GL_DEPTH_BUFFER_BIT,GL_NEAREST);return true;}
};
struct Meter {static constexpr int kW=32,kH=18;GLuint pbo[2]{};int idx=0;bool filled[2]{};unsigned char data[kW*kH*4]{};
 void setup(){glGenBuffers(2,pbo);for(int i=0;i<2;++i){glBindBuffer(GL_PIXEL_PACK_BUFFER,pbo[i]);glBufferData(GL_PIXEL_PACK_BUFFER,sizeof(data),nullptr,GL_STREAM_READ);}glBindBuffer(GL_PIXEL_PACK_BUFFER,0);}
 void release(){if(pbo[0])glDeleteBuffers(2,pbo);*this={};}
 void start(GLuint){glBindBuffer(GL_PIXEL_PACK_BUFFER,pbo[idx]);glReadPixels(0,0,kW,kH,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);glBindBuffer(GL_PIXEL_PACK_BUFFER,0);filled[idx]=true;idx^=1;}
 bool read(const Config& c,double& ev){const int i=idx^1;if(!filled[i])return false;glBindBuffer(GL_PIXEL_PACK_BUFFER,pbo[i]);void* p=glMapBufferRange(GL_PIXEL_PACK_BUFFER,0,sizeof(data),GL_MAP_READ_BIT);if(!p){glBindBuffer(GL_PIXEL_PACK_BUFFER,0);return false;}std::memcpy(data,p,sizeof(data));glUnmapBuffer(GL_PIXEL_PACK_BUFFER);glBindBuffer(GL_PIXEL_PACK_BUFFER,0);double sum=0.;for(int y=0;y<kH;++y)for(int x=0;x<kW;++x){const unsigned char* px=data+(y*kW+x)*4;double l=(.299*px[0]+.587*px[1]+.114*px[2])/255.;double lin=std::pow(std::max(l,.002),2.2);double nx=(x+.5)/kW-.5,ny=(y+.5)/kH-.5;double w=(1.-c.metering)+c.metering*std::exp(-(nx*nx+ny*ny)*10.);sum+=w*std::log2(lin);}ev=std::log2(c.key)-sum/(kW*kH);return std::isfinite(ev);}
};
struct Renderer {
 EGLContext context=EGL_NO_CONTEXT;GLuint vao=0,locateProgram=0,scatterProgram=0,brightProgram=0,blurProgram=0,finalProgram=0;
 Target scene,source[2],rays,bloom[2],small;DepthTarget depth;Meter meter;unsigned sourceIndex=0;bool historyValid=false,setupDone=false,failed=false;
 int lastWidth=0,lastHeight=0;double curEv=0.;bool evInit=false;double lastTime=0.;unsigned failures=0;unsigned pausedUntil=0;unsigned frame=0;bool announced=false;
 void forget(){*this={};}
 void release(){
  const EGLContext cur = eglGetCurrentContext();
  if (context == EGL_NO_CONTEXT || cur != context) { forget(); return; }
  for (auto p : {locateProgram, scatterProgram, brightProgram, blurProgram, finalProgram}) if (p) glDeleteProgram(p);
  if (vao) glDeleteVertexArrays(1, &vao);
  scene.release(); source[0].release(); source[1].release(); rays.release();
  bloom[0].release(); bloom[1].release(); small.release(); depth.release(); meter.release();
  forget();
 }
 void clearCurrent(){
  const EGLContext cur = eglGetCurrentContext();
  if (context != EGL_NO_CONTEXT && cur == context) release();
  else if (context != EGL_NO_CONTEXT && cur != context) forget();
 }
 void onSurfaceChanged(){ historyValid = false; lastWidth = 0; lastHeight = 0; }
 static void bind(GLuint p,const char* n,int unit,GLuint t){glActiveTexture(static_cast<GLenum>(GL_TEXTURE0+unit));glBindTexture(GL_TEXTURE_2D,t);glUniform1i(glGetUniformLocation(p,n),unit);}
 static void set(GLuint p,const char* n,float v){glUniform1f(glGetUniformLocation(p,n),v);}
 bool setup(){if(failed)return false;if(setupDone)return true;locateProgram=program(locate);scatterProgram=program(scatter);brightProgram=program(bright);blurProgram=program(blur);finalProgram=program(finalShader);glGenVertexArrays(1,&vao);meter.setup();failed=!(locateProgram&&scatterProgram&&brightProgram&&blurProgram&&finalProgram&&vao);setupDone=!failed;return setupDone;}
 void draw(EGLContext ctx,int width,int height,const Config& c){
  if(context!=ctx)forget();
  context=ctx;
  GLint major=0;glGetIntegerv(GL_MAJOR_VERSION,&major);
  if(major<3)return;
  State state;if(!setup())return;glBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);GLint red=0,green=0,blue=0,alpha=0,samples=0;glGetIntegerv(GL_RED_BITS,&red);glGetIntegerv(GL_GREEN_BITS,&green);glGetIntegerv(GL_BLUE_BITS,&blue);glGetIntegerv(GL_ALPHA_BITS,&alpha);glGetIntegerv(GL_SAMPLES,&samples);GLenum fmt=GL_RGBA8;if(red==5&&green==6&&blue==5)fmt=GL_RGB565;else if(red==10&&green==10&&blue==10&&alpha==2)fmt=GL_RGB10_A2;else if(red==8&&green==8&&blue==8&&alpha==0)fmt=GL_RGB8;else if(red!=8||green!=8||blue!=8||alpha!=8)return;
  if(frame<pausedUntil)return;
  ++frame;
  int rw=std::max(1,int(width*c.rayScale)),rh=std::max(1,int(height*c.rayScale)),bw=std::max(1,rw/2),bh=std::max(1,rh/2);
  if(!scene.resize(width,height,fmt)||!source[0].resize(1,1)||!source[1].resize(1,1)||!rays.resize(rw,rh)||!bloom[0].resize(bw,bh)||!bloom[1].resize(bw,bh)||!small.resize(Meter::kW,Meter::kH))return;
  glBindFramebuffer(GL_READ_FRAMEBUFFER,0);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,scene.fbo);glBlitFramebuffer(0,0,width,height,0,0,width,height,GL_COLOR_BUFFER_BIT,GL_NEAREST);
  float depthClear=1.f;glActiveTexture(GL_TEXTURE2);bool depthValid=c.godrays&&c.depthOcclusion&&depth.capture(width,height,samples,depthClear);
  if(lastWidth!=width||lastHeight!=height){historyValid=false;lastWidth=width;lastHeight=height;}
  unsigned next=sourceIndex^1u;glBindVertexArray(vao);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,source[next].fbo);glViewport(0,0,1,1);glUseProgram(locateProgram);bind(locateProgram,"scene",0,scene.texture);bind(locateProgram,"previous",1,source[sourceIndex].texture);bind(locateProgram,"depthTex",2,depthValid?depth.texture:scene.texture);set(locateProgram,"depthValid",depthValid?1.f:0.f);set(locateProgram,"depthClear",depthClear);set(locateProgram,"threshold",c.threshold);set(locateProgram,"historyValid",historyValid?1.f:0.f);set(locateProgram,"historyBlend",.32f);glDrawArrays(GL_TRIANGLES,0,3);sourceIndex=next;historyValid=true;
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER,rays.fbo);glViewport(0,0,rw,rh);glUseProgram(scatterProgram);bind(scatterProgram,"scene",0,scene.texture);bind(scatterProgram,"sourceTex",1,source[sourceIndex].texture);bind(scatterProgram,"depthTex",2,depthValid?depth.texture:scene.texture);set(scatterProgram,"depthValid",depthValid?1.f:0.f);set(scatterProgram,"depthClear",depthClear);set(scatterProgram,"density",c.rayLength);set(scatterProgram,"decay",c.decay);glUniform1i(glGetUniformLocation(scatterProgram,"samples"),c.samples);glDrawArrays(GL_TRIANGLES,0,3);
  glBindFramebuffer(GL_READ_FRAMEBUFFER,scene.fbo);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,bloom[0].fbo);glViewport(0,0,bw,bh);glUseProgram(brightProgram);bind(brightProgram,"scene",0,scene.texture);set(brightProgram,"threshold",c.bloomThreshold);glDrawArrays(GL_TRIANGLES,0,3);
  glBindFramebuffer(GL_READ_FRAMEBUFFER,bloom[0].fbo);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,bloom[1].fbo);glUseProgram(blurProgram);bind(blurProgram,"scene",0,bloom[0].texture);glUniform2f(glGetUniformLocation(blurProgram,"direction"),c.bloomRadius,0.f);glDrawArrays(GL_TRIANGLES,0,3);
  glBindFramebuffer(GL_READ_FRAMEBUFFER,bloom[1].fbo);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,bloom[0].fbo);bind(blurProgram,"scene",0,bloom[1].texture);glUniform2f(glGetUniformLocation(blurProgram,"direction"),0.f,c.bloomRadius);glDrawArrays(GL_TRIANGLES,0,3);

  // Downsample scene to small target for exposure metering, then async-read it.
  glBindFramebuffer(GL_READ_FRAMEBUFFER, scene.fbo);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, small.fbo);
  glBlitFramebuffer(0, 0, width, height, 0, 0, Meter::kW, Meter::kH, GL_COLOR_BUFFER_BIT, GL_LINEAR);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, small.fbo);
  meter.start(small.fbo);

  timespec ts{}; clock_gettime(CLOCK_MONOTONIC, &ts);
  double now = ts.tv_sec + ts.tv_nsec * 1e-9;
  double dt = lastTime > 0 ? (now - lastTime) : (1.0 / 60.0);
  lastTime = now;
  dt = std::clamp(dt, 0.001, 0.25);
  const bool exposureOn = c.exposureEnabled && c.exposureMode > 0;
  if (exposureOn) {
   double target = 0.0;
   if (meter.read(c, target)) {
    double ev = target * c.exposureStrength + c.exposureComp;
    ev = std::clamp<double>(ev, c.minEv, c.maxEv);
    if (!evInit) { curEv = ev; evInit = true; }
    else {
     double rate = ev > curEv ? c.adaptationUp : c.adaptationDown;
     curEv += (ev - curEv) * (1.0 - std::exp(-rate * dt));
    }
   }
  } else {
   evInit = false;
   curEv = 0.0;
  }

  glBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);glViewport(0,0,width,height);glUseProgram(finalProgram);bind(finalProgram,"scene",0,scene.texture);bind(finalProgram,"rays",1,rays.texture);bind(finalProgram,"bloomTex",2,bloom[0].texture);
  const bool lookOn = c.lookEnabled;
  set(finalProgram,"intensity",(lookOn && c.godrays) ? c.intensity : 0.f);
  set(finalProgram,"bloomIntensity",(lookOn && c.bloom) ? c.bloomIntensity : 0.f);
  set(finalProgram,"fogDensity",(lookOn && c.fog) ? c.fogDensity : 0.f);
  set(finalProgram,"contrast",lookOn ? c.contrast : 1.0f);
  set(finalProgram,"saturation",lookOn ? c.saturation : 1.0f);
  set(finalProgram,"temperature",lookOn ? c.temperature : 0.0f);
  set(finalProgram,"tintOn",(lookOn && c.lookTint) ? 1.f : 0.f);
  set(finalProgram,"exposure",exposureOn ? static_cast<float>(std::exp2(curEv)) : 1.0f);
  set(finalProgram,"highlightRoll",exposureOn ? c.highlightRoll : 0.0f);
  glUniform3f(glGetUniformLocation(finalProgram,"fogColor"), c.fogR, c.fogG, c.fogB);
  glUniform3f(glGetUniformLocation(finalProgram,"tint"), c.tintR, c.tintG, c.tintB);
  glDrawArrays(GL_TRIANGLES,0,3);
  GLenum err=glGetError();while(glGetError()!=0){}if(err!=0){if(++failures>=5){failures=0;pausedUntil=frame+600;log("GLES errors; visual passes paused");}}else failures=0;
  if(!announced){log("Lucent GLES3 passes active (god rays/bloom/fog/grade/exposure)");announced=true;}
 }
};
}
