#pragma once
// ABI subset of the upstream Preloader SDK. Registration table and C export match
// upstream PL_REGISTER_MOD; no constructor or logger is invoked.
// Derived from the GodRays 1.0.4 source (TheRealBatu, GPLv3 permission) and
// Auto-Exposure (Electrocharge / Custom Buffers MIT notices kept in NOTICES).
#include <filesystem>
#include <string>
#include <jni.h>
namespace pl::log { class Logger; }
namespace pl::mod {
struct ModInfo {
 std::string id, displayName, author, version;
 std::filesystem::path entryPath;
 std::string entryFileName;
 std::filesystem::path libraryPath, iconPath, manifestPath, modRootPath;
};
class ModContext {
 JavaVM* mJavaVm{}; ModInfo mInfo; pl::log::Logger* mLogger{};
public:
 const std::string& id() const noexcept { return mInfo.id; }
 std::filesystem::path configDir() const { return mInfo.modRootPath / "config"; }
};
using LifecycleFunction=bool(*)(void*,ModContext&);
struct ModRegistration { void* instance{}; LifecycleFunction load{},enable{},disable{},unload{}; };
}
#define PL_REGISTER_MOD(TYPE, INSTANCE_EXPR) \
extern "C" __attribute__((visibility("default"))) pl::mod::ModRegistration* PLGetModRegistration() { \
 static TYPE& instance=(INSTANCE_EXPR); \
 static pl::mod::ModRegistration reg{&instance, \
 [](void* p,pl::mod::ModContext& c){return static_cast<TYPE*>(p)->load(c);}, \
 [](void* p,pl::mod::ModContext& c){return static_cast<TYPE*>(p)->enable(c);}, \
 [](void* p,pl::mod::ModContext& c){return static_cast<TYPE*>(p)->disable(c);}, \
 [](void* p,pl::mod::ModContext& c){return static_cast<TYPE*>(p)->unload(c);}}; return &reg; }
