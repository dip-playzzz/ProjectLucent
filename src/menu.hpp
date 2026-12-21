#pragma once
#include <pl/ModMenu.hpp>
#include "config.hpp"
namespace lucent {
inline constexpr std::string_view LookModule="lucent.look";
inline constexpr std::string_view ExposureModule="lucent.exposure";
inline std::vector<pl::modmenu::ConfigEntry> lookEntries(const Config& c){
 using T=pl::modmenu::ConfigType;
 return {
  {"lookEnabled","Enable Lucent look",T::Toggle,c.lookEnabled?"true":"false","","",""},
  {"godrays","Sun / moon rays",T::Toggle,c.godrays?"true":"false","","","lookEnabled"},
  {"depthOcclusion","Depth-aware occlusion",T::Toggle,c.depthOcclusion?"true":"false","","","godrays"},
  {"intensity","Ray intensity",T::SliderFloat,std::to_string(c.intensity),"0","2","godrays"},
  {"threshold","Bright source threshold",T::SliderFloat,std::to_string(c.threshold),"0.5","0.99","godrays"},
  {"rayLength","Ray length",T::SliderFloat,std::to_string(c.rayLength),"0.1","1.5","godrays"},
  {"decay","Ray decay",T::SliderFloat,std::to_string(c.decay),"0.7","1","godrays"},
  {"samples","Ray samples",T::SliderInt,std::to_string(c.samples),"8","64","godrays"},
  {"rayScale","Ray resolution scale",T::SliderFloat,std::to_string(c.rayScale),"0.25","1","godrays"},
  {"bloom","Bloom / glow",T::Toggle,c.bloom?"true":"false","","","lookEnabled"},
  {"bloomIntensity","Bloom intensity",T::SliderFloat,std::to_string(c.bloomIntensity),"0","2","bloom"},
  {"bloomThreshold","Bloom threshold",T::SliderFloat,std::to_string(c.bloomThreshold),"0.2","1","bloom"},
  {"bloomRadius","Bloom radius",T::SliderFloat,std::to_string(c.bloomRadius),"0.25","2","bloom"},
  {"fog","Fog blend",T::Toggle,c.fog?"true":"false","","","lookEnabled"},
  {"fogDensity","Fog density",T::SliderFloat,std::to_string(c.fogDensity),"0","0.75","fog"},
  {"fogR","Fog red",T::SliderFloat,std::to_string(c.fogR),"0","1","fog"},
  {"fogG","Fog green",T::SliderFloat,std::to_string(c.fogG),"0","1","fog"},
  {"fogB","Fog blue",T::SliderFloat,std::to_string(c.fogB),"0","1","fog"},
  {"lookTint","Ambient tint",T::Toggle,c.lookTint?"true":"false","","","lookEnabled"},
  {"tintR","Tint red",T::SliderFloat,std::to_string(c.tintR),"0","2","lookTint"},
  {"tintG","Tint green",T::SliderFloat,std::to_string(c.tintG),"0","2","lookTint"},
  {"tintB","Tint blue",T::SliderFloat,std::to_string(c.tintB),"0","2","lookTint"},
  {"contrast","Contrast",T::SliderFloat,std::to_string(c.contrast),"0.5","2","lookEnabled"},
  {"saturation","Saturation",T::SliderFloat,std::to_string(c.saturation),"0","2","lookEnabled"},
  {"temperature","Temperature",T::SliderFloat,std::to_string(c.temperature),"-1","1","lookEnabled"},
  {"resetDefaults","Reset look defaults",T::Button,"true","","",""},
 };
}
inline std::vector<pl::modmenu::ConfigEntry> exposureEntries(const Config& c){
 using T=pl::modmenu::ConfigType;
 return {
  {"exposureEnabled","Enable auto exposure",T::Toggle,c.exposureEnabled?"true":"false","","",""},
  {"exposureMode","Exposure mode (0 off, 1 in-game, 2 always)",T::SliderInt,std::to_string(c.exposureMode),"0","3","exposureEnabled"},
  {"exposureStrength","Exposure strength",T::SliderFloat,std::to_string(c.exposureStrength),"0","2","exposureEnabled"},
  {"adaptationUp","Adapt to dark speed",T::SliderFloat,std::to_string(c.adaptationUp),"0.1","10","exposureEnabled"},
  {"adaptationDown","Adapt to light speed",T::SliderFloat,std::to_string(c.adaptationDown),"0.1","10","exposureEnabled"},
  {"exposureComp","Exposure compensation",T::SliderFloat,std::to_string(c.exposureComp),"-2","2","exposureEnabled"},
  {"minEv","Min exposure EV",T::SliderFloat,std::to_string(c.minEv),"-4","0","exposureEnabled"},
  {"maxEv","Max exposure EV",T::SliderFloat,std::to_string(c.maxEv),"0","4","exposureEnabled"},
  {"key","Target brightness",T::SliderFloat,std::to_string(c.key),"0.05","0.6","exposureEnabled"},
  {"metering","Center metering",T::SliderFloat,std::to_string(c.metering),"0","1","exposureEnabled"},
  {"highlightRoll","Highlight roll-off",T::SliderFloat,std::to_string(c.highlightRoll),"0","1","exposureEnabled"},
  {"worldMin","In-game detection threshold (0 = auto)",T::SliderInt,std::to_string(c.worldMin),"0","400","exposureEnabled"},
  {"resetDefaults","Reset exposure defaults",T::Button,"true","","",""},
 };
}
inline std::string schema(const std::string&,const std::string& title,const std::vector<pl::modmenu::ConfigEntry>& cur,const std::vector<pl::modmenu::ConfigEntry>& defs){
 std::string s=R"({"version":2,"default_category":"rendering","categories":[{"id":"rendering","title":")"+title+R"(","description":"Lucent visual tuning"}],"nodes":[)";
 for(size_t i=0;i<cur.size();++i){const auto& e=cur[i];if(i)s+=',';using T=pl::modmenu::ConfigType;const char* type=e.type==T::Toggle?"toggle":e.type==T::Button?"button":e.type==T::SliderInt?"slider_int":"slider_float";
  s+="{\"id\":\""+e.key+"\",\"key\":\""+e.key+"\",\"category\":\"rendering\",\"title\":\""+e.displayName+"\",\"type\":\""+type+"\",\"default_value\":\""+defs[i].defaultValue+"\",\"current_value\":\""+e.defaultValue+"\",\"min_value\":\""+e.minValue+"\",\"max_value\":\""+e.maxValue+"\",\"step\":\""+(e.type==T::SliderInt?"1":e.key=="decay"||e.key=="adaptationUp"||e.key=="adaptationDown"?"0.01":"0.01")+"\",\"action_value\":\"true\"}";
 }
 return s+"]}";
}
}
