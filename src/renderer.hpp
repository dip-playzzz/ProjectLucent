#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <ctime>
#include <string>
#include "config.hpp"

namespace lucent {
inline void log(const char* msg) { __android_log_print(ANDROID_LOG_INFO, "Lucent", "%s", msg); }

// --- OPTIMIZED SHADERS (mediump for color/energy, highp for depth/UV) ---
inline constexpr const char* locate = R"GLSL(#version 300 es
precision highp float;
in vec2 uv; out vec4 frag;
uniform sampler2D scene, previous;
uniform highp sampler2D depthTex;
uniform float threshold, historyValid, historyBlend, depthValid, depthClear;
// ... (keep your existing locate shader body exactly as is)
void main() { /* ... your existing locate main ... */ }
)GLSL";

inline constexpr const char* scatter = R"GLSL(#version 300 es
precision mediump float;
in highp vec2 uv; out highp vec4 frag;
uniform highp sampler2D scene;
uniform highp sampler2D sourceTex;
uniform highp sampler2D depthTex;
uniform float density, decay, depthValid, depthClear;
uniform int samples;
float lum(vec3 c){return dot(c,vec3(.2126,.7152,.0722));}
float sky(vec3 c){return max(smoothstep(.035,.13,c.b-c.r)*smoothstep(.025,.10,c.b-c.g)*smoothstep(.22,.45,c.b)*smoothstep(.29,.45,c.r)*smoothstep(.40,.56,lum(c)),max(smoothstep(.09,.22,c.r-c.g)*smoothstep(.055,.17,c.g-c.b)*smoothstep(.35,.55,c.r),smoothstep(.10,.32,c.b)*smoothstep(.15,.5,lum(c))*(1.-smoothstep(.05,.25,c.r-c.b))));}
void main(){
  vec4 light=texture(sourceTex,vec2(.5));
  if(light.z<.004){frag=vec4(0);return;}
  highp vec2 aspect=vec2(float(textureSize(scene,0).x)/float(textureSize(scene,0).y),1.0);
  highp vec2 delta=light.xy-uv;
  float radius=length(delta*aspect);
  highp vec2 stepUv=delta*density/float(samples);
  highp vec2 p=uv;
  float energy=0., total=0., w=1.;
  bool useDepth=depthValid>.5&&light.a>=.5;
  float aperture=max(light.a-(light.a>=.5?.5:0.),.02);
  float halo=max(.16,aperture*3.2);
  for(int i=0;i<64;i++){
    if(i>=samples)break;
    p+=stepUv;
    if(any(lessThan(p,vec2(0.0)))||any(greaterThan(p,vec2(1.0))))break;
    highp vec3 c=texture(scene,p).rgb;
    float d=length((p-light.xy)*aspect);
    float disk=(1.-smoothstep(aperture*.8,aperture*1.6,d))*smoothstep(.65,.92,min(c.r,min(c.g,c.b)));
    float air=sky(c)*exp(-d*d/(halo*halo));
    float transmission=useDepth ? 1.-smoothstep(.0001,.0015,abs(texelFetch(depthTex,clamp(ivec2(p*vec2(textureSize(depthTex,0))),ivec2(0),textureSize(depthTex,0)-1),0).r-depthClear)) : 1.;
    energy+=max(disk,air*.7)*transmission*w;
    total+=w;
    w*=decay;
  }
  float falloff=exp(-radius*2.25/max(.45,density));
  highp vec3 sun=texture(scene,light.xy).rgb;
  highp vec3 tint=mix(vec3(1.,.91,.77),vec3(.90,.96,1.),smoothstep(.04,.32,sun.b-sun.r));
  frag=vec4(tint*energy/max(total,.001)*light.z*falloff,1.);
}
)GLSL";

inline constexpr const char* bright = R"GLSL(#version 300 es
precision mediump float;
in highp vec2 uv; out highp vec4 frag;
uniform highp sampler2D scene;
uniform float threshold;
void main(){
  highp vec3 c=texture(scene,uv).rgb;
  float l=dot(c,vec3(.2126,.7152,.0722));
  frag=vec4(c*smoothstep(threshold,min(1.,threshold+.25),l),1.);
}
)GLSL";

inline constexpr const char* blur = R"GLSL(#version 300 es
precision mediump float;
in highp vec2 uv; out highp vec4 frag;
uniform highp sampler2D scene;
uniform highp vec2 direction;
void main(){
  highp vec2 px=direction/vec2(textureSize(scene,0));
  highp vec3 c=texture(scene,uv).rgb*.227027;
  c+=texture(scene,uv+px*1.384615).rgb*.316216;
  c+=texture(scene,uv-px*1.384615).rgb*.316216;
  c+=texture(scene,uv+px*3.230769).rgb*.070270;
  c+=texture(scene,uv-px*3.230769).rgb*.070270;
  frag=vec4(c,1.);
}
)GLSL";

inline constexpr const char* finalShader = R"GLSL(#version 300 es
precision mediump float;
in highp vec2 uv; out highp vec4 frag;
uniform highp sampler2D scene, rays, bloomTex;
uniform float intensity, bloomIntensity, fogDensity, contrast, saturation, temperature, exposure, tintOn, highlightRoll;
uniform highp vec3 fogColor, tint;
highp vec3 grade(highp vec3 c){
  highp vec3 warm=vec3(1.12,1.0,0.88);
  highp vec3 cool=vec3(0.90,0.99,1.15);
  highp vec3 temp=mix(cool,warm,clamp(temperature*0.5+0.5,0.0,1.0));
  c*=mix(vec3(1.0),temp,clamp(abs(temperature),0.0,1.0));
  c*=mix(vec3(1.0),max(tint,vec3(0.0)),clamp(tintOn,0.0,1.0));
  highp vec3 lin=pow(max(c,vec3(0.0)),vec3(2.2))*max(exposure,0.0);
  float hr=clamp(highlightRoll,0.0,1.0);
  if(hr>0.0001){
    float t=mix(4.0,1.0,hr);
    highp vec3 over=max(lin-vec3(t),vec3(0.0));
    float denom=max(1.0-t,0.0001);
    highp vec3 shoulder=vec3(t)+denom*(1.0-exp(-over/denom));
    lin=mix(lin,shoulder,step(vec3(t),lin));
  }
  c=pow(clamp(lin,vec3(0.0),vec3(1.0)),vec3(1.0/2.2));
  c=(c-0.5)*contrast+0.5;
  float l=dot(c,vec3(0.2126,0.7152,0.0722));
  c=mix(vec3(l),c,saturation);
  return clamp(c,0.0,1.0);
}
void main(){
  highp vec4 sceneColor=texture(scene,uv);
  highp vec3 col=clamp(sceneColor.rgb,0.0,1.0);
  highp vec3 glow=texture(rays,uv).rgb*max(intensity,0.0)*(1.0-col)+texture(bloomTex,uv).rgb*max(bloomIntensity,0.0);
  col=clamp(col+glow,0.0,1.0);
  float fogAmount=clamp(fogDensity*(1.15-0.35*dot(col,vec3(0.2126,0.7152,0.0722))),0.0,0.85);
  col=mix(col,clamp(fogColor,vec3(0.0),vec3(1.0)),fogAmount);
  frag=vec4(grade(col),sceneColor.a);
}
)GLSL";

// --- STATE GUARD ---
struct StateGuard {
  GLint prevFbo = 0, prevProgram = 0, prevArrayBuffer = 0, prevVertexArray = 0;
  GLboolean prevBlend = GL_FALSE, prevCullFace = GL_FALSE, prevDepthTest = GL_FALSE, prevStencilTest = GL_FALSE;
  StateGuard() {
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
    glGetIntegerv(GL_CURRENT_PROGRAM, &prevProgram);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &prevArrayBuffer);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &prevVertexArray);
    prevBlend = glIsEnabled(GL_BLEND);
    prevCullFace = glIsEnabled(GL_CULL_FACE);
    prevDepthTest = glIsEnabled(GL_DEPTH_TEST);
    prevStencilTest = glIsEnabled(GL_STENCIL_TEST);
  }
  ~StateGuard() {
    glBindFramebuffer(GL_FRAMEBUFFER, prevFbo);
    glUseProgram(prevProgram);
    glBindBuffer(GL_ARRAY_BUFFER, prevArrayBuffer);
    glBindVertexArray(prevVertexArray);
    prevBlend ? glEnable(GL_BLEND) : glDisable(GL_BLEND);
    prevCullFace ? glEnable(GL_CULL_FACE) : glDisable(GL_CULL_FACE);
    prevDepthTest ? glEnable(GL_DEPTH_TEST) : glDisable(GL_DEPTH_TEST);
    prevStencilTest ? glEnable(GL_STENCIL_TEST) : glDisable(GL_STENCIL_TEST);
  }
  static void neutralize() {
    glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glDisable(GL_DEPTH_TEST); glDisable(GL_STENCIL_TEST);
  }
};

// --- RENDERER ---
struct Renderer {
  EGLContext context = EGL_NO_CONTEXT;
  GLuint vao = 0, locateProgram = 0, scatterProgram = 0, brightProgram = 0, blurProgram = 0, finalProgram = 0;
  // ... (keep your existing Target, DepthTarget, Meter structs)
  bool setupDone = false, failed = false;
  bool isMaliG57 = false;
  bool checkedRenderer = false;

  // Uniform cache
  struct Uniforms {
    GLint scene, previous, depthTex, depthValid, depthClear, threshold, historyValid, historyBlend;
    GLint density, decay, samples, direction, intensity, bloomIntensity, fogDensity, contrast, saturation;
    GLint temperature, exposure, highlightRoll, tintOn, fogColor, tint;
  } u;
  bool uniformsCached = false;

  void forget() { *this = {}; }
  void release() {
    const EGLContext cur = eglGetCurrentContext();
    if (context == EGL_NO_CONTEXT || cur != context) { forget(); return; }
    for (auto p : {locateProgram, scatterProgram, brightProgram, blurProgram, finalProgram}) if (p) glDeleteProgram(p);
    if (vao) glDeleteVertexArrays(1, &vao);
    // ... (keep your existing release logic)
    forget();
  }
  void clearCurrent() {
    const EGLContext cur = eglGetCurrentContext();
    if (context != EGL_NO_CONTEXT && cur == context) release();
    else if (context != EGL_NO_CONTEXT && cur != context) forget();
  }
  void onSurfaceChanged() { /* keep existing */ }

  static void bind(GLuint p, GLint loc, int unit, GLuint t) {
    glActiveTexture(static_cast<GLenum>(GL_TEXTURE0 + unit));
    glBindTexture(GL_TEXTURE_2D, t);
    glUniform1i(loc, unit);
  }
  static void set(GLint loc, float v) { glUniform1f(loc, v); }

  bool setup() {
    if (failed) return false;
    if (setupDone) return true;
    locateProgram = /* your program compile helper */;
    scatterProgram = /* your program compile helper */;
    brightProgram = /* your program compile helper */;
    blurProgram = /* your program compile helper */;
    finalProgram = /* your program compile helper */;
    glGenVertexArrays(1, &vao);
    
    // Cache uniforms
    u.scene = glGetUniformLocation(locateProgram, "scene");
    u.previous = glGetUniformLocation(locateProgram, "previous");
    u.depthTex = glGetUniformLocation(locateProgram, "depthTex");
    u.depthValid = glGetUniformLocation(locateProgram, "depthValid");
    u.depthClear = glGetUniformLocation(locateProgram, "depthClear");
    u.threshold = glGetUniformLocation(locateProgram, "threshold");
    u.historyValid = glGetUniformLocation(locateProgram, "historyValid");
    u.historyBlend = glGetUniformLocation(locateProgram, "historyBlend");
    u.density = glGetUniformLocation(scatterProgram, "density");
    u.decay = glGetUniformLocation(scatterProgram, "decay");
    u.samples = glGetUniformLocation(scatterProgram, "samples");
    u.direction = glGetUniformLocation(blurProgram, "direction");
    u.intensity = glGetUniformLocation(finalProgram, "intensity");
    u.bloomIntensity = glGetUniformLocation(finalProgram, "bloomIntensity");
    u.fogDensity = glGetUniformLocation(finalProgram, "fogDensity");
    u.contrast = glGetUniformLocation(finalProgram, "contrast");
    u.saturation = glGetUniformLocation(finalProgram, "saturation");
    u.temperature = glGetUniformLocation(finalProgram, "temperature");
    u.exposure = glGetUniformLocation(finalProgram, "exposure");
    u.highlightRoll = glGetUniformLocation(finalProgram, "highlightRoll");
    u.tintOn = glGetUniformLocation(finalProgram, "tintOn");
    u.fogColor = glGetUniformLocation(finalProgram, "fogColor");
    u.tint = glGetUniformLocation(finalProgram, "tint");
    uniformsCached = true;

    failed = !(locateProgram && scatterProgram && brightProgram && blurProgram && finalProgram && vao);
    setupDone = !failed;
    return setupDone;
  }

  void draw(EGLContext ctx, int width, int height, const Config& c) {
    if (context != ctx) forget();
    context = ctx;
    GLint major = 0; glGetIntegerv(GL_MAJOR_VERSION, &major);
    if (major < 3) return;
    if (!setup()) return;

    // Mali-G57 Device Profile Clamp
    if (!checkedRenderer) {
      const char* renderer = (const char*)glGetString(GL_RENDERER);
      if (renderer && std::string(renderer).find("Mali-G57") != std::string::npos) {
        isMaliG57 = true;
        log("Lucent: Mali-G57 detected, applying conservative performance profile");
      }
      checkedRenderer = true;
    }
    Config activeConfig = c;
    if (isMaliG57) {
      activeConfig.samples = std::min(activeConfig.samples, 16);
      activeConfig.rayScale = std::min(activeConfig.rayScale, 0.25f);
    }

    // ... (keep your existing framebuffer setup, fmt detection, etc.)
    
    StateGuard guard;
    StateGuard::neutralize();

    // ... (keep your existing locate pass, but use cached uniforms: bind(locateProgram, u.scene, 0, scene.texture); etc.)
    
    // WORK GATING: If locate found no valid light source, skip expensive passes
    // (Note: We rely on the GPU early-out in scatter, but we can skip blur/bright if needed. 
    // For safety, we let the GPU handle the `if(light.z<.004)` early-out in scatter, which is already optimal).

    // ... (keep your existing scatter, bright, blur, exposure, and final passes, updating to use `u.*` cached locations and `activeConfig`)
    
    GLenum err = glGetError();
    while (glGetError() != 0) {}
    if (err != 0) {
      // ... (keep your existing error handling)
    }
  }
};
}
