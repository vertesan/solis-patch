#include "dressing_room.hpp"
#include "runtime/settings.hpp"
#include "runtime/unity_access.hpp"

namespace solis::dressing_room {
  namespace {
    constexpr auto game = "Assembly-CSharp.dll";
    constexpr auto ns = "Solis.OutGame";
    struct Vector2 { float x, y; };
    void* roomClass;
    il2cpp::Method setDof, addRotate, getPitchYaw;
    void (*setDofOriginal)(void*, bool, void*);
    void (*rotateOriginal)(void*, Vector2, void*);
    void (*stageOriginal)(void*, void*, int, void*, float, void*);
    int controllerOffset, cameraOffset, modelOffset, rangeOffset, minOffset, maxOffset;
    int distanceOffset, focalOffset, focalTargetOffset;
    uint32_t room, rotatedModel;
    bool suppressDof, wideOrbit;

    void* orbitCamera(void* owner) {
      return il2cpp::read<void*>(il2cpp::read<void*>(owner, controllerOffset), cameraOffset);
    }

    void clampPitch() {
      if (void* model = il2cpp::retained(rotatedModel)) {
        // A zero drag re-clamps pitch to the game's range and lets its normal interpolation settle.
        Vector2 zero{};
        void* args[] = {&zero};
        il2cpp::invoke(addRotate, model, args);
      }
    }

    void forgetModel() {
      il2cpp::release(rotatedModel);
      rotatedModel = 0;
    }

    void stage(void* camera, void* vcam, int stageId, void* state, float dt, void* info) {
      constexpr int aim = 1; // CinemachineCore.Stage.Aim
      void* model = il2cpp::read<void*>(camera, modelOffset);
      if (stageId != aim || !rotatedModel || !model || model != il2cpp::retained(rotatedModel)) {
        stageOriginal(camera, vcam, stageId, state, dt, info);
        return;
      }
      void* focal = il2cpp::read<void*>(model, focalOffset);
      const float distance = il2cpp::read<float>(model, distanceOffset);
      const float focalTarget = il2cpp::read<float>(focal, focalTargetOffset);
      stageOriginal(camera, vcam, stageId, state, dt, info);
      auto pitchYaw = reinterpret_cast<Vector2 (*)(void*, void*)>(getPitchYaw.address);
      const float pitch = pitchYaw(model, getPitchYaw.info).x;
      void* range = il2cpp::read<void*>(model, rangeOffset);
      // Outside stock pitch, floor clearance shortens the radius and updates the zoom target.
      // Keep the collision-corrected frame, but start the next frame at the player's requested zoom.
      constexpr float tolerance = 0.001f;
      if (range && (pitch < il2cpp::read<float>(range, minOffset) - tolerance ||
                    pitch > il2cpp::read<float>(range, maxOffset) + tolerance)) {
        il2cpp::write(model, distanceOffset, distance);
        il2cpp::write(focal, focalTargetOffset, focalTarget);
      } else if (!wideOrbit) {
        forgetModel();
      }
    }

    void rotate(void* camera, Vector2 delta, void* info) {
      void* range = nullptr;
      if (wideOrbit && camera == orbitCamera(il2cpp::retained(room))) {
        void* model = il2cpp::read<void*>(camera, modelOffset);
        range = il2cpp::read<void*>(model, rangeOffset);
        if (range && model != il2cpp::retained(rotatedModel)) {
          il2cpp::release(rotatedModel);
          rotatedModel = il2cpp::retainWeak(model);
        }
      }
      if (!range || !rotatedModel) {
        rotateOriginal(camera, delta, info);
        return;
      }
      // Only the drag reads these limits. Leave the camera's collision, reset and zoom rules intact.
      const float min = il2cpp::read<float>(range, minOffset), max = il2cpp::read<float>(range, maxOffset);
      il2cpp::write(range, minOffset, -85.f);
      il2cpp::write(range, maxOffset, 85.f);
      rotateOriginal(camera, delta, info);
      il2cpp::write(range, minOffset, min);
      il2cpp::write(range, maxOffset, max);
    }

    void setActiveDof(void* owner, bool active, void* info) {
      // The shop fitting preview shares the generic method body, with a different presenter.
      if (il2cpp::objectClass(owner) == roomClass) {
        void* previous = il2cpp::retained(room);
        if (active && previous != owner) {
          clampPitch();
          forgetModel();
          if (suppressDof && unity::alive(previous)) setDofOriginal(previous, true, setDof.info);
          il2cpp::release(room);
          room = il2cpp::retainWeak(owner);
        } else if (!active && previous == owner) {
          clampPitch();
          forgetModel();
          il2cpp::release(room);
          room = 0;
        }
        if (active && room) active = !suppressDof;
      }
      setDofOriginal(owner, active, info);
    }
  }

  void settingsChanged(const Settings& s) {
    const bool wide = s.enabled && s.dressingRoomWideOrbit;
    if (wideOrbit && !wide) clampPitch();
    wideOrbit = wide;

    const bool suppress = s.enabled && s.dressingRoomDisableDof;
    if (suppress != suppressDof) {
      suppressDof = suppress;
      // A retained owner means the game last requested DoF on. Its close request releases it.
      if (void* owner = il2cpp::retained(room); unity::alive(owner)) setDofOriginal(owner, !suppress, setDof.info);
    }
  }

  void install() {
    if (!il2cpp::supportsWeakHandles()) {
      il2cpp::report("camera.dressingRoom", "Hook unavailable on this game build");
      return;
    }
    roomClass = il2cpp::klass(game, ns, "CostumeEnvironmentPresenter");
    setDof = il2cpp::methodOn(roomClass, "SetActiveDof", 1);
    if (il2cpp::parameterTypeName(setDof, 0) != "System.Boolean") setDof = {};
    if (!il2cpp::hook(setDof, reinterpret_cast<void*>(setActiveDof), reinterpret_cast<void**>(&setDofOriginal), "camera.dressingRoom")) return;

    auto* controller = il2cpp::klass(game, ns, "CharacterOrbitController");
    auto* camera = il2cpp::klass(game, ns, "CharacterOrbitCinemachine");
    auto* model = il2cpp::klass(game, ns, "CharacterOrbitCinemachineModel");
    auto* range = il2cpp::returnClass(il2cpp::method(game, ns, "CharacterOrbitCinemachineModel", "get_RotateXRange", 0));
    controllerOffset = il2cpp::fieldOffset(roomClass, "_orbitController");
    cameraOffset = il2cpp::fieldOffset(controller, "_orbitCinemachine");
    modelOffset = il2cpp::fieldOffset(camera, "_model");
    rangeOffset = il2cpp::fieldOffset(model, "<RotateXRange>k__BackingField");
    minOffset = il2cpp::fieldOffset(range, "_minValue");
    maxOffset = il2cpp::fieldOffset(range, "_maxValue");
    distanceOffset = il2cpp::fieldOffset(model, "_currentDistance");
    focalOffset = il2cpp::fieldOffset(model, "<FocalLength>k__BackingField");
    auto* focal = il2cpp::returnClass(il2cpp::method(game, ns, "CharacterOrbitCinemachineModel", "get_FocalLength", 0));
    focalTargetOffset = il2cpp::fieldOffset(focal, "finalData");
    getPitchYaw = il2cpp::method(game, ns, "CharacterOrbitCinemachineModel", "get_Rotate", 0);
    addRotate = il2cpp::method(game, ns, "CharacterOrbitCinemachineModel", "AddRotate", 1, {"UnityEngine.Vector2"});
    if (!addRotate || !getPitchYaw || controllerOffset < 0 || cameraOffset < 0 || modelOffset < 0 ||
        rangeOffset < 0 || minOffset < 0 || maxOffset < 0 || distanceOffset < 0 || focalOffset < 0 || focalTargetOffset < 0) {
      il2cpp::report("camera.dressingOrbit", "Hook unavailable on this game build");
      return;
    }
    const auto pipeline = il2cpp::method(game, ns, "CharacterOrbitCinemachine", "PostPipelineStageCallback", 4,
        {"Cinemachine.CinemachineVirtualCameraBase", "Cinemachine.CinemachineCore.Stage", "Cinemachine.CameraState&", "System.Single"});
    if (!il2cpp::hook(pipeline, reinterpret_cast<void*>(stage), reinterpret_cast<void**>(&stageOriginal), "camera.dressingZoom")) return;
    const auto rotation = il2cpp::method(game, ns, "CharacterOrbitCinemachine", "Rotation", 1, {"UnityEngine.Vector2"});
    il2cpp::hook(rotation, reinterpret_cast<void*>(rotate), reinterpret_cast<void**>(&rotateOriginal), "camera.dressingOrbit");
  }
}
