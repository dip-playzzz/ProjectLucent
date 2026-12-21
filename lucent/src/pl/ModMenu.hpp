#pragma once
// ABI subset of upstream Preloader ModMenu.hpp / ModMenuConfig.hpp.
// Derived from GodRays 1.0.4 source (TheRealBatu, GPLv3 permission).
#include <functional>
#include <string>
#include <string_view>
#include <vector>
namespace pl::modmenu {
enum class ConfigType { Toggle, SliderInt, SliderFloat, Radio, Color, Keybind, Text, Button };
struct ConfigEntry {std::string key,displayName;ConfigType type{};std::string defaultValue,minValue,maxValue,dependsOn;};
struct ModuleInfo {std::string moduleId,displayName,description,modId;bool defaultEnabled{},hideInHudEditor{};std::vector<ConfigEntry> configs;std::function<void(std::string_view,bool)> onToggle;std::function<void(std::string_view,std::string_view,std::string_view)> onConfigChanged;std::function<void(std::string_view,std::string_view,bool)> onKeybind;};
__attribute__((visibility("default"))) bool registerModule(const ModuleInfo&);
__attribute__((visibility("default"))) void setModuleEnabled(std::string_view,bool);
__attribute__((visibility("default"))) void unregisterModule(std::string_view);
__attribute__((visibility("default"))) bool setConfigSchemaJson(std::string_view,std::string_view);
__attribute__((visibility("default"))) void clearConfigSchema(std::string_view);
}
