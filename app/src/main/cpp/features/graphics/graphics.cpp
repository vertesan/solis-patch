#include "graphics.hpp"
#include "runtime/unity_access.hpp"
#include "features/camera/camera.hpp"
#include "runtime/settings.hpp"
#include <algorithm>

namespace solis::graphics {
  namespace {
    // Solis.Common.OrientationType in the game uses different IDs than the companion.
    enum class GameOrientation : int { Unknown = 0, Auto = 1, FixedPortrait = 2, FixedLandscape = 3, StartsWithPortrait = 4, StartsWithLandscape = 5 };
    GameOrientation requestedOrientation(Orientation setting, GameOrientation original) {
      switch (setting) {
        case Orientation::Original: return original;
        case Orientation::Portrait: return GameOrientation::FixedPortrait;
        case Orientation::Landscape: return GameOrientation::FixedLandscape;
      }
      return original;
    }
    constexpr auto game                             = "solis-submodule.Runtime.dll";
    constexpr auto ns                               = "Solis.Common";
    constexpr auto quality                          = "SolisQualityManager";
    void (*applyOriginal)(void*, void*)             = nullptr;
    void (*fpsOriginal)(int, void*)                 = nullptr;
    void (*managerFpsOriginal)(void*, float, void*) = nullptr;
    void (*orientationOriginal)(void*, GameOrientation, void*)  = nullptr;
    // Value layouts verified in dump.cs: UniTask source@0/token@8; CancellationToken source@0.
    struct AsyncTask {
      void* source;
      int16_t token;
    };
    struct CancellationToken {
      void* source;
    };
    static_assert(sizeof(AsyncTask) == 16 && sizeof(CancellationToken) == 8);
    AsyncTask (*orientationAsyncOriginal)(void*, GameOrientation, CancellationToken, void*) = nullptr;
    void (*renderScaleOriginal)(void*, float, void*)                            = nullptr;
    bool (*dofOriginal)(void*, void*)                                           = nullptr;
    float (*reflectionOriginal)(void*, void*)                                   = nullptr;
    il2cpp::Method getFps, setFps, getManagerFps, setManagerFps, setOrientation, getPipeline, getScale, setScale, getLod, setLod, getQuality, setQuality, getQualityNames;
    int maxPixelOffset = -1, qualityOffset = -1, minScaleOffset = -1;
    uint32_t managerHandle = 0, orientationHandle = 0, pipelineHandle = 0;
    int originalPixels = 0, originalQuality = 0, originalUnityQuality = 0;
    GameOrientation originalOrientation = GameOrientation::Auto;
    float originalMinScale = 1, originalManagerFps = 60, originalRenderScale = 1, originalLod = 1;
    int originalFps  = -1;
    bool fpsCaptured = false, managerFpsCaptured = false, graphicsApplied = false, orientationApplied = false;
    bool internalChange = false;
    std::shared_ptr<const Settings> lastSettings;

    template <class T>
    void setStatic(const il2cpp::Method& m, T value) {
      void* args[] = {&value};
      il2cpp::invoke(m, nullptr, args);
    }
    void captureManager(void* self) {
      if (il2cpp::retained(managerHandle) == self) return;
      if (managerHandle) il2cpp::release(managerHandle);
      managerHandle    = il2cpp::retain(self);
      originalPixels   = il2cpp::read<int>(self, maxPixelOffset);
      originalQuality  = il2cpp::read<int>(self, qualityOffset);
      originalMinScale = il2cpp::read<float>(self, minScaleOffset, 1);
      if (!managerFpsCaptured) originalManagerFps = unity::value<float>(getManagerFps, self, nullptr, 60);
      lastSettings.reset();
    }
    void restoreManager(void* self) {
      il2cpp::write(self, maxPixelOffset, originalPixels);
      il2cpp::write(self, qualityOffset, originalQuality);
      il2cpp::write(self, minScaleOffset, originalMinScale);
    }
    void capturePipeline() {
      void* current = il2cpp::invoke(getPipeline);
      if (current == il2cpp::retained(pipelineHandle)) return;
      if (pipelineHandle) {
        void* previous = il2cpp::retained(pipelineHandle);
        if (unity::alive(previous) && renderScaleOriginal) renderScaleOriginal(previous, originalRenderScale, setScale.info);
        il2cpp::release(pipelineHandle);
        pipelineHandle = 0;
      }
      if (current && unity::alive(current)) {
        pipelineHandle      = il2cpp::retain(current);
        originalRenderScale = unity::value<float>(getScale, current, nullptr, 1);
      }
    }
    void apply(void* self, const Settings& s) {
      internalChange = true;
      if (!fpsCaptured) {
        originalFps = unity::value<int>(getFps, nullptr, nullptr, -1);
        fpsCaptured = true;
      }
      if (fpsOriginal) fpsOriginal(s.enabled && s.fps > 0 ? s.fps : originalFps, setFps.info);
      if (managerFpsOriginal) managerFpsOriginal(self, s.enabled && s.fps > 0 ? static_cast<float>(s.fps) : originalManagerFps, setManagerFps.info);
      const bool custom = s.enabled && s.graphicsEnabled;
      if (custom) {
        if (!graphicsApplied) {
          originalUnityQuality = unity::value<int>(getQuality);
          originalLod          = unity::value<float>(getLod, nullptr, nullptr, 1);
        }
        int index   = std::clamp(s.qualityLevel, 0, 5);
        auto* names = static_cast<unity::ArrayHeader*>(il2cpp::invoke(getQualityNames));
        if (names && names->length > 0 && names->length < 64) index = std::min(index, static_cast<int>(names->length) - 1);
        int current = unity::value<int>(getQuality);
        if (current != index) {
          bool expensive = true;
          void* args[]   = {&index, &expensive};
          il2cpp::invoke(setQuality, nullptr, args);
        }
        il2cpp::write(self, maxPixelOffset, s.maxBufferPixel);
        il2cpp::write(self, qualityOffset, index);
        il2cpp::write(self, minScaleOffset, std::min(s.renderScale, 1.0f));
        static constexpr float biases[] = {.25f, .5f, 1, 1.5f, 2, 3};
        setStatic(setLod, biases[id(s.lodQuality)]);
        capturePipeline();
        if (void* pipeline = il2cpp::retained(pipelineHandle); unity::alive(pipeline) && renderScaleOriginal) renderScaleOriginal(pipeline, s.renderScale, setScale.info);
      } else if (graphicsApplied) {
        restoreManager(self);
        bool expensive = true;
        void* args[]   = {&originalUnityQuality, &expensive};
        il2cpp::invoke(setQuality, nullptr, args);
        setStatic(setLod, originalLod);
        if (void* pipeline = il2cpp::retained(pipelineHandle); unity::alive(pipeline) && renderScaleOriginal) renderScaleOriginal(pipeline, originalRenderScale, setScale.info);
        if (pipelineHandle) {
          il2cpp::release(pipelineHandle);
          pipelineHandle = 0;
        }
      }
      graphicsApplied   = custom;
      const bool orient = s.enabled && s.orientation != Orientation::Original;
      if (void* controller = il2cpp::retained(orientationHandle); controller && orientationOriginal) {
        if (orient || orientationApplied) orientationOriginal(controller, orient ? requestedOrientation(s.orientation, originalOrientation) : originalOrientation, setOrientation.info);
      }
      orientationApplied = orient;
      internalChange     = false;
    }
    void applyHook(void* self, void* info) {
      captureManager(self);
      if (graphicsApplied) {
        restoreManager(self);
        setStatic(setLod, originalLod);
      }
      applyOriginal(self, info);
      originalPixels   = il2cpp::read<int>(self, maxPixelOffset);
      originalQuality  = il2cpp::read<int>(self, qualityOffset);
      originalMinScale = il2cpp::read<float>(self, minScaleOffset, 1);
      if (graphicsApplied) {
        originalUnityQuality = unity::value<int>(getQuality);
        originalLod          = unity::value<float>(getLod, nullptr, nullptr, 1);
      }
      apply(self, *settings());
    }
    void fpsHook(int fps, void* info) {
      if (!internalChange) {
        originalFps = fps;
        fpsCaptured = true;
      }
      auto s = settings();
      fpsOriginal(s->enabled && s->fps > 0 ? s->fps : fps, info);
    }
    void managerFpsHook(void* self, float fps, void* info) {
      if (!internalChange) {
        originalManagerFps = fps;
        managerFpsCaptured = true;
      }
      auto s = settings();
      managerFpsOriginal(self, s->enabled && s->fps > 0 ? static_cast<float>(s->fps) : fps, info);
    }
    AsyncTask orientationAsyncHook(void* self, GameOrientation orientation, CancellationToken token, void* info) {
      if (il2cpp::retained(orientationHandle) != self) {
        if (orientationHandle) il2cpp::release(orientationHandle);
        orientationHandle = il2cpp::retain(self);
      }
      if (!internalChange) originalOrientation = orientation;
      auto s = settings();
      return orientationAsyncOriginal(self, s->enabled ? requestedOrientation(s->orientation, orientation) : orientation, token, info);
    }
    void scaleHook(void* self, float scale, void* info) {
      auto s = settings();
      if (!internalChange && s->enabled && s->graphicsEnabled) {
        if (il2cpp::retained(pipelineHandle) != self) {
          if (pipelineHandle) il2cpp::release(pipelineHandle);
          pipelineHandle = il2cpp::retain(self);
        }
        originalRenderScale = scale;
      }
      renderScaleOriginal(self, s->enabled && s->graphicsEnabled ? s->renderScale : scale, info);
    }
    bool dofHook(void* self, void* info) {
      auto s = settings();
      const auto mode = camera::activeMode();
      return s->enabled && mode && s->cameraProfiles[*mode].disableDof ? false : dofOriginal(self, info);
    }
    float reflectionHook(void* self, void* info) {
      auto s                          = settings();
      static constexpr float scales[] = {.25f, 1.0f / 3, .5f, 1};
      return s->enabled && s->graphicsEnabled ? scales[id(s->reflectionQuality)] : reflectionOriginal(self, info);
    }
  }

  void update(void* manager, const std::shared_ptr<const Settings>& snapshot) {
    captureManager(manager);
    if (snapshot != lastSettings) {
      apply(manager, *snapshot);
      lastSettings = snapshot;
    }
  }

  void install() {
    auto* manager   = il2cpp::klass(game, ns, quality);
    maxPixelOffset  = il2cpp::fieldOffset(manager, "MaxBufferPixel");
    qualityOffset   = il2cpp::fieldOffset(manager, "QualitySettingsLevel");
    minScaleOffset  = il2cpp::fieldOffset(manager, "MinBufferScale");
    getFps          = unity::method("Application", "get_targetFrameRate", 0);
    setFps          = unity::method("Application", "set_targetFrameRate", 1);
    getManagerFps   = il2cpp::method(game, ns, quality, "get_TargetFrameRate", 0);
    setManagerFps   = il2cpp::method(game, ns, quality, "set_TargetFrameRate", 1);
    setOrientation  = il2cpp::method(game, ns, "ScreenOrientationControllerBase", "SetOrientation", 1);
    getPipeline     = il2cpp::method(unity::core, "UnityEngine.Rendering", "GraphicsSettings", "get_currentRenderPipeline", 0);
    getScale        = il2cpp::method("Unity.RenderPipelines.Universal.Runtime.dll", "UnityEngine.Rendering.Universal", "UniversalRenderPipelineAsset", "get_renderScale", 0);
    setScale        = il2cpp::method("Unity.RenderPipelines.Universal.Runtime.dll", "UnityEngine.Rendering.Universal", "UniversalRenderPipelineAsset", "set_renderScale", 1);
    getLod          = unity::method("QualitySettings", "get_lodBias", 0);
    setLod          = unity::method("QualitySettings", "set_lodBias", 1);
    getQuality      = unity::method("QualitySettings", "GetQualityLevel", 0);
    setQuality      = unity::method("QualitySettings", "SetQualityLevel", 2);
    getQualityNames = unity::method("QualitySettings", "get_names", 0);
    il2cpp::hook(setFps, reinterpret_cast<void*>(fpsHook), reinterpret_cast<void**>(&fpsOriginal), "graphics.fps");
    il2cpp::hook(setManagerFps, reinterpret_cast<void*>(managerFpsHook), reinterpret_cast<void**>(&managerFpsOriginal), "graphics.gameFps");
    orientationOriginal = reinterpret_cast<void (*)(void*, GameOrientation, void*)>(setOrientation.address);
    il2cpp::hook(il2cpp::method(game, ns, "ScreenOrientationControllerBase", "InternalSetOrientationAsync", 2), reinterpret_cast<void*>(orientationAsyncHook), reinterpret_cast<void**>(&orientationAsyncOriginal), "graphics.orientationAsync");
    il2cpp::hook(setScale, reinterpret_cast<void*>(scaleHook), reinterpret_cast<void**>(&renderScaleOriginal), "graphics.renderScale");
    il2cpp::hook(il2cpp::method("Unity.RenderPipelines.Universal.Runtime.dll", "VL.PostProcessing", "VLDOF", "IsActive", 0), reinterpret_cast<void*>(dofHook), reinterpret_cast<void**>(&dofOriginal), "camera.depthOfField");
    il2cpp::hook(il2cpp::method("WaterSystem.dll", "UnityEngine.Rendering.Universal", "PlanarReflections", "GetScaleValue", 0), reinterpret_cast<void*>(reflectionHook), reinterpret_cast<void**>(&reflectionOriginal), "graphics.planarReflections");
    il2cpp::hook(il2cpp::method(game, ns, quality, "ApplySetting", 0), reinterpret_cast<void*>(applyHook), reinterpret_cast<void**>(&applyOriginal), "graphics.apply");
    il2cpp::report("graphics.volumeIndex", "unsupported: no matching profile-index setting in SolisQualityManager 6.1.1");
  }
}
