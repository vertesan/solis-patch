#include "camera.hpp"
#include "camera_math.hpp"
#include "features/live/portrait_live.hpp"
#include "features/live/preview_reveal.hpp"
#include "runtime/il2cpp.hpp"
#include "runtime/settings.hpp"
#include <atomic>
#include <chrono>
#include <cctype>
#include <cstring>
#include <iterator>
#include <limits>
#include <mutex>
#include <vector>

namespace solis::camera {
  namespace {
    using namespace math;
    using il2cpp::Method;
    constexpr const char* core          = "UnityEngine.CoreModule.dll";
    constexpr const char* liveAssembly  = "solis-submodule.Runtime.dll";
    constexpr const char* liveNamespace = "Solis.Common.Live";
    constexpr const char* liveType      = "SolisLivePlayerBase";

    // All retained Unity objects are released on scene removal/disable. No instance
    // offsets, raw array layouts or foreign game's camera-state layouts are used.
    struct Handle {
      uint32_t id = 0;
      Handle()    = default;
      explicit Handle(void* object)
          : id(object ? il2cpp::retain(object) : 0) {}
      Handle(const Handle&)            = delete;
      Handle& operator=(const Handle&) = delete;
      Handle(Handle&& other) noexcept
          : id(other.id) {
        other.id = 0;
      }
      Handle& operator=(Handle&& other) noexcept {
        if (this != &other) {
          reset();
          id       = other.id;
          other.id = 0;
        }
        return *this;
      }
      ~Handle() {
        reset();
      }
      void* get() const {
        return id ? il2cpp::retained(id) : nullptr;
      }
      void reset(void* object = nullptr) {
        if (id) il2cpp::release(id);
        id = object ? il2cpp::retain(object) : 0;
      }
    };
    struct BoneTarget {
      Handle actor, transform;
      std::optional<HumanBone> boneId;
      Method getter{};
      bool threw        = false;
      std::optional<CameraMode> announcedMode;
      std::chrono::steady_clock::time_point retryAfter{};
    };
    struct LiveSession {
      Handle player;
      Handle pendingActors;
      std::vector<Handle> actors;
      BoneTarget target;
      int actorCount = 0;
    };
    struct HiddenRenderer {
      Handle renderer;
      bool enabled;
    };
    struct Input {
      float x = 0, y = 0, z = 0, yaw = 0, pitch = 0;
    };
    std::mutex inputMutex;
    Input pendingInput;
    std::vector<CameraAction> pendingActions;
    std::atomic<std::optional<CameraMode>> controlledMode{std::nullopt};
    std::atomic_int rosterSize   = 0;
    void setRosterSize(int count) {
      // The game thread owns roster updates; the companion worker reads the count.
      if (rosterSize.load() == count) return;
      rosterSize.store(count);
      il2cpp::notifyStatusChanged();
    }
    std::vector<LiveSession> sessions;
    bool hasBoneTargets = false;
    std::vector<HiddenRenderer> hiddenRenderers;
    Handle hiddenActor, heldCamera;

    struct Api {
      Method alive, activeBehaviour, cameraMain, outputCamera, componentTransform;
      Method position, rotation, setPose, fov, setFov, clip, setClip, frame, delta;
      Method playing, bone, arrayLength, arrayValue, children, rendererEnabled, setRendererEnabled, objectName;
      Handle rendererType;
    } api;
    struct State {
      bool initialized = false, overrideEnabled = false, feedback = true, smoothed = false;
      CameraMode mode = CameraMode::Free;
      int lastFrame = -1;
      float yaw = 0, pitch = 0, stageYaw = 0;
      uint32_t livePlayer = 0;
      Vec3 position{}, followCenter{}, previousBone{}, baselinePosition{};
      Quat rotation{}, baselineRotation{};
      float baselineFov = 60, baselineClip = .3f;
    } state;
    PerCameraMode<CameraParameters> sessionProfiles{};
    std::shared_ptr<const Settings> appliedSettings;

    template <class T>
    T value(const Method& method, void* object = nullptr, void** args = nullptr, T fallback = {}) {
      void* result = il2cpp::invoke(method, object, args);
      void* data   = result ? il2cpp::unbox(result) : nullptr;
      T out        = fallback;
      if (data) std::memcpy(&out, data, sizeof(T));
      return out;
    }
    bool alive(void* object) {
      if (!object) return false;
      void* args[]{object};
      return value<bool>(api.alive, nullptr, args);
    }
    void scalar(const Method& method, void* object, float number) {
      void* args[]{&number};
      il2cpp::invoke(method, object, args);
    }
    void pose(void* camera, Vec3 p, Quat q) {
      if (!finite(p) || !finite(q)) return;
      void* transform = il2cpp::invoke(api.componentTransform, camera);
      if (!alive(transform)) return;
      void* args[]{&p, &q};
      il2cpp::invoke(api.setPose, transform, args);
    }
    void feedback(const char* message) {
      if (state.feedback) il2cpp::report("camera", message);
    }
    enum class MissingTarget { None,
                               Stage,
                               Actor,
                               Bone,
                               Getter,
                               Exception };
    MissingTarget missingTarget = MissingTarget::None;
    void waitForTarget(MissingTarget reason) {
      if (missingTarget == reason) return;
      missingTarget = reason;
      switch (reason) {
        case MissingTarget::Stage:
          feedback("waiting for stage layout");
          break;
        case MissingTarget::Actor:
          feedback("waiting for live performers");
          break;
        case MissingTarget::Getter:
          feedback("selected performer has no concrete bone getter");
          break;
        case MissingTarget::Exception:
          feedback("selected performer's bone getter threw");
          break;
        case MissingTarget::Bone:
          feedback("selected humanoid bone unavailable");
          break;
        default:
          break;
      }
    }
    void restoreHead() {
      for (auto& item : hiddenRenderers) {
        void* r = item.renderer.get();
        if (alive(r)) {
          bool enabled = item.enabled;
          void* args[]{&enabled};
          il2cpp::invoke(api.setRendererEnabled, r, args);
        }
      }
      hiddenRenderers.clear();
      hiddenActor.reset();
    }
    void restoreCamera(bool restorePose = true) {
      controlledMode.store(std::nullopt);
      restoreHead();
      void* camera = heldCamera.get();
      if (alive(camera)) {
        scalar(api.setClip, camera, state.baselineClip);
        if (restorePose) {
          scalar(api.setFov, camera, state.baselineFov);
          pose(camera, state.baselinePosition, state.baselineRotation);
        }
      }
      heldCamera.reset();
      state.initialized = false;
      state.smoothed    = false;
      state.lastFrame   = -1;
    }
    void synchronize(const std::shared_ptr<const Settings>& snapshot) {
      if (appliedSettings == snapshot) return;
      const auto previous = appliedSettings;
      appliedSettings = snapshot;
      const auto& s = *snapshot;
      const bool selectMode = !previous || previous->cameraMode != s.cameraMode;
      auto wasReset = [&](CameraMode mode) {
        if (!previous) return false;
        if (previous->perModeResetCounters && s.perModeResetCounters)
          return previous->cameraProfileResets[mode] != s.cameraProfileResets[mode];
        // Old companions and cached startup snapshots only identify the last global reset.
        return mode == s.cameraMode && previous->cameraResetGeneration != s.cameraResetGeneration;
      };
      const bool selectedReset = wasReset(s.cameraMode);
      if (selectMode || selectedReset) state.mode = s.cameraMode;
      if (!previous || selectedReset || previous->cameraEnabled != s.cameraEnabled) state.overrideEnabled = s.cameraEnabled;
      auto& active = sessionProfiles[state.mode];
      const int oldActor = active.targetIndex;
      const HumanBone oldBone = active.targetBone;
      for (CameraMode i : cameraModes) {
        auto& local = sessionProfiles[i];
        const auto& saved = s.cameraProfiles[i];
        if (!previous || (selectMode && i == state.mode) || wasReset(i)) {
          local = saved;
          continue;
        }
        // A change to one saved field must not erase input adjustments to the others.
        const auto& before = previous->cameraProfiles[i];
        auto sync = [&](auto field) {
          if (before.*field != saved.*field) local.*field = saved.*field;
        };
        sync(&CameraParameters::targetIndex);
        sync(&CameraParameters::targetBone);
        sync(&CameraParameters::cameraFov);
        sync(&CameraParameters::moveSpeed);
        sync(&CameraParameters::lookSpeed);
        if (before.automaticDistance != saved.automaticDistance ||
            (!saved.automaticDistance && before.followDistance != saved.followDistance)) {
          local.followDistance = saved.followDistance;
          local.automaticDistance = saved.automaticDistance;
        } else if (i == CameraMode::Follow && local.automaticDistance && previous->orientation != s.orientation) {
          local.followDistance = CameraParameters::defaults(i, s.orientation).followDistance;
        }
        sync(&CameraParameters::orbitAzimuth);
        sync(&CameraParameters::orbitElevation);
        sync(&CameraParameters::followHeight);
        sync(&CameraParameters::followOffsetX);
        sync(&CameraParameters::followOffsetY);
        sync(&CameraParameters::followOffsetZ);
        sync(&CameraParameters::smoothFollow);
        sync(&CameraParameters::firstPersonRoll);
        sync(&CameraParameters::hideHead);
        sync(&CameraParameters::disableDof);
      }
      if (selectMode || selectedReset) state.initialized = false;
      if (selectMode || selectedReset || active.targetIndex != oldActor || active.targetBone != oldBone) {
        state.smoothed = false;
        restoreHead();
      }
      if (selectedReset) feedback("camera reset");
    }
    Input consumeActions() {
      Input result;
      std::vector<CameraAction> actions;
      {
        std::lock_guard lock(inputMutex);
        result = pendingInput;
        actions.swap(pendingActions);
      }
      constexpr std::array bones{HumanBone::Hips, HumanBone::Spine, HumanBone::Chest, HumanBone::Neck, HumanBone::Head,
                                 HumanBone::LeftShoulder, HumanBone::RightShoulder, HumanBone::LeftUpperArm, HumanBone::RightUpperArm,
                                 HumanBone::LeftLowerArm, HumanBone::RightLowerArm};
      for (CameraAction action : actions) {
        auto& params = sessionProfiles[state.mode];
        switch (action) {
          case CameraAction::Reset:
            state.initialized = state.smoothed = false;
            params.resetView(state.mode, appliedSettings->orientation);
            feedback("camera reset");
            break;
          case CameraAction::CycleMode:
            state.mode        = cameraModes[(id(state.mode) + 1) % cameraModes.size()];
            state.smoothed    = false;
            state.initialized = false;
            restoreHead();
            feedback(state.mode == CameraMode::Free ? "free camera" : state.mode == CameraMode::Follow ? "follow camera"
                                                                       : "first-person camera");
            break;
          case CameraAction::NextPerformer:
            ++params.targetIndex;
            state.smoothed = false;
            restoreHead();
            break;
          case CameraAction::PreviousPerformer:
            --params.targetIndex;
            state.smoothed = false;
            restoreHead();
            break;
          case CameraAction::NextBone:
          case CameraAction::PreviousBone: {
            int index = 0;
            for (int i = 0; i < static_cast<int>(bones.size()); ++i)
              if (bones[i] == params.targetBone) index = i;
            params.targetBone     = bones[wrap(index + (action == CameraAction::NextBone ? 1 : -1), static_cast<int>(bones.size()))];
            state.smoothed = false;
            break;
          }
          case CameraAction::ToggleSubmode:
            if (state.mode == CameraMode::FirstPerson)
              params.firstPersonRoll = !params.firstPersonRoll;
            else
              params.smoothFollow = !params.smoothFollow;
            break;
          case CameraAction::IncreaseFov:
            params.cameraFov = std::min(120.f, params.cameraFov + 2);
            break;
          case CameraAction::DecreaseFov:
            params.cameraFov = std::max(10.f, params.cameraFov - 2);
            break;
          case CameraAction::ToggleCamera:
            state.overrideEnabled = !state.overrideEnabled;
            feedback(state.overrideEnabled ? "camera enabled" : "camera disabled");
            break;
          case CameraAction::IncreaseMoveSpeed:
            params.moveSpeed = std::min(30.f, params.moveSpeed * 1.25f);
            break;
          case CameraAction::DecreaseMoveSpeed:
            params.moveSpeed = std::max(.05f, params.moveSpeed / 1.25f);
            break;
          case CameraAction::IncreaseLookSpeed:
            params.lookSpeed = std::min(360.f, params.lookSpeed * 1.25f);
            break;
          case CameraAction::DecreaseLookSpeed:
            params.lookSpeed = std::max(1.f, params.lookSpeed / 1.25f);
            break;
          case CameraAction::ResetSensitivity:
            params.moveSpeed = appliedSettings->cameraProfiles[state.mode].moveSpeed;
            params.lookSpeed = appliedSettings->cameraProfiles[state.mode].lookSpeed;
            break;
          case CameraAction::ToggleFeedback:
            state.feedback = !state.feedback;
            break;
          default:
            break;
        }
      }
      return result;
    }
    LiveSession* currentLive(void* previewPlayer) {
      for (auto it = sessions.begin(); it != sessions.end();) {
        if (!alive(it->player.get()))
          it = sessions.erase(it);
        else
          ++it;
      }
      // The preview can render before Play(), and its exit still is captured after End().
      // Only the player belonging to this bound 3D preview gets that wider lifetime.
      if (previewPlayer) {
        for (auto& live : sessions)
          if (live.player.get() == previewPlayer && value<bool>(api.activeBehaviour, previewPlayer)) return &live;
      }
      for (auto it = sessions.rbegin(); it != sessions.rend(); ++it) {
        void* player = it->player.get();
        if (value<bool>(api.activeBehaviour, player) && value<bool>(api.playing, player)) return &*it;
      }
      return nullptr;
    }
    void updateRoster(LiveSession& live) {
      if (void* array = live.pendingActors.get()) {
        int count = std::clamp(value<int>(api.arrayLength, array), 0, 32);
        for (int i = 0; i < count; ++i) {
          void* args[]{&i};
          Handle tuple(il2cpp::invoke(api.arrayValue, array, args));
          void* actor = il2cpp::fieldObject(tuple.get(), "Item2");
          if (alive(actor)) live.actors.emplace_back(actor);
        }
        live.pendingActors.reset();
        live.actorCount = static_cast<int>(live.actors.size());
      }
      setRosterSize(live.actorCount);
    }
    void* targetActor(LiveSession& live) {
      const auto& params = sessionProfiles[state.mode];
      updateRoster(live);
      std::erase_if(live.actors, [](const Handle& actor) { return !alive(actor.get()); });
      live.actorCount = static_cast<int>(live.actors.size());
      setRosterSize(live.actorCount);
      return live.actors.empty() ? nullptr : live.actors[wrap(params.targetIndex, live.actorCount)].get();
    }
    void* targetBone(BoneTarget& target, void* actor, HumanBone id, std::chrono::steady_clock::time_point now) {
      hasBoneTargets = true;
      if (target.actor.get() != actor || target.boneId != id) {
        target = {};
        target.actor.reset(actor);
        target.boneId = id;
        target.getter = il2cpp::virtualOverride(api.bone, actor);
      }
      if (!target.getter) return nullptr;
      if (void* cached = target.transform.get()) {
        if (alive(cached)) return cached;
        target.transform.reset();
      }
      if (now < target.retryAfter) return nullptr;
      void* args[]{&id};
      void* exception = nullptr;
      void* bone      = il2cpp::tryInvoke(target.getter, actor, args, exception);
      target.threw    = exception != nullptr;
      if (!alive(bone)) {
        target.announcedMode.reset();
        target.retryAfter    = now + std::chrono::seconds(1);
        return nullptr;
      }
      target.transform.reset(bone);
      state.smoothed = false; // A replaced rig or actor gets a fresh tracking origin.
      return target.transform.get();
    }
    void clearBoneTargets() {
      if (!hasBoneTargets) return;
      for (auto& session : sessions) session.target = {};
      hasBoneTargets = false;
    }
    void hideHead(void* actor) {
      if (hiddenActor.get() != actor) {
        restoreHead();
        hiddenActor.reset(actor);
        void* type = api.rendererType.get();
        if (!type) return;
        bool includeInactive = true;
        void* args[]{type, &includeInactive};
        void* array = il2cpp::invoke(api.children, actor, args);
        if (!array) return;
        Handle rootedArray(array);
        int count = std::clamp(value<int>(api.arrayLength, array), 0, 256);
        for (int i = 0; i < count; ++i) {
          void* itemArgs[]{&i};
          void* renderer = il2cpp::invoke(api.arrayValue, array, itemArgs);
          if (!alive(renderer)) continue;
          auto name = il2cpp::stringUtf8(il2cpp::invoke(api.objectName, renderer));
          for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
          if (name.find("face") == std::string::npos && name.find("hair") == std::string::npos && name.find("head") == std::string::npos) continue;
          hiddenRenderers.push_back({Handle(renderer), value<bool>(api.rendererEnabled, renderer)});
        }
        if (hiddenRenderers.empty()) feedback("first-person: no named head/face/hair renderers found; geometry unchanged");
      }
      for (auto& item : hiddenRenderers)
        if (alive(item.renderer.get())) {
          bool enabled = false;
          void* args[]{&enabled};
          il2cpp::invoke(api.setRendererEnabled, item.renderer.get(), args);
        }
    }
    bool initializePose(LiveSession& live) {
      state.pitch = state.yaw = 0;
      if (state.livePlayer != live.player.id && appliedSettings) {
        // Hardware orbit adjustments belong to one performance; sliders persist across lives.
        sessionProfiles[CameraMode::Follow].orbitAzimuth = appliedSettings->cameraProfiles[CameraMode::Follow].orbitAzimuth;
        sessionProfiles[CameraMode::Follow].orbitElevation = appliedSettings->cameraProfiles[CameraMode::Follow].orbitElevation;
      }
      if (state.mode != CameraMode::FirstPerson) {
        // InitializeBase assigns the formation even when it creates one for a preview.
        void* layout = il2cpp::fieldObject(live.player.get(), "_actorLayout");
        void* transform = alive(layout) ? il2cpp::invoke(api.componentTransform, layout) : nullptr;
        if (!alive(transform)) return false;
        const float missing = std::numeric_limits<float>::quiet_NaN();
        const Vec3 center = value<Vec3>(api.position, transform, nullptr, {missing, missing, missing});
        const Quat rotation = value<Quat>(api.rotation, transform, nullptr, {0, 0, 0, missing});
        if (!finite(center) || !finite(rotation)) return false;
        state.stageYaw = stageHeading(rotation);
        if (state.mode == CameraMode::Free) {
          state.position = frontRowPosition(center, state.stageYaw);
          state.yaw = state.stageYaw;
        }
      }
      state.livePlayer = live.player.id;
      state.initialized = true;
      state.smoothed = false;
      return true;
    }
    void applyCamera(void* brain) {
      const auto s = settings();
      synchronize(s);
      Input controls    = consumeActions();
      auto& params = sessionProfiles[state.mode];
      LiveSession* live = s->enabled && state.overrideEnabled ? currentLive(portrait_live::previewPlayer()) : nullptr;
      if (!live) {
        setRosterSize(0);
        state.livePlayer = 0;
        clearBoneTargets();
        missingTarget = MissingTarget::None;
        restoreCamera(false);
        return;
      }
      void* camera     = il2cpp::invoke(api.outputCamera, brain);
      void* mainCamera = il2cpp::invoke(api.cameraMain);
      if (heldCamera.get() && heldCamera.get() != mainCamera) restoreCamera();
      // Avoid changing UI, reflection and secondary cameras.
      if (!alive(camera) || camera != mainCamera) return;
      if (state.mode == CameraMode::Free) updateRoster(*live);
      if (heldCamera.get() != camera) {
        restoreCamera();
        heldCamera.reset(camera);
        state.baselineClip = value<float>(api.clip, camera, nullptr, .3f);
      }
      void* transform = il2cpp::invoke(api.componentTransform, camera);
      if (!alive(transform)) {
        restoreCamera();
        return;
      }
      int frame = value<int>(api.frame);
      const bool openingPose = preview_reveal::needsPose(camera) &&
                               live->player.get() == portrait_live::previewPlayer() && value<bool>(api.playing, live->player.get());
      // The nested ManualUpdate/LateUpdate hooks may both fire in one Unity frame.
      // Capture and integrate only once, but reapply after the outer call as well.
      const bool newFrame = frame != state.lastFrame;
      if (newFrame || state.livePlayer != live->player.id || !state.initialized || openingPose) {
        if (newFrame) {
          state.baselinePosition = value<Vec3>(api.position, transform);
          state.baselineRotation = value<Quat>(api.rotation, transform);
          state.baselineFov      = value<float>(api.fov, camera, nullptr, 60);
        }
        if ((!state.initialized || state.livePlayer != live->player.id) && !initializePose(*live)) {
          restoreCamera();
          waitForTarget(MissingTarget::Stage);
          return;
        }
        if (openingPose) state.smoothed = false; // The first timeline pose can differ from the loading pose.
        const float frameTime = newFrame ? value<float>(api.delta, nullptr, nullptr, 1.f / 60) : 0.f;
        const float dt = std::clamp(frameTime, 0.f, .1f);
        if (state.mode != CameraMode::Follow) {
          state.yaw += controls.yaw * params.lookSpeed * dt;
          state.pitch = std::clamp(state.pitch + controls.pitch * params.lookSpeed * dt, -85.f, 85.f);
        }
        if (state.mode == CameraMode::Free) {
          missingTarget = MissingTarget::None;
          clearBoneTargets();
          auto forward   = direction(state.yaw, state.pitch);
          auto right     = normalized(cross(Vec3{0, 1, 0}, forward), {1, 0, 0});
          state.position = state.position + (right * controls.x + Vec3{0, 1, 0} * controls.y + forward * controls.z) * (params.moveSpeed * dt);
          state.rotation = lookRotation(forward);
          restoreHead();
          scalar(api.setClip, camera, state.baselineClip);
        } else {
          void* actor = targetActor(*live);
          if (!actor) {
            restoreCamera();
            waitForTarget(MissingTarget::Actor);
            return;
          }
          HumanBone boneId = state.mode == CameraMode::FirstPerson ? HumanBone::Head : params.targetBone;
          void* bone = targetBone(live->target, actor, boneId, std::chrono::steady_clock::now());
          if (!bone) {
            restoreCamera();
            waitForTarget(!live->target.getter ? MissingTarget::Getter : live->target.threw ? MissingTarget::Exception
                                                                                            : MissingTarget::Bone);
            return;
          }
          if (live->target.announcedMode != state.mode || missingTarget != MissingTarget::None) {
            feedback(state.mode == CameraMode::FirstPerson ? "first person: tracking live head" : "follow/orbit: tracking live bone");
            live->target.announcedMode = state.mode;
          }
          missingTarget = MissingTarget::None;
          const Vec3 p = value<Vec3>(api.position, bone, nullptr, {std::numeric_limits<float>::quiet_NaN(), 0, 0});
          if (!finite(p)) {
            restoreCamera(false);
            return;
          }
          if (state.mode == CameraMode::Follow) {
            if (controls.z != 0 && dt > 0) {
              params.followDistance = std::clamp(params.followDistance - controls.z * params.moveSpeed * dt, .05f, 30.f);
              params.automaticDistance = false;
            }
            params.followHeight   = std::clamp(params.followHeight + controls.y * params.moveSpeed * dt, -10.f, 10.f);
            params.orbitAzimuth = std::remainder(params.orbitAzimuth + (controls.yaw + controls.x) * params.lookSpeed * dt, 360.f);
            params.orbitElevation = std::clamp(params.orbitElevation + controls.pitch * params.lookSpeed * dt, -85.f, 85.f);
            state.followCenter = params.smoothFollow && state.smoothed
                ? followPosition(state.followCenter, state.previousBone, p, frameTime) : p;
            state.previousBone = p;
            state.smoothed = params.smoothFollow;
            const auto orbit = orbitPose(p, state.followCenter, params.followHeight, state.stageYaw, params.orbitAzimuth, params.orbitElevation,
                                         params.followDistance, {params.followOffsetX, params.followOffsetY, params.followOffsetZ});
            state.position = orbit.position;
            state.rotation = orbit.rotation;
            restoreHead();
            scalar(api.setClip, camera, state.baselineClip);
          } else {
            // Local head offsets are adjustable with the same movement controls.
            Quat q = value<Quat>(api.rotation, bone);
            params.followOffsetX += controls.x * params.moveSpeed * dt;
            params.followOffsetY += controls.y * params.moveSpeed * dt;
            params.followOffsetZ += controls.z * params.moveSpeed * dt;
            Vec3 offset{params.followOffsetX, params.followOffsetY, params.followOffsetZ + .08f};
            state.position = p + rotate(q, offset);
            auto up        = params.firstPersonRoll ? rotate(q, {0, 1, 0}) : Vec3{0, 1, 0};
            // First-person look starts at the head forward direction. Controls add local yaw/pitch.
            state.rotation = lookRotation(rotate(q, direction(state.yaw, state.pitch)), up);
            if (params.hideHead)
              hideHead(actor);
            else
              restoreHead();
            scalar(api.setClip, camera, .01f);
          }
        }
        state.lastFrame = frame;
      }
      if (finite(state.position) && finite(state.rotation)) {
        pose(camera, state.position, state.rotation);
        float fov = state.mode == CameraMode::Follow ? scaledVerticalFov(params.cameraFov, portrait_live::followFramingScale()) : params.cameraFov;
        scalar(api.setFov, camera, fov);
        controlledMode.store(state.mode);
        if (openingPose) preview_reveal::expectRender(camera);
      }
    }
    void (*setActorsOriginal)(void*, void*, void*) = nullptr;
    void setActorsHook(void* self, void* actors, void* info) {
      setActorsOriginal(self, actors, info);
      auto it = std::find_if(sessions.begin(), sessions.end(), [self](auto& session) { return session.player.get() == self; });
      if (it == sessions.end()) {
        if (sessions.size() >= 16) sessions.erase(sessions.begin());
        sessions.push_back({Handle(self), {}, {}, {}});
        it = std::prev(sessions.end());
      }
      // InitializeBase can call SetActors(null) at live startup. In 6.1.1
      // null preserves the game's roster; a non-null empty array clears it.
      if (actors) {
        setRosterSize(0);
        it->target = {};
        it->pendingActors.reset(actors);
        it->actors.clear();
      }
    }
    void (*destroyOriginal)(void*, void*) = nullptr;
    void destroyHook(void* self, void* info) {
      auto it = std::find_if(sessions.begin(), sessions.end(), [self](auto& session) { return session.player.get() == self; });
      if (it != sessions.end()) {
        if (state.livePlayer == it->player.id) {
          setRosterSize(0);
          state.livePlayer = 0;
          restoreCamera();
        }
        sessions.erase(it);
      }
      destroyOriginal(self, info);
    }
    void (*lateOriginal)(void*, void*) = nullptr;
    void prepareOriginal(void* brain) {
      // Prevent a frame without an active virtual-camera write from treating our
      // override as its own baseline. Cinemachine always sees the last game pose.
      void* camera = heldCamera.get();
      if (active() && alive(camera) && camera == il2cpp::invoke(api.outputCamera, brain)) {
        pose(camera, state.baselinePosition, state.baselineRotation);
        scalar(api.setFov, camera, state.baselineFov);
        scalar(api.setClip, camera, state.baselineClip);
      }
    }
    void lateHook(void* self, void* info) {
      prepareOriginal(self);
      lateOriginal(self, info);
      applyCamera(self);
    }
    void (*manualOriginal)(void*, void*) = nullptr;
    void manualHook(void* self, void* info) {
      prepareOriginal(self);
      manualOriginal(self, info);
      applyCamera(self);
    }
    void (*disableOriginal)(void*, void*) = nullptr;
    void disableHook(void* self, void* info) {
      if (heldCamera.get() == il2cpp::invoke(api.outputCamera, self)) restoreCamera();
      disableOriginal(self, info);
    }
    Method unity(const char* type, const char* name, int count, std::initializer_list<const char*> params = {}) {
      return il2cpp::method(core, "UnityEngine", type, name, count, params);
    }
  }

  std::optional<CameraMode> activeMode() {
    return controlledMode.load();
  }
  bool active() {
    return activeMode().has_value();
  }
  bool requested() {
    const auto s = settings();
    return s->enabled && (appliedSettings ? state.overrideEnabled : s->cameraEnabled);
  }
  int performerCount() {
    return rosterSize.load();
  }
  void input(float x, float y, float z, float yaw, float pitch) {
    auto safe = [](float v) { return std::isfinite(v) ? std::clamp(v, -1.f, 1.f) : 0.f; };
    std::lock_guard lock(inputMutex);
    pendingInput = {safe(x), safe(y), safe(z), safe(yaw), safe(pitch)};
  }
  void action(CameraAction code) {
    std::lock_guard lock(inputMutex);
    if (pendingActions.size() < 64) pendingActions.push_back(code);
  }
  void install() {
    api.alive              = unity("Object", "op_Implicit", 1, {"UnityEngine.Object"});
    api.activeBehaviour    = unity("Behaviour", "get_isActiveAndEnabled", 0);
    api.cameraMain         = unity("Camera", "get_main", 0);
    api.outputCamera       = il2cpp::method("Cinemachine.dll", "Cinemachine", "CinemachineBrain", "get_OutputCamera", 0);
    api.componentTransform = unity("Component", "get_transform", 0);
    api.position           = unity("Transform", "get_position", 0);
    api.rotation           = unity("Transform", "get_rotation", 0);
    api.setPose            = unity("Transform", "SetPositionAndRotation", 2, {"UnityEngine.Vector3", "UnityEngine.Quaternion"});
    api.fov                = unity("Camera", "get_fieldOfView", 0);
    api.setFov             = unity("Camera", "set_fieldOfView", 1, {"System.Single"});
    api.clip               = unity("Camera", "get_nearClipPlane", 0);
    api.setClip            = unity("Camera", "set_nearClipPlane", 1, {"System.Single"});
    api.frame              = unity("Time", "get_frameCount", 0);
    api.delta              = unity("Time", "get_unscaledDeltaTime", 0);
    api.playing            = il2cpp::method(liveAssembly, liveNamespace, liveType, "get_IsPlaying", 0);
    api.bone               = il2cpp::method("vl-unity.Runtime.dll", "VL.Core", "VLActorController", "GetHumanBodyBoneTransform", 1, {"UnityEngine.HumanBodyBones"});
    api.arrayLength        = il2cpp::method("mscorlib.dll", "System", "Array", "get_Length", 0);
    api.arrayValue         = il2cpp::method("mscorlib.dll", "System", "Array", "GetValue", 1, {"System.Int32"});
    api.children           = unity("Component", "GetComponentsInChildren", 2, {"System.Type", "System.Boolean"});
    api.rendererEnabled    = unity("Renderer", "get_enabled", 0);
    api.setRendererEnabled = unity("Renderer", "set_enabled", 1, {"System.Boolean"});
    api.objectName         = unity("Object", "get_name", 0);
    api.rendererType.reset(il2cpp::typeObject(il2cpp::klass(core, "UnityEngine", "Renderer")));
    if (!api.alive || !api.activeBehaviour || !api.cameraMain || !api.outputCamera || !api.componentTransform || !api.position || !api.rotation || !api.setPose || !api.fov || !api.setFov || !api.clip || !api.setClip || !api.frame || !api.delta || !api.playing || !api.bone || !api.arrayLength || !api.arrayValue) {
      il2cpp::report("camera", "unavailable: required 6.1.1 method missing");
      return;
    }
    auto setActors  = il2cpp::method(liveAssembly, liveNamespace, liveType, "SetActors", 1);
    auto rosterType = il2cpp::parameterTypeName(setActors, 0);
    rosterType.erase(std::remove(rosterType.begin(), rosterType.end(), ' '), rosterType.end());
    if (rosterType != "System.ValueTuple<System.Int32,Solis.Common.ISolisActorController>[]" && rosterType != "System.ValueTuple`2<System.Int32,Solis.Common.ISolisActorController>[]") {
      il2cpp::report("camera.live", ("unavailable: unexpected SetActors parameter: " + rosterType).c_str());
      il2cpp::report("camera", "unavailable: live roster signature mismatch");
      return;
    }
    bool ok = il2cpp::hook(setActors, reinterpret_cast<void*>(setActorsHook), reinterpret_cast<void**>(&setActorsOriginal), "camera.live");
    ok      = il2cpp::hook(il2cpp::method(liveAssembly, liveNamespace, liveType, "OnDestroy", 0), reinterpret_cast<void*>(destroyHook), reinterpret_cast<void**>(&destroyOriginal), "camera.lifecycle") && ok;
    ok      = il2cpp::hook(il2cpp::method("Cinemachine.dll", "Cinemachine", "CinemachineBrain", "ManualUpdate", 0), reinterpret_cast<void*>(manualHook), reinterpret_cast<void**>(&manualOriginal), "camera.manual") && ok;
    ok      = il2cpp::hook(il2cpp::method("Cinemachine.dll", "Cinemachine", "CinemachineBrain", "LateUpdate", 0), reinterpret_cast<void*>(lateHook), reinterpret_cast<void**>(&lateOriginal), "camera.frame") && ok;
    ok      = il2cpp::hook(il2cpp::method("Cinemachine.dll", "Cinemachine", "CinemachineBrain", "OnDisable", 0), reinterpret_cast<void*>(disableHook), reinterpret_cast<void**>(&disableOriginal), "camera.disable") && ok;
    il2cpp::report("camera", ok ? "ready; waiting for a live player" : "unavailable: hook registration failed");
  }
}
