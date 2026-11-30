#include "preview_reveal.hpp"
#include "features/camera/camera.hpp"
#include "runtime/unity_access.hpp"

namespace solis::preview_reveal {
  namespace {
    // ScriptableRenderContext contains one IntPtr in the shipped ARM64 build.
    struct RenderContext { void* pointer; };
    using RenderEnd = void (*)(RenderContext, void*, void*);
    using SetCover = void (*)(void*, bool, void*);
    RenderEnd endOriginal = nullptr;
    SetCover coverOriginal = nullptr;
    il2cpp::Method setCover, getFrame;
    uint32_t owner = 0, expectedCamera = 0;
    bool armed = false, pending = false;
    int requestedAt = 0;

    int frame() {
      return reinterpret_cast<int (*)(void*)>(getFrame.address)(getFrame.info);
    }
    void clearRequest() {
      pending = false;
      il2cpp::release(expectedCamera);
      expectedCamera = 0;
    }
    void reveal() {
      clearRequest();
      if (void* ui = il2cpp::retained(owner); unity::alive(ui)) coverOriginal(ui, false, setCover.info);
    }
    void coverHook(void* self, bool show, void* info) {
      if (self == il2cpp::retained(owner)) {
        if (show) clearRequest(); // A later show supersedes a deferred hide.
        else {
          if (pending) return;
          if (armed) {
            armed = false;
            if (camera::requested()) {
              pending = true;
              requestedAt = frame();
              return; // Playback starts as soon as we return to the presenter.
            }
          }
        }
      }
      coverOriginal(self, show, info);
    }
    void renderEndHook(RenderContext context, void* camera, void* info) {
      endOriginal(context, camera, info);
      if (pending && expectedCamera && camera == il2cpp::retained(expectedCamera)) {
        reveal();
        il2cpp::report("camera.previewCover", "first playback frame rendered");
      }
    }
  }

  void bind(void* commonUi) {
    if (!coverOriginal || !unity::alive(commonUi)) return;
    owner = il2cpp::retain(commonUi);
    armed = owner != 0;
  }
  void unbind() {
    if (pending) reveal();
    il2cpp::release(owner);
    owner = 0;
    armed = false;
  }
  bool needsPose(void* camera) { return pending && camera != il2cpp::retained(expectedCamera); }
  void expectRender(void* camera) {
    if (il2cpp::retained(expectedCamera) == camera) return;
    il2cpp::release(expectedCamera);
    expectedCamera = il2cpp::retain(camera);
  }
  void tick() {
    // Let the game continue if this preview cannot produce a manual-camera frame
    // (missing actor/bone, disabled camera, or a different renderer).
    constexpr unsigned maxUpdates = 4;
    if (pending && (!camera::requested() || static_cast<unsigned>(frame()) - static_cast<unsigned>(requestedAt) >= maxUpdates)) {
      reveal();
      il2cpp::report("camera.previewCover", "resumed normal reveal");
    }
  }
  void install() {
    getFrame = unity::method("Time", "get_frameCount", 0);
    setCover = il2cpp::method("Assembly-CSharp.dll", "Solis.Photography", "PhotographyCommonUIPresenter", "SetActiveBlackScreen", 1, {"System.Boolean"});
    const auto end = il2cpp::method(unity::core, "UnityEngine.Rendering", "RenderPipelineManager", "EndCameraRendering", 2,
                                     {"UnityEngine.Rendering.ScriptableRenderContext", "UnityEngine.Camera"});
    if (getFrame && setCover && end &&
        il2cpp::hook(end, reinterpret_cast<void*>(renderEndHook), reinterpret_cast<void**>(&endOriginal), "camera.previewRender"))
      il2cpp::hook(setCover, reinterpret_cast<void*>(coverHook), reinterpret_cast<void**>(&coverOriginal), "camera.previewCover");
  }
}
