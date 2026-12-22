#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>
#include <pl/memory/Hook.hpp>
#include <EGL/egl.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <exception>
#include <filesystem>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>

#include "config.hpp"
#include "gamehooks.hpp"
#include "menu.hpp"
#include "renderer.hpp"

namespace lucent {
using Clock = std::chrono::steady_clock;
using SwapFn = EGLBoolean (*)(EGLDisplay, EGLSurface);

static SwapFn swapOriginal = nullptr;
static void* swapTarget = nullptr;
static std::atomic<bool> enabled{false};
static std::atomic<bool> hooked{false};

static std::mutex rendererMutex;
static std::mutex hookMutex;
static std::mutex configMutex;
static std::filesystem::path configPath;
static Config config;
static std::atomic<bool> menuDirty{false};

static Renderer renderer;
static bool lookRegistered = false;
static bool exposureRegistered = false;
static EGLSurface lastSurface = EGL_NO_SURFACE;
static EGLDisplay lastDisplay = EGL_NO_DISPLAY;

// Async config persistence. No disk I/O is performed on EGL/render callbacks.
// All mutable persistence state is protected by persistence.m.
struct ConfigPersistence {
  std::mutex m;
  std::condition_variable cv;
  std::string pendingJson;   // latest desired serialized config
  std::string lastSavedJson; // last JSON known to be on disk (or loaded baseline)
  std::filesystem::path path;
  bool dirty = false;        // pendingJson needs to be written
  bool stop = false;
  bool started = false;
  std::thread worker;
};
static ConfigPersistence persistence;

static std::mutex diskReloadMutex;
static Config diskReloadConfig;
static bool diskReloadHasConfig = false;
static std::atomic<bool> diskReloadPending{false};

static bool writeConfigJsonFile(const std::filesystem::path& path, const std::string& json) {
  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(), ec);
  if (ec) return false;
  auto tmp = path;
  tmp += ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    f << json;
    f.flush();
    if (!f) return false;
  }
  std::filesystem::rename(tmp, path, ec);
  return !ec;
}

static void persistenceWorker() {
  using namespace std::chrono;
  auto nextReload = Clock::now();
  std::unique_lock<std::mutex> lock(persistence.m);
  while (true) {
    const bool shouldReload = Clock::now() >= nextReload;
    if (!persistence.stop && !persistence.dirty && !shouldReload) {
      persistence.cv.wait_until(lock, nextReload);
      continue;
    }
    if (persistence.stop && !persistence.dirty) break;

    const bool doSave = persistence.dirty;
    const std::string jsonToWrite = persistence.pendingJson;
    const std::filesystem::path pathToWrite = persistence.path;
    const std::string lastSaved = persistence.lastSavedJson;
    lock.unlock();

    if (doSave) {
      bool ok = false;
      if (!pathToWrite.empty()) ok = writeConfigJsonFile(pathToWrite, jsonToWrite);
      lock.lock();
      if (ok) {
        persistence.lastSavedJson = jsonToWrite;
        if (persistence.pendingJson == jsonToWrite) persistence.dirty = false;
      } else {
        // Keep dirty/pendingJson for retry. Avoid tight spin.
        if (!persistence.stop) {
          persistence.cv.wait_for(lock, milliseconds(250));
        } else {
          // Unload path: best-effort final write attempted; do not block shutdown forever.
          persistence.dirty = false;
        }
      }
      // Re-loop promptly if newer pending arrived or stop requested.
      continue;
    }

    // Periodic reload (only when there are no unsaved local changes).
    if (Clock::now() >= nextReload) {
      nextReload = Clock::now() + milliseconds(500);
      if (!pathToWrite.empty()) {
        Config disk;
        if (readConfig(pathToWrite, disk)) {
          const std::string diskJson = configJson(disk);
          bool external = false;
          lock.lock();
          const bool noUnsaved = !persistence.dirty && persistence.pendingJson == persistence.lastSavedJson;
          if (noUnsaved && diskJson != persistence.lastSavedJson) {
            persistence.lastSavedJson = diskJson;
            persistence.pendingJson = diskJson;
            external = true;
          }
          lock.unlock();
          if (external) {
            {
              std::lock_guard g(diskReloadMutex);
              diskReloadConfig = disk;
              diskReloadHasConfig = true;
            }
            diskReloadPending.store(true, std::memory_order_release);
          }
          lock.lock();
          continue;
        }
      }
      lock.lock();
    }
  }
}

static void startPersistenceWorker() {
  std::lock_guard<std::mutex> lock(persistence.m);
  if (persistence.started) return;
  persistence.stop = false;
  persistence.started = true;
  persistence.worker = std::thread(persistenceWorker);
}

static void stopPersistenceWorker() {
  std::thread worker;
  {
    std::lock_guard<std::mutex> lock(persistence.m);
    if (!persistence.started) return;
    persistence.stop = true;
    persistence.cv.notify_all();
    worker = std::move(persistence.worker);
    persistence.started = false;
  }
  if (worker.joinable()) worker.join();
}

static void queueConfigSave(const Config& snapshot) {
  const std::string json = configJson(snapshot);
  {
    std::lock_guard<std::mutex> lock(persistence.m);
    persistence.pendingJson = json;
    persistence.dirty = (json != persistence.lastSavedJson);
    persistence.path = configPath;
    if (persistence.dirty) persistence.cv.notify_all();
  }
}

static void applyDiskReloadIfPending() {
  if (!diskReloadPending.exchange(false, std::memory_order_acq_rel)) return;
  Config disk;
  bool has = false;
  {
    std::lock_guard g(diskReloadMutex);
    if (diskReloadHasConfig) {
      disk = diskReloadConfig;
      has = true;
    }
  }
  if (!has) return;
  bool changed = false;
  {
    std::lock_guard guard(configMutex);
    if (configJson(disk) != configJson(config)) {
      config = disk;
      changed = true;
    }
  }
  if (changed) menuDirty.store(true, std::memory_order_release);
}

static Config snapshotConfig() {
  std::lock_guard guard(configMutex);
  return config;
}

static void changeSetting(std::string_view moduleId, std::string_view key, std::string_view value) {
  bool resetRequested = (key == "resetDefaults" && (value == "true" || value == "1"));
  // Ignore reset toggle being turned off; the reset action is the "on" press.
  if (key == "resetDefaults" && !resetRequested) return;

  Config snapshot;
  bool changed = false;
  bool doReset = false;
  {
    std::lock_guard guard(configMutex);
    Config next = config;
    if (key == "resetDefaults") {
      if (moduleId == LookModule) resetLook(next);
      else if (moduleId == ExposureModule) resetExposure(next);
      else return;
      doReset = true;
    } else {
      if (!applySetting(next, key, value)) return;
    }
    const std::string nextJson = configJson(next);
    if (nextJson == configJson(config)) {
      // For reset toggles, still emit a menu refresh so the toggle returns to inactive.
      if (!doReset) return;
    } else {
      config = next;
      changed = true;
    }
    snapshot = config;
  }

  // Always refresh menu on reset so the momentary toggle returns to "false".
  if (changed || doReset) menuDirty.store(true, std::memory_order_release);
  if (changed) {
    queueConfigSave(snapshot);
    log("Lucent settings updated");
  } else if (doReset) {
    // Ensure persisted state is consistent even if values were already defaults.
    queueConfigSave(snapshot);
  }
}

static void registerMenus(const std::string& owner) {
  Config snapshot;
  {
    std::lock_guard guard(configMutex);
    snapshot = config;
  }
  if (!lookRegistered) {
    pl::modmenu::ModuleInfo m;
    m.moduleId = std::string(LookModule);
    m.modId = owner;
    m.displayName = "Lucent - Look";
    m.description = "Sun/moon rays, bloom, fog, tint and color grading";
    m.defaultEnabled = snapshot.lookEnabled;
    m.hideInHudEditor = true;
    m.configs = lookEntries(snapshot);
    m.onToggle = [](std::string_view id, bool state) {
      if (id == LookModule) changeSetting(id, "lookEnabled", state ? "true" : "false");
    };
    m.onConfigChanged = [](std::string_view id, std::string_view key, std::string_view value) {
      changeSetting(id, key, value);
    };
    lookRegistered = pl::modmenu::registerModule(m);
  }
  if (!exposureRegistered) {
    pl::modmenu::ModuleInfo m;
    m.moduleId = std::string(ExposureModule);
    m.modId = owner;
    m.displayName = "Lucent - Exposure";
    m.description = "Separate auto-exposure module with adaptation controls";
    m.defaultEnabled = snapshot.exposureEnabled;
    m.hideInHudEditor = true;
    m.configs = exposureEntries(snapshot);
    m.onToggle = [](std::string_view id, bool state) {
      if (id == ExposureModule) changeSetting(id, "exposureEnabled", state ? "true" : "false");
    };
    m.onConfigChanged = [](std::string_view id, std::string_view key, std::string_view value) {
      changeSetting(id, key, value);
    };
    exposureRegistered = pl::modmenu::registerModule(m);
  }
}

static EGLBoolean swap(EGLDisplay display, EGLSurface surface) {
  try {
    std::lock_guard guard(rendererMutex);
    if (!enabled.load(std::memory_order_acquire)) {
      renderer.clearCurrent();
    } else {
      // No disk I/O in render callbacks. External config reloads are applied by the
      // background persistence worker and picked up here as already-parsed snapshots.
      applyDiskReloadIfPending();

      const bool refresh = menuDirty.exchange(false, std::memory_order_acq_rel);
      const Config snapshot = snapshotConfig();
      if (refresh) {
        if (lookRegistered) pl::modmenu::setModuleEnabled(LookModule, snapshot.lookEnabled);
        if (exposureRegistered) pl::modmenu::setModuleEnabled(ExposureModule, snapshot.exposureEnabled);
      }

      const bool validSurface = display != EGL_NO_DISPLAY && surface != EGL_NO_SURFACE &&
                                eglGetCurrentContext() != EGL_NO_CONTEXT &&
                                eglGetCurrentDisplay() == display &&
                                eglGetCurrentSurface(EGL_DRAW) == surface;
      int w = 0;
      int h = 0;
      const bool hasSize = validSurface && eglQuerySurface(display, surface, EGL_WIDTH, &w) &&
                           eglQuerySurface(display, surface, EGL_HEIGHT, &h) && w > 0 && h > 0;
      const bool look = snapshot.lookEnabled;
      const bool exposure = snapshot.exposureEnabled && snapshot.exposureMode > 0;

      if (hasSize && (look || exposure)) {
        if (lastSurface != surface || lastDisplay != display) {
          renderer.onSurfaceChanged();
          lastSurface = surface;
          lastDisplay = display;
        }
        renderer.draw(eglGetCurrentContext(), w, h, snapshot);
      } else {
        renderer.clearCurrent();
      }
    }
  } catch (const std::exception& e) {
    __android_log_print(ANDROID_LOG_ERROR, "Lucent", "render/config exception: %s", e.what());
  } catch (...) {
    __android_log_print(ANDROID_LOG_ERROR, "Lucent", "render/config unknown exception");
  }
  return swapOriginal ? swapOriginal(display, surface) : EGL_FALSE;
}

class Mod {
public:
  bool load(pl::mod::ModContext& context) {
    try {
      configPath = context.configDir() / "config.json";
      Config loaded;
      if (readConfig(configPath, loaded)) {
        std::lock_guard guard(configMutex);
        config = loaded;
      } else {
        // First run: persist defaults (load-time only, not a render callback).
        Config snapshot;
        {
          std::lock_guard guard(configMutex);
          snapshot = config;
        }
        writeConfig(configPath, snapshot);
      }
      {
        const std::string json = configJson(snapshotConfig());
        std::lock_guard<std::mutex> lock(persistence.m);
        persistence.path = configPath;
        persistence.lastSavedJson = json;
        persistence.pendingJson = json;
        persistence.dirty = false;
      }
      startPersistenceWorker();
      __android_log_print(ANDROID_LOG_INFO, "Lucent", "load owner=%s config=%s", context.id().c_str(), configPath.c_str());
      return true;
    } catch (const std::exception& e) {
      __android_log_print(ANDROID_LOG_ERROR, "Lucent", "load: %s", e.what());
      return false;
    }
  }

  bool enable(pl::mod::ModContext& context) {
    try {
      registerMenus(context.id());
      std::lock_guard guard(hookMutex);
      if (!swapTarget) {
        void* egl = reinterpret_cast<void*>(eglSwapBuffers);
        void* original = nullptr;
        if (!egl || pl::memory::hook(egl, reinterpret_cast<void*>(swap), &original) != 0 || !original) {
          log("EGL swap hook rejected");
          return false;
        }
        swapTarget = egl;
        swapOriginal = reinterpret_cast<SwapFn>(original);
        hooked.store(true, std::memory_order_release);
      }
      enabled.store(true, std::memory_order_release);
      gamehooks::install();
      log("Lucent enabled; EGL hook installed; game hooks inert");
      return true;
    } catch (const std::exception& e) {
      __android_log_print(ANDROID_LOG_ERROR, "Lucent", "enable: %s", e.what());
      return false;
    }
  }

  bool disable(pl::mod::ModContext&) {
    enabled.store(false, std::memory_order_release);
    gamehooks::remove();
    std::lock_guard guard(rendererMutex);
    renderer.clearCurrent();
    return true;
  }

  bool unload(pl::mod::ModContext& c) {
    disable(c);
    // Ensure pending config changes are flushed before worker exits.
    queueConfigSave(snapshotConfig());
    stopPersistenceWorker();
    if (lookRegistered) {
      pl::modmenu::unregisterModule(LookModule);
      lookRegistered = false;
    }
    if (exposureRegistered) {
      pl::modmenu::unregisterModule(ExposureModule);
      exposureRegistered = false;
    }
    if (swapTarget) {
      pl::memory::unhook(swapTarget, reinterpret_cast<void*>(swap));
      swapTarget = nullptr;
      swapOriginal = nullptr;
      hooked.store(false, std::memory_order_release);
    }
    return true;
  }
};

static Mod instance;
} // namespace lucent

PL_REGISTER_MOD(lucent::Mod, lucent::instance)
