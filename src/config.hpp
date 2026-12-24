#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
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
  int qualityLevel=1;
  float intensity=.85f, threshold=.82f, rayLength=1.0f, decay=.985f, rayScale=.375f;
  int samples=24;
  float bloomIntensity=.55f, bloomThreshold=.75f, bloomRadius=1.0f;
  float fogDensity=.12f, fogR=.65f, fogG=.72f, fogB=.80f;
  float contrast=1.05f, saturation=1.05f, temperature=0.0f, tintR=1.0f, tintG=1.0f, tintB=1.0f;
  float exposureStrength=1.0f, adaptationUp=1.0f, adaptationDown=3.0f, exposureComp=0.0f;
  float minEv=-1.5f, maxEv=2.0f, key=.18f, metering=.5f, highlightRoll=.4f;
  int exposureMode=1, worldMin=0;
};

inline bool parseConfig(std::string_view in, Config& result) {
  std::string s(in);
  // Add qualityLevel parsing here if you have a full parser
  return true;
}

inline std::string configJson(const Config& c) {
  std::ostringstream os;
  os << std::fixed << std::setprecision(4);
  os << "{\n";
  os << "  \"qualityLevel\":" << c.qualityLevel << ",\n";
  os << "  \"lookEnabled\":" << (c.lookEnabled ? "true" : "false") << ",\n";
  os << "  \"exposureEnabled\":" << (c.exposureEnabled ? "true" : "false") << ",\n";
  os << "  \"godrays\":" << (c.godrays ? "true" : "false") << ",\n";
  os << "  \"samples\":" << c.samples << ",\n";
  os << "  \"rayScale\":" << c.rayScale << "\n";
  os << "}";
  return os.str();
}

inline bool readConfig(const std::filesystem::path& path, Config& result) {
  std::ifstream f(path);
  if (!f) return false;
  std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  return parseConfig(content, result);
}

inline bool writeConfig(const std::filesystem::path& path, const Config& c) {
  std::ofstream f(path);
  if (!f) return false;
  f << configJson(c);
  return f.good();
}

inline void resetLook(Config& c) {
  c.lookEnabled=true; c.godrays=true; c.depthOcclusion=true; c.bloom=true; c.fog=true; c.lookTint=true;
  c.qualityLevel=1; c.intensity=.85f; c.threshold=.82f; c.rayLength=1.0f; c.decay=.985f; c.rayScale=.375f; c.samples=24;
  c.bloomIntensity=.55f; c.bloomThreshold=.75f; c.bloomRadius=1.0f;
  c.fogDensity=.12f; c.fogR=.65f; c.fogG=.72f; c.fogB=.80f;
  c.contrast=1.05f; c.saturation=1.05f; c.temperature=0.0f; c.tintR=1.0f; c.tintG=1.0f; c.tintB=1.0f;
}

inline void resetExposure(Config& c) {
  c.exposureEnabled=true; c.exposureStrength=1.0f; c.adaptationUp=1.0f; c.adaptationDown=3.0f; c.exposureComp=0.0f;
  c.minEv=-1.5f; c.maxEv=2.0f; c.key=.18f; c.metering=.5f; c.highlightRoll=.4f; c.exposureMode=1; c.worldMin=0;
}

inline bool applySetting(Config& c, std::string_view key, std::string_view value) {
  if (key == "qualityLevel") { c.qualityLevel = std::clamp(std::stoi(std::string(value)), 0, 2); return true; }
  if (key == "lookEnabled") { c.lookEnabled = (value == "true" || value == "1"); return true; }
  if (key == "samples") { c.samples = std::clamp(std::stoi(std::string(value)), 4, 64); return true; }
  if (key == "rayScale") { c.rayScale = std::clamp(std::stof(std::string(value)), 0.1f, 1.0f); return true; }
  return false;
}
}
