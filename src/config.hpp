#pragma once
// Flat JSON config/schema for Lucent. Derived from GodRays 1.0.4 config style
// (TheRealBatu, GPLv3 permission). Values are ranges clamped before use.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
namespace lucent {
struct Config {
 bool lookEnabled=true, exposureEnabled=true, godrays=true, depthOcclusion=true, bloom=true, fog=true, lookTint=true;
 float intensity=.85f, threshold=.82f, rayLength=1.0f, decay=.985f, rayScale=.375f;
 int samples=24;
 float bloomIntensity=.55f, bloomThreshold=.75f, bloomRadius=1.0f;
 float fogDensity=.12f, fogR=.65f, fogG=.72f, fogB=.80f;
 float contrast=1.05f, saturation=1.05f, temperature=0.0f, tintR=1.0f, tintG=1.0f, tintB=1.0f;
 float exposureStrength=1.0f, adaptationUp=1.0f, adaptationDown=3.0f, exposureComp=0.0f;
 float minEv=-1.5f, maxEv=2.0f, key=.18f, metering=.5f, highlightRoll=.4f;
 int exposureMode=1, worldMin=0;
};
inline bool parseConfig(std::string_view in,Config& result){
 Config c;size_t p=0;std::uint64_t seen=0;
 auto ws=[&]{while(p<in.size()&&(in[p]==' '||in[p]=='\t'||in[p]=='\r'||in[p]=='\n'))++p;};
 auto consume=[&](char ch){ws();if(p>=in.size()||in[p]!=ch)return false;++p;return true;};
 if(!consume('{'))return false;
 ws();
 if(p<in.size()&&in[p]=='}'){
  ++p;ws();
  if(p!=in.size())return false;
  result=c;return true;
 }
 while(true){
  if(!consume('"'))return false;
  size_t start=p;
  while(p<in.size()&&in[p]!='"'&&in[p]!='\\')++p;
  if(p==in.size()||in[p]!='"')return false;
  auto key=in.substr(start,p-start);++p;
  if(!consume(':'))return false;
  ws();start=p;
  while(p<in.size()&&in[p]!=','&&in[p]!='}'&&in[p]!=' '&&in[p]!='\r'&&in[p]!='\n'&&in[p]!='\t')++p;
  auto val=in.substr(start,p-start);
  if(val.empty())return false;
  std::uint64_t bit=0;
  auto flag=[&](std::string_view name,bool& dest,std::uint64_t mask){
   if(key!=name)return;
   bit=mask;
   if(val=="true")dest=true;
   else if(val=="false")dest=false;
   else bit=0;
  };
  auto number=[&](std::string_view name,float lo,float hi,auto dest,std::uint64_t mask){
   if(key!=name)return;
   bit=mask;
   std::string s(val);char* end=nullptr;float v=std::strtof(s.c_str(),&end);
   if(end!=s.c_str()+s.size()||!std::isfinite(v)){bit=0;return;}
   dest(std::clamp(v,lo,hi));
  };
  auto integer=[&](std::string_view name,int lo,int hi,int& dest,std::uint64_t mask){
   if(key!=name)return;
   bit=mask;
   std::string s(val);char* end=nullptr;long v=std::strtol(s.c_str(),&end,10);
   if(end!=s.c_str()+s.size()){bit=0;return;}
   if(v<lo) v=lo;
   if(v>hi) v=hi;
   dest=static_cast<int>(v);
  };
  flag("lookEnabled",c.lookEnabled,1ULL<<0);flag("exposureEnabled",c.exposureEnabled,1ULL<<1);flag("godrays",c.godrays,1ULL<<2);
  flag("depthOcclusion",c.depthOcclusion,1ULL<<3);flag("bloom",c.bloom,1ULL<<4);flag("fog",c.fog,1ULL<<5);flag("lookTint",c.lookTint,1ULL<<6);
  number("intensity",0,2,[&](float v){c.intensity=v;},1ULL<<7);number("threshold",.5f,.99f,[&](float v){c.threshold=v;},1ULL<<8);
  number("rayLength",.1f,1.5f,[&](float v){c.rayLength=v;},1ULL<<9);number("decay",.7f,1.f,[&](float v){c.decay=v;},1ULL<<10);
  number("rayScale",.25f,1.f,[&](float v){c.rayScale=v;},1ULL<<11);integer("samples",8,64,c.samples,1ULL<<12);
  number("bloomIntensity",0,2,[&](float v){c.bloomIntensity=v;},1ULL<<13);number("bloomThreshold",.2f,1.f,[&](float v){c.bloomThreshold=v;},1ULL<<14);
  number("bloomRadius",.25f,2.f,[&](float v){c.bloomRadius=v;},1ULL<<15);
  number("fogDensity",0,.75f,[&](float v){c.fogDensity=v;},1ULL<<16);number("fogR",0,1,[&](float v){c.fogR=v;},1ULL<<17);
  number("fogG",0,1,[&](float v){c.fogG=v;},1ULL<<18);number("fogB",0,1,[&](float v){c.fogB=v;},1ULL<<19);
  number("contrast",.5f,2.f,[&](float v){c.contrast=v;},1ULL<<20);number("saturation",0,2,[&](float v){c.saturation=v;},1ULL<<21);
  number("temperature",-1.f,1.f,[&](float v){c.temperature=v;},1ULL<<22);
  number("tintR",0,2,[&](float v){c.tintR=v;},1ULL<<23);number("tintG",0,2,[&](float v){c.tintG=v;},1ULL<<24);number("tintB",0,2,[&](float v){c.tintB=v;},1ULL<<25);
  number("exposureStrength",0,2,[&](float v){c.exposureStrength=v;},1ULL<<26);number("adaptationUp",.1f,10.f,[&](float v){c.adaptationUp=v;},1ULL<<27);
  number("adaptationDown",.1f,10.f,[&](float v){c.adaptationDown=v;},1ULL<<28);number("exposureComp",-2.f,2.f,[&](float v){c.exposureComp=v;},1ULL<<29);
  number("minEv",-4.f,0.f,[&](float v){c.minEv=v;},1ULL<<30);number("maxEv",0.f,4.f,[&](float v){c.maxEv=v;},1ULL<<31);
  number("key",.05f,.6f,[&](float v){c.key=v;},1ULL<<32);number("metering",0,1,[&](float v){c.metering=v;},1ULL<<33);
  number("highlightRoll",0,1,[&](float v){c.highlightRoll=v;},1ULL<<34);integer("exposureMode",0,2,c.exposureMode,1ULL<<35);
  integer("worldMin",0,400,c.worldMin,1ULL<<36);
  if(!bit)return false;
  if(seen&bit)return false;
  seen|=bit;ws();
  if(p<in.size()&&in[p]=='}'){++p;break;}
  if(!consume(','))return false;
 }
 ws();
 if(p!=in.size())return false;
 result=c;return true;
}
inline std::string configJson(const Config& c){
 std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(6)<<std::boolalpha;
 s<<"{\"lookEnabled\":"<<c.lookEnabled<<",\"exposureEnabled\":"<<c.exposureEnabled<<",\"godrays\":"<<c.godrays<<",\"depthOcclusion\":"<<c.depthOcclusion<<",\"bloom\":"<<c.bloom<<",\"fog\":"<<c.fog<<",\"lookTint\":"<<c.lookTint;
 s<<",\"intensity\":"<<c.intensity<<",\"threshold\":"<<c.threshold<<",\"rayLength\":"<<c.rayLength<<",\"decay\":"<<c.decay<<",\"rayScale\":"<<c.rayScale<<",\"samples\":"<<c.samples;
 s<<",\"bloomIntensity\":"<<c.bloomIntensity<<",\"bloomThreshold\":"<<c.bloomThreshold<<",\"bloomRadius\":"<<c.bloomRadius;
 s<<",\"fogDensity\":"<<c.fogDensity<<",\"fogR\":"<<c.fogR<<",\"fogG\":"<<c.fogG<<",\"fogB\":"<<c.fogB;
 s<<",\"contrast\":"<<c.contrast<<",\"saturation\":"<<c.saturation<<",\"temperature\":"<<c.temperature<<",\"tintR\":"<<c.tintR<<",\"tintG\":"<<c.tintG<<",\"tintB\":"<<c.tintB;
 s<<",\"exposureStrength\":"<<c.exposureStrength<<",\"adaptationUp\":"<<c.adaptationUp<<",\"adaptationDown\":"<<c.adaptationDown<<",\"exposureComp\":"<<c.exposureComp;
 s<<",\"minEv\":"<<c.minEv<<",\"maxEv\":"<<c.maxEv<<",\"key\":"<<c.key<<",\"metering\":"<<c.metering<<",\"highlightRoll\":"<<c.highlightRoll<<",\"exposureMode\":"<<c.exposureMode<<",\"worldMin\":"<<c.worldMin<<"}\n";
 return s.str();
}
inline bool readConfig(const std::filesystem::path& path,Config& result){
 std::ifstream f(path,std::ios::binary);
 if(!f)return false;
 std::string s;char buf[1024];
 while(f){f.read(buf,sizeof(buf));s.append(buf,static_cast<size_t>(f.gcount()));if(s.size()>65536)return false;}
 return parseConfig(s,result);
}
inline bool writeConfig(const std::filesystem::path& path,const Config& c){
 std::error_code ec;std::filesystem::create_directories(path.parent_path(),ec);
 if(ec)return false;
 auto tmp=path;tmp+=".tmp";
 {std::ofstream f(tmp,std::ios::binary|std::ios::trunc);f<<configJson(c);f.flush();if(!f)return false;}
 std::filesystem::rename(tmp,path,ec);return !ec;
}
inline void resetLook(Config& c){
 const Config d;
 c.lookEnabled=d.lookEnabled;
 c.godrays=d.godrays; c.depthOcclusion=d.depthOcclusion; c.bloom=d.bloom; c.fog=d.fog; c.lookTint=d.lookTint;
 c.intensity=d.intensity; c.threshold=d.threshold; c.rayLength=d.rayLength; c.decay=d.decay; c.rayScale=d.rayScale; c.samples=d.samples;
 c.bloomIntensity=d.bloomIntensity; c.bloomThreshold=d.bloomThreshold; c.bloomRadius=d.bloomRadius;
 c.fogDensity=d.fogDensity; c.fogR=d.fogR; c.fogG=d.fogG; c.fogB=d.fogB;
 c.contrast=d.contrast; c.saturation=d.saturation; c.temperature=d.temperature;
 c.tintR=d.tintR; c.tintG=d.tintG; c.tintB=d.tintB;
}
inline void resetExposure(Config& c){
 const Config d;
 c.exposureEnabled=d.exposureEnabled;
 c.exposureStrength=d.exposureStrength; c.adaptationUp=d.adaptationUp; c.adaptationDown=d.adaptationDown; c.exposureComp=d.exposureComp;
 c.minEv=d.minEv; c.maxEv=d.maxEv; c.key=d.key; c.metering=d.metering; c.highlightRoll=d.highlightRoll;
 c.exposureMode=d.exposureMode; c.worldMin=d.worldMin;
}
inline bool applySetting(Config& c,std::string_view key,std::string_view value){
 // resetDefaults is handled by mod.cpp with module context (module-specific reset).
 if(key=="resetDefaults") return false;
 std::string full="{\""+std::string(key)+"\":"+std::string(value)+"}";
 Config next;
 if(!parseConfig(full,next))return false;
#define S(name) if(key==#name){c.name=next.name;return true;}
 S(lookEnabled)S(exposureEnabled)S(godrays)S(depthOcclusion)S(bloom)S(fog)S(lookTint)S(intensity)S(threshold)S(rayLength)S(decay)S(rayScale)S(samples)
 S(bloomIntensity)S(bloomThreshold)S(bloomRadius)S(fogDensity)S(fogR)S(fogG)S(fogB)S(contrast)S(saturation)S(temperature)S(tintR)S(tintG)S(tintB)
 S(exposureStrength)S(adaptationUp)S(adaptationDown)S(exposureComp)S(minEv)S(maxEv)S(key)S(metering)S(highlightRoll)S(exposureMode)S(worldMin)
#undef S
 return false;
}
}