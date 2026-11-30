#include "frame_update.hpp"
#include "il2cpp.hpp"
#include "settings.hpp"
#include "features/camera/dressing_room.hpp"
#include "features/diagnostics/diagnostics.hpp"
#include "features/graphics/graphics.hpp"
#include "features/live/portrait_live.hpp"
#include "features/live/preview_reveal.hpp"
#include "features/motion/physics.hpp"

namespace solis {
  namespace {
    void (*updateOriginal)(void*, void*);
    std::shared_ptr<const Settings> lastSnapshot;

    void update(void* manager, void* info) {
      updateOriginal(manager, info);
      const auto snapshot = settings();
      graphics::update(manager, snapshot);
      if (snapshot != lastSnapshot) {
        dressing_room::settingsChanged(*snapshot);
        physics::settingsChanged(*snapshot);
        lastSnapshot = snapshot;
      }
      portrait_live::tick(snapshot->enabled && snapshot->orientation == Orientation::Portrait);
      preview_reveal::tick();
      diagnostics::tick();
    }
  }

  void installFrameUpdate() {
    auto method = il2cpp::method("solis-submodule.Runtime.dll", "Solis.Common", "SolisQualityManager", "Update", 0);
    if (il2cpp::hook(method, reinterpret_cast<void*>(update), reinterpret_cast<void**>(&updateOriginal), "graphics.liveUpdate"))
      preview_reveal::install();
  }
}
