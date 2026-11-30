#include "bootstrap.hpp"
#include "il2cpp.hpp"
#include "features/network/certificates.hpp"
#include "features/network/endpoints.hpp"
#include "features/camera/camera.hpp"
#include "features/camera/dressing_room.hpp"
#include "features/graphics/graphics.hpp"
#include "features/motion/physics.hpp"
#include "features/diagnostics/diagnostics.hpp"
#include "features/live/portrait_live.hpp"
#include "frame_update.hpp"
#include "main.hpp"
#include "shadowhook.h"
#include <mutex>

namespace solis {
  namespace {
    std::once_flag registration, ready;
    bool registered = false;
    int (*originalInit)(const char*);
    int onInit(const char* domain) {
      int result = originalInit(domain);
      std::call_once(ready, [] {
        try {
          if (!il2cpp::initialize(nullptr)) return;
          certificates::installUnityTlsHook();
          endpoints::install();
          il2cpp::report("runtime", "Camera hooks (1/3)");
          camera::install();
          dressing_room::install();
          il2cpp::report("runtime", "Graphics and physics hooks (2/3)");
          graphics::install();
          physics::initialize();
          portrait_live::install();
          installFrameUpdate();
          il2cpp::report("runtime", "Diagnostics hooks (3/3)");
          diagnostics::install();
          il2cpp::report("runtime", "Ready");
        } catch (const std::exception& e) {
          il2cpp::report("runtime", e.what());
        }
      });
      return result;
    }
    void finished(int error, const char*, const char* symbol, void*, void*, void*, void*) {
      il2cpp::report(symbol, error ? shadowhook_to_errmsg(error) : "Hook installed");
    }
  }
  bool bootstrap() {
    std::call_once(registration, [] {
      il2cpp::report("runtime", "Waiting for Unity");
      int e = shadowhook_init(SHADOWHOOK_MODE_UNIQUE, false);
      if (e) {
        il2cpp::report("runtime", shadowhook_to_errmsg(e));
        return;
      }
      auto init = shadowhook_hook_sym_name_callback("libil2cpp.so", "il2cpp_init", reinterpret_cast<void*>(onInit), reinterpret_cast<void**>(&originalInit), finished, nullptr);
      const bool http = certificates::registerCysharpHook(finished);
      registered = init && http;
      if (!init) il2cpp::report("runtime", "Cannot register IL2CPP initialization hook");
    });
    return registered;
  }
}
