#include "portrait_live.hpp"
#include "preview_reveal.hpp"
#include "panorama_overlay.hpp"
#include "portrait_rect.hpp"
#include "runtime/unity_access.hpp"
#include "runtime/settings.hpp"
#include <cstdio>

namespace solis::portrait_live {
  namespace {
    constexpr auto game    = "Assembly-CSharp.dll";
    constexpr auto photo   = "Solis.Photography";
    constexpr auto vl      = "vl-unity.Runtime.dll";
    constexpr auto feature = "graphics.portraitLive";
    using portrait_rect::Vec2;
    struct ConcertView {
      void* presenterClass;
      const char* contentField;
    };
    ConcertView standard{nullptr, "_previewContent"}, panorama{nullptr, "_content"};
    const ConcertView* activeView = nullptr;
    il2cpp::Method screenWidth, screenHeight, controllerInstance, rebuild, parentComponent, gameObjectTransform, isMovie;
    void* controllerClass  = nullptr;
    void* liveContentClass = nullptr;
    int aspect = -1, panoramaIsPreview = -1;
    uint32_t preview = 0, player = 0, controller = 0;
    portrait_rect::Edit image;
    Vec2 originalRatio{};
    int appliedWidth = 0, appliedHeight = 0;
    using Callback        = void (*)(void*, void*);
    Callback bindOriginal = nullptr, resetOriginal = nullptr;
    Callback panoramaBindOriginal = nullptr, panoramaResetOriginal = nullptr;

    bool call(const il2cpp::Method& method, void* object, void** args = nullptr) {
      void* exception = nullptr;
      il2cpp::tryInvoke(method, object, args, exception);
      return !exception;
    }

    void restore(bool gameWillResetCamera) {
      if (!controller) return;
      if (activeView == &panorama) panorama_overlay::restore();
      bool ok = portrait_rect::apply(image, false);
      void* camera = il2cpp::retained(controller);
      if (!gameWillResetCamera && unity::alive(camera)) {
        il2cpp::write(camera, aspect, originalRatio);
        if (!call(rebuild, camera)) ok = false;
      }
      portrait_rect::release(image);
      il2cpp::release(controller);
      controller = 0;
      appliedWidth = appliedHeight = 0;
      il2cpp::report(feature, ok ? "restored game framing" : "could not fully restore game framing");
    }

    void releaseLayout(bool gameWillResetCamera) {
      restore(gameWillResetCamera);
      activeView = nullptr;
    }

    void end(bool gameWillResetCamera) {
      preview_reveal::unbind();
      releaseLayout(gameWillResetCamera);
      il2cpp::release(preview);
      il2cpp::release(player);
      preview = player = 0;
    }

    void* presenterFor(void* owner, const ConcertView& view) {
      void* args[]{il2cpp::typeObject(view.presenterClass)};
      void* presenter = il2cpp::invoke(parentComponent, owner, args);
      return il2cpp::fieldObject(presenter, view.contentField) == owner ? presenter : nullptr;
    }
    bool capture(void* owner) {
      void* camera = il2cpp::invoke(controllerInstance);
      if (!unity::alive(camera) || il2cpp::objectClass(camera) != controllerClass) return false;
      // Both concert scenes place their fixed 1920 x 1080 image under a full-canvas parent.
      void* presenter = presenterFor(owner, *activeView);
      void* target = il2cpp::fieldObject(presenter, "_horizontalRenderTarget");
      void* rect   = unity::alive(target) ? il2cpp::invoke(gameObjectTransform, target) : nullptr;
      originalRatio = il2cpp::read<Vec2>(camera, aspect);
      controller    = il2cpp::retain(camera);
      if (!controller) return false;
      if (!portrait_rect::capture(rect, image)) return false;
      image.resize = true;
      image.portrait = {{0, 0}, {1, 1}, {}, {}};
      return true;
    }

    void begin(void* self, const ConcertView& view, void* livePlayer) {
      // The incoming presenter has already configured the shared render camera.
      // Release the previous UI without writing its ratio into the new scene.
      end(true);
      preview = il2cpp::retain(self);
      if (!preview) return;
      if (unity::alive(livePlayer)) player = il2cpp::retain(livePlayer);
      if (player) preview_reveal::bind(il2cpp::fieldObject(presenterFor(self, view), "_commonUi"));
      activeView = &view;
      il2cpp::report(feature, activeView == &panorama ? "360° Live preview ready" : "3D concert preview ready");
      auto s = settings();
      tick(s->enabled && s->orientation == Orientation::Portrait);
    }

    void bindHook(void* self, void* info) {
      bindOriginal(self, info);
      void* content = il2cpp::fieldObject(self, "_content");
      void* mode = content && il2cpp::objectClass(content) == liveContentClass ? il2cpp::fieldObject(content, "_livePresenter") : nullptr;
      if (mode && !unity::value<bool>(isMovie, mode, nullptr, true))
        begin(self, standard, il2cpp::fieldObject(mode, "_3DPresenter"));
      else if (self == il2cpp::retained(preview)) end(false);
    }

    void panoramaBindHook(void* self, void* info) {
      panoramaBindOriginal(self, info);
      if (il2cpp::read<bool>(self, panoramaIsPreview)) {
        void* controls = il2cpp::fieldObject(self, "_livePresenter");
        begin(self, panorama, il2cpp::fieldObject(controls, "_livePresenter"));
      }
      else if (self == il2cpp::retained(preview)) end(false);
    }

    void resetHook(void* self, void* info) {
      if (self == il2cpp::retained(preview)) end(true);
      resetOriginal(self, info);
    }

    void panoramaResetHook(void* self, void* info) {
      if (self == il2cpp::retained(preview)) end(true);
      panoramaResetOriginal(self, info);
    }
  }

  void* previewPlayer() {
    return il2cpp::retained(player);
  }

  float followFramingScale() {
    if (appliedWidth <= 0 || originalRatio.x <= 0 || originalRatio.y <= 0) return 1.f;
    return originalRatio.x / originalRatio.y * static_cast<float>(appliedHeight) / appliedWidth;
  }

  void tick(bool forcePortrait) {
    if (!activeView || (!forcePortrait && !controller)) return;
    // These verified static Int32 getters are called on Unity's update thread.
    using ScreenSize = int (*)(void*);
    int width        = reinterpret_cast<ScreenSize>(screenWidth.address)(screenWidth.info);
    int height       = reinterpret_cast<ScreenSize>(screenHeight.address)(screenHeight.info);
    if (!forcePortrait || width <= 0 || height <= width) {
      restore(false);
      return;
    }
    if (width == appliedWidth && height == appliedHeight) {
      if (activeView == &panorama) panorama_overlay::refreshInsets(width, height);
      return;
    }
    void* owner = il2cpp::retained(preview);
    if (!unity::alive(owner)) {
      end(false);
      return;
    }
    if (!controller && !capture(owner)) {
      releaseLayout(false);
      il2cpp::report(feature, "unavailable: concert camera or layout missing");
      return;
    }
    const Vec2 ratio{static_cast<float>(width), static_cast<float>(height)};
    void* camera = il2cpp::retained(controller);
    void* rect   = il2cpp::retained(image.handle);
    if (!unity::alive(camera) || !unity::alive(rect)) {
      releaseLayout(false);
      return;
    }
    il2cpp::write(camera, aspect, ratio);
    // Use the game's buffer size limit and notify its texture consumers.
    if (!call(rebuild, camera)) {
      releaseLayout(false);
      il2cpp::report(feature, "unavailable: concert render target rebuild failed");
      return;
    }
    if (!portrait_rect::apply(image, true)) {
      releaseLayout(false);
      il2cpp::report(feature, "unavailable: concert layout refresh failed");
      return;
    }
    if (activeView == &panorama) panorama_overlay::apply(owner, width, height);
    appliedWidth  = width;
    appliedHeight = height;
    char status[96];
    std::snprintf(status, sizeof(status), "full-screen concert preview at %d x %d", width, height);
    il2cpp::report(feature, status);
  }

  void install() {
    controllerClass     = il2cpp::klass(vl, "VL.Rendering", "VLSRPCameraController");
    aspect              = il2cpp::fieldOffset(controllerClass, "aspectRatio");
    screenWidth         = unity::method("Screen", "get_width", 0);
    screenHeight        = unity::method("Screen", "get_height", 0);
    controllerInstance  = il2cpp::method(vl, "VL", "VLCameraController", "get_Instance", 0);
    rebuild             = il2cpp::method(vl, "VL.Rendering", "VLSRPCameraController", "UpdateRenderTarget", 0);
    parentComponent     = il2cpp::method(unity::core, "UnityEngine", "Component", "GetComponentInParent", 1, {"System.Type"});
    gameObjectTransform = unity::method("GameObject", "get_transform", 0);
    if (!portrait_rect::initialize() || aspect < 0 || !screenWidth || !screenHeight || !controllerInstance || !rebuild || !parentComponent || !gameObjectTransform) {
      il2cpp::report(feature, "unavailable: missing concert viewport metadata");
      return;
    }

    standard.presenterClass = il2cpp::klass(game, photo, "PhotographyPresenter");
    liveContentClass = il2cpp::klass(game, photo, "PhotographyLivePresenter");
    isMovie = il2cpp::method(game, photo, "PhotographyLiveModePresenter", "get_IsMvMode", 0);
    auto bind = il2cpp::method(game, photo, "PhotographyPreviewContentPresenter", "Bind", 0);
    auto reset = il2cpp::method(game, photo, "PhotographyMainBase", "ResetCameraRender", 0);
    if (!liveContentClass || !standard.presenterClass || !isMovie || !bind || !reset)
      il2cpp::report("graphics.portraitLive.preview", "unavailable: missing concert viewport metadata");
    else if (il2cpp::hook(reset, reinterpret_cast<void*>(resetHook), reinterpret_cast<void**>(&resetOriginal), "graphics.portraitLive.reset"))
      il2cpp::hook(bind, reinterpret_cast<void*>(bindHook), reinterpret_cast<void**>(&bindOriginal), "graphics.portraitLive.preview");

    constexpr auto content360 = "Photography360LiveContentPresenter";
    panorama_overlay::initialize();
    panorama.presenterClass = il2cpp::klass(game, photo, "Photography360LivePresenter");
    panoramaIsPreview = il2cpp::fieldOffset(il2cpp::klass(game, photo, content360), "_isPreview");
    auto bind360 = il2cpp::method(game, photo, content360, "Bind", 0);
    auto reset360 = il2cpp::method(game, photo, content360, "ResetCameraRender", 0);
    if (!panorama.presenterClass || panoramaIsPreview < 0 || !bind360 || !reset360)
      il2cpp::report("graphics.portraitLive.panorama", "unavailable: missing concert viewport metadata");
    else if (il2cpp::hook(reset360, reinterpret_cast<void*>(panoramaResetHook), reinterpret_cast<void**>(&panoramaResetOriginal), "graphics.portraitLive.panoramaReset"))
      il2cpp::hook(bind360, reinterpret_cast<void*>(panoramaBindHook), reinterpret_cast<void**>(&panoramaBindOriginal), "graphics.portraitLive.panorama");
  }
}
