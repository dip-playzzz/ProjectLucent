#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>
#include <pl/memory/Hook.hpp>
#include <atomic>
#include <chrono>
#include <cstring>
#include <exception>
#include <mutex>
#include <string>
#include <string_view>
#include <EGL/egl.h>
#include "config.hpp"
#include "menu.hpp"
#include "renderer.hpp"
#include "gamehooks.hpp"
namespace lucent {
using Clock=std::chrono::steady_clock;
using SwapFn=EGLBoolean(*)(EGLDisplay,EGLSurface);
static SwapFn swapOriginal=nullptr;
static void* swapTarget=nullptr;
static std::atomic<bool> enabled{false};
static std::atomic<bool> hooked{false};
static std::mutex rendererMutex,hookMutex,configMutex;
static std::filesystem::path configPath;
static Config config;
static Renderer renderer;
static bool lookRegistered=false,exposureRegistered=false;
static std::atomic<bool> menuDirty{false};
static Clock::time_point nextRead{};
static EGLSurface lastSurface=EGL_NO_SURFACE;
static EGLDisplay lastDisplay=EGL_NO_DISPLAY;
static unsigned frame=0,switches=0;static float switchesEma=0.f,switchesEmaMax=0.f;static unsigned noHookFrames=0;static int inGameStreak=0;static bool inGame=false;static unsigned offFrames=0;
struct ActiveCall{ActiveCall(){++frame;}~ActiveCall(){}};
static bool gameLike(){const float threshold=config.worldMin>0?float(config.worldMin):std::max(25.f,switchesEmaMax*.5f);bool world=(config.exposureMode==2)||(config.exposureMode==1&&switches>=threshold);inGameStreak=world?std::min(inGameStreak+1,8):std::max(inGameStreak-1,-8);if(!inGame&&inGameStreak>=2)inGame=true;else if(inGame&&inGameStreak<=-2)inGame=false;if(inGame)offFrames=0;else if(++offFrames==30)renderer.evInit=false;return inGame;}
static void changeSetting(std::string_view,std::string_view key,std::string_view value){
 if(key=="resetDefaults"&&value!="true"&&value!="1")return;
 std::lock_guard guard(configMutex);Config next=config;if(!applySetting(next,key,value))return;
 if(key!="resetDefaults"&&configJson(next)==configJson(config))return;
 if(!writeConfig(configPath,next)){log("Cannot persist Lucent settings");return;}
 config=next;menuDirty.store(true,std::memory_order_release);log("Lucent settings updated");
}
static void registerMenus(const std::string& owner){
 Config snapshot;{std::lock_guard guard(configMutex);snapshot=config;}Config defaults{};
 if(!lookRegistered){
  pl::modmenu::ModuleInfo m;m.moduleId=std::string(LookModule);m.modId=owner;m.displayName="Lucent - Look";m.description="Sun/moon rays, bloom, fog, tint and color grading";m.defaultEnabled=snapshot.lookEnabled;m.hideInHudEditor=true;m.configs=lookEntries(snapshot);
  m.onToggle=[](std::string_view id,bool state){if(id==LookModule)changeSetting(id,"lookEnabled",state?"true":"false");};
  m.onConfigChanged=[](std::string_view id,std::string_view key,std::string_view value){changeSetting(id,key,value);};
  lookRegistered=pl::modmenu::registerModule(m);if(lookRegistered)pl::modmenu::setConfigSchemaJson(LookModule,schema(std::string(LookModule),"Lucent Look",lookEntries(snapshot),lookEntries(defaults)));
 }
 if(!exposureRegistered){
  pl::modmenu::ModuleInfo m;m.moduleId=std::string(ExposureModule);m.modId=owner;m.displayName="Lucent - Exposure";m.description="Separate auto-exposure module with adaptation controls";m.defaultEnabled=snapshot.exposureEnabled;m.hideInHudEditor=true;m.configs=exposureEntries(snapshot);
  m.onToggle=[](std::string_view id,bool state){if(id==ExposureModule)changeSetting(id,"exposureEnabled",state?"true":"false");};
  m.onConfigChanged=[](std::string_view id,std::string_view key,std::string_view value){changeSetting(id,key,value);};
  exposureRegistered=pl::modmenu::registerModule(m);if(exposureRegistered)pl::modmenu::setConfigSchemaJson(ExposureModule,schema(std::string(ExposureModule),"Lucent Exposure",exposureEntries(snapshot),exposureEntries(defaults)));
 }
}
static EGLBoolean swap(EGLDisplay display,EGLSurface surface){
 ActiveCall call;
 try{
  std::lock_guard guard(rendererMutex);
  if(!enabled.load(std::memory_order_acquire)){renderer.clearCurrent();}
  else if(display!=EGL_NO_DISPLAY&&surface!=EGL_NO_SURFACE&&eglGetCurrentContext()!=EGL_NO_CONTEXT&&eglGetCurrentDisplay()==display&&eglGetCurrentSurface(EGL_DRAW)==surface){
   bool refresh=menuDirty.exchange(false,std::memory_order_acq_rel);Config snapshot;{std::lock_guard configGuard(configMutex);auto now=Clock::now();if(now>=nextRead){Config next=config;if(readConfig(configPath,next)&&configJson(next)!=configJson(config)){config=next;refresh=true;}nextRead=now+std::chrono::milliseconds(500);}snapshot=config;}
   if(refresh){if(lookRegistered){pl::modmenu::setModuleEnabled(LookModule,snapshot.lookEnabled);pl::modmenu::setConfigSchemaJson(LookModule,schema(std::string(LookModule),"Lucent Look",lookEntries(snapshot),lookEntries(Config{})));}if(exposureRegistered){pl::modmenu::setModuleEnabled(ExposureModule,snapshot.exposureEnabled);pl::modmenu::setConfigSchemaJson(ExposureModule,schema(std::string(ExposureModule),"Lucent Exposure",exposureEntries(snapshot),exposureEntries(Config{})));}}
   switchesEma=switchesEma*.9f+float(switches)*.1f;switchesEmaMax=std::max(switchesEmaMax,switchesEma);noHookFrames=switches==0?noHookFrames+1:0;
   bool world=gameLike();
   int w=0,h=0;if(eglQuerySurface(display,surface,EGL_WIDTH,&w)&&eglQuerySurface(display,surface,EGL_HEIGHT,&h)&&w>0&&h>0&&(snapshot.lookEnabled||snapshot.exposureEnabled)&&(snapshot.exposureMode==2||world||switches==0||noHookFrames>180)){
    if(lastSurface!=surface||lastDisplay!=display){renderer.historyValid=false;lastSurface=surface;lastDisplay=display;}
    bool look=snapshot.lookEnabled&&(snapshot.godrays||snapshot.bloom||snapshot.fog||snapshot.lookTint);bool exposure=snapshot.exposureEnabled&&snapshot.exposureMode>0;
    if(look||exposure)renderer.draw(eglGetCurrentContext(),w,h,snapshot);else renderer.clearCurrent();
   }else renderer.clearCurrent();
  }
  switches=0;
 }catch(const std::exception& e){__android_log_print(ANDROID_LOG_ERROR,"Lucent","render/config exception: %s",e.what());}
 return swapOriginal?swapOriginal(display,surface):EGL_FALSE;
}
class Mod{
public:
 bool load(pl::mod::ModContext& context){try{configPath=context.configDir()/"config.json";if(!readConfig(configPath,config))writeConfig(configPath,config);__android_log_print(ANDROID_LOG_INFO,"Lucent","load owner=%s config=%s",context.id().c_str(),configPath.c_str());return true;}catch(const std::exception& e){__android_log_print(ANDROID_LOG_ERROR,"Lucent","load: %s",e.what());return false;}}
 bool enable(pl::mod::ModContext& context){
  try{
   registerMenus(context.id());
   std::lock_guard guard(hookMutex);
   if(!swapTarget){void* egl=reinterpret_cast<void*>(eglSwapBuffers);void* original=nullptr;if(!egl||pl::memory::hook(egl,reinterpret_cast<void*>(swap),&original)!=0||!original){log("EGL swap hook rejected");return false;}swapTarget=egl;swapOriginal=reinterpret_cast<SwapFn>(original);hooked.store(true,std::memory_order_release);}
   enabled.store(true,std::memory_order_release);gamehooks::install();log("Lucent enabled; EGL hook installed; game hooks inert");return true;
  }catch(const std::exception& e){__android_log_print(ANDROID_LOG_ERROR,"Lucent","enable: %s",e.what());return false;}
 }
 bool disable(pl::mod::ModContext&){enabled.store(false,std::memory_order_release);gamehooks::remove();{std::lock_guard guard(rendererMutex);renderer.clearCurrent();}return true;}
 bool unload(pl::mod::ModContext& c){disable(c);if(lookRegistered){pl::modmenu::clearConfigSchema(LookModule);pl::modmenu::unregisterModule(LookModule);lookRegistered=false;}if(exposureRegistered){pl::modmenu::clearConfigSchema(ExposureModule);pl::modmenu::unregisterModule(ExposureModule);exposureRegistered=false;}if(swapTarget){pl::memory::unhook(swapTarget,reinterpret_cast<void*>(swap));swapTarget=nullptr;swapOriginal=nullptr;hooked.store(false,std::memory_order_release);}return true;}
};
static Mod instance;
}
PL_REGISTER_MOD(lucent::Mod,lucent::instance)
