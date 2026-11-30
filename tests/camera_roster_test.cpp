// Host regression for the 6.1.1 photography-live null roster. Exercise the
// actual camera hook with a small IL2CPP test double, without loading Unity.
#include "../app/src/main/cpp/features/camera/camera.cpp"
#include <cassert>
#include <map>

namespace {
  int player, emptyArray, fullArray, tuple, actor;
  int otherPlayer, activeMethod, playingMethod;
  bool previewEnabled = true, previewPlaying = false, otherPlaying = false;
  int renderCamera, cameraTransform, outputMethod, frameMethod, deltaMethod, scalarMethod, poseMethod, setterMethod;
  int unityFrame = 21;
  solis::camera::math::Vec3 sampledBone{}, writtenPosition{};
  std::shared_ptr<const solis::Settings> configured;
  bool needsPlaybackPose = false;
  int lengthMethod, valueMethod, aliveMethod;
  int layout, transform, transformMethod, positionMethod, rotationMethod;
  solis::camera::math::Vec3 stageCenter{4, 1, 6};
  solis::camera::math::Quat stageRotation{};
  int baseGetter, concreteGetter, head, otherActor, boneCalls = 0;
  bool rigReady = false;
  int originalCalls = 0, arrayReads = 0;
  uint32_t nextId = 0;
  std::map<uint32_t, void*> roots;
}

namespace solis::il2cpp {
  // Scene rendering and hook installation must never run in the roster path.
  void* klass(const char*, const char*, const char*) { std::abort(); }
  Method method(const char*, const char*, const char*, const char*, int, std::initializer_list<const char*>) { std::abort(); }
  std::string parameterTypeName(const Method&, uint32_t) { std::abort(); }
  void* typeObject(void*) { std::abort(); }
  std::string stringUtf8(void*) { std::abort(); }
  bool hook(const Method&, void*, void**, const char*) { std::abort(); }
  void report(const char*, const char*) { std::abort(); }
  void notifyStatusChanged() {}
  uint32_t retain(void* object) { roots[++nextId] = object; return nextId; }
  void release(uint32_t id) { assert(roots.erase(id) == 1); }
  void* retained(uint32_t id) { return roots.at(id); }
  void* unbox(void* object) { return object; }
  Method virtualOverride(const Method& declaration, void* instance) {
    assert(declaration.info == &baseGetter);
    return instance == &actor ? Method{&concreteGetter, &concreteGetter} : Method{};
  }
  void* tryInvoke(const Method& getter, void* self, void** args, void*& exception) {
    assert(getter.info == &concreteGetter && self == &actor);
    ++boneCalls;
    exception = rigReady ? nullptr : &concreteGetter;
    return rigReady && *static_cast<solis::HumanBone*>(args[0]) == solis::HumanBone::Head ? &head : nullptr;
  }
  void* invoke(const Method& method, void* self, void** args) {
    if (method.info == &activeMethod) {
      static bool enabled = true;
      return self == &player ? &previewEnabled : &enabled;
    }
    if (method.info == &playingMethod) return self == &player ? &previewPlaying : &otherPlaying;
    if (method.info == &outputMethod) return &renderCamera;
    if (method.info == &frameMethod) return &unityFrame;
    if (method.info == &deltaMethod) { static float dt = 0.02f; return &dt; }
    if (method.info == &scalarMethod) { static float scalar = 1; return &scalar; }
    if (method.info == &poseMethod) { writtenPosition = *static_cast<solis::camera::math::Vec3*>(args[0]); return nullptr; }
    if (method.info == &setterMethod) return nullptr;
    if (method.info == &transformMethod) {
      if (self == &renderCamera) return &cameraTransform;
      assert(self == &layout); return &transform;
    }
    if (method.info == &positionMethod) {
      if (self == &head) return &sampledBone;
      assert(self == &transform || self == &cameraTransform); return &stageCenter;
    }
    if (method.info == &rotationMethod) { assert(self == &transform || self == &cameraTransform); return &stageRotation; }
    if (method.info == &lengthMethod) {
      assert(self == &emptyArray || self == &fullArray);
      ++arrayReads;
      static int length;
      length = self == &fullArray ? 1 : 0;
      return &length;
    }
    if (method.info == &valueMethod) {
      assert(self == &fullArray && *static_cast<int*>(args[0]) == 0);
      return &tuple;
    }
    assert(method.info == &aliveMethod && (args[0] == &actor || args[0] == &head || args[0] == &layout || args[0] == &transform ||
                                          args[0] == &player || args[0] == &otherPlayer || args[0] == &renderCamera || args[0] == &cameraTransform));
    static bool alive = true;
    return &alive;
  }
  void* fieldObject(void* obj, const char* field) {
    if (std::strcmp(field, "_actorLayout") == 0) return obj == &player ? &layout : nullptr;
    assert(obj == &tuple && std::strcmp(field, "Item2") == 0);
    return &actor;
  }
}

namespace solis {
  std::shared_ptr<const Settings> settings() { assert(configured); return configured; }
}
namespace solis::portrait_live {
  void* previewPlayer() { return &player; }
  float followFramingScale() { return 1.f; }
}
namespace solis::preview_reveal {
  bool needsPose(void*) { return needsPlaybackPose; }
  void expectRender(void* camera) { assert(camera == &renderCamera && previewPlaying); needsPlaybackPose = false; }
}

int main() {
  using namespace solis;
  using namespace solis::camera;
  state.feedback = false;
  auto saved = std::make_shared<solis::Settings>();
  saved->cameraMode = CameraMode::Follow;
  saved->orientation = Orientation::Portrait;
  saved->cameraProfiles[CameraMode::Follow].cameraFov = 43;
  saved->cameraProfiles[CameraMode::Follow].followOffsetX = 1.5f;
  saved->cameraProfiles[CameraMode::Follow].followDistance = 3;
  synchronize(saved);
  LiveSession live{};
  live.player.reset(&player);
  api.alive = {&aliveMethod, &aliveMethod};
  api.componentTransform = {&transformMethod, &transformMethod};
  api.position = {&positionMethod, &positionMethod};
  api.rotation = {&rotationMethod, &rotationMethod};
  state.baselinePosition = {1, 2, 3};
  state.baselineRotation = math::lookRotation({1, 0, 0});
  assert(initializePose(live));
  const float initialYaw = state.stageYaw;
  state.baselinePosition = {-4, 5, 6};
  state.baselineRotation = math::lookRotation({0, 0, -1});
  sessionProfiles[CameraMode::Follow].followDistance = 7;
  sessionProfiles[CameraMode::Follow].lookSpeed = 123;
  auto updated = std::make_shared<solis::Settings>(*saved);
  updated->cameraProfiles[CameraMode::Follow].cameraFov = 60;
  updated->cameraProfiles[CameraMode::Follow].followOffsetX = 0;
  ++updated->cameraProfileResets[CameraMode::Follow];
  synchronize(updated);
  assert(!state.initialized && sessionProfiles[CameraMode::Follow].cameraFov == 60 && sessionProfiles[CameraMode::Follow].followOffsetX == 0 && sessionProfiles[CameraMode::Follow].followDistance == 3 && sessionProfiles[CameraMode::Follow].lookSpeed == saved->cameraProfiles[CameraMode::Follow].lookSpeed);
  assert(initializePose(live));
  assert(state.stageYaw == initialYaw && sessionProfiles[CameraMode::Follow].orbitAzimuth == 0 && sessionProfiles[CameraMode::Follow].orbitElevation == 10);
  auto graphics = std::make_shared<solis::Settings>(*updated);
  graphics->fps = 90;
  sessionProfiles[CameraMode::Follow].cameraFov = 48;
  synchronize(graphics);
  assert(state.initialized && sessionProfiles[CameraMode::Follow].cameraFov == 48);
  sessionProfiles[CameraMode::Follow].orbitElevation = -20;
  action(CameraAction::Reset);
  consumeActions();
  assert(!state.initialized && sessionProfiles[CameraMode::Follow].cameraFov == 10 && sessionProfiles[CameraMode::Follow].followDistance == 2.4f);
  assert(sessionProfiles[CameraMode::Follow].orbitElevation == 10);
  action(CameraAction::CycleMode); consumeActions(); // Follow -> First person
  assert(state.mode == CameraMode::FirstPerson && sessionProfiles[CameraMode::FirstPerson].cameraFov == 80);
  action(CameraAction::DecreaseFov); consumeActions();
  assert(sessionProfiles[CameraMode::FirstPerson].cameraFov == 78 && sessionProfiles[CameraMode::Follow].cameraFov == 10);
  action(CameraAction::CycleMode); action(CameraAction::CycleMode); action(CameraAction::CycleMode); consumeActions();
  assert(state.mode == CameraMode::FirstPerson && sessionProfiles[CameraMode::FirstPerson].cameraFov == 78);
  sessionProfiles[CameraMode::FirstPerson].followOffsetX = -1;
  action(CameraAction::Reset); consumeActions();
  assert(sessionProfiles[CameraMode::FirstPerson].cameraFov == 80 && sessionProfiles[CameraMode::FirstPerson].followOffsetX == .06f);
  auto landscape = std::make_shared<solis::Settings>(*graphics);
  landscape->orientation = Orientation::Landscape;
  synchronize(landscape);
  assert(sessionProfiles[CameraMode::Follow].followDistance == 10);
  sessionProfiles[CameraMode::Follow].followDistance = 4;
  sessionProfiles[CameraMode::Follow].automaticDistance = false;
  synchronize(graphics);
  assert(sessionProfiles[CameraMode::Follow].followDistance == 4);
  auto cached = std::make_shared<solis::Settings>(*graphics);
  cached->perModeResetCounters = false;
  cached->cameraResetGeneration = 7;
  synchronize(cached);
  sessionProfiles[CameraMode::Follow].cameraFov = 52;
  auto connected = std::make_shared<solis::Settings>(*cached);
  connected->perModeResetCounters = true;
  synchronize(connected);
  assert(sessionProfiles[CameraMode::Follow].cameraFov == 52);
  assert(initializePose(live));
  assert(state.yaw == 0 && state.pitch == 0);
  LiveSession next{};
  state.mode = CameraMode::Free;
  assert(!initializePose(next)); // Missing stage leaves the director in control.
  state.mode = CameraMode::Follow;
  sessionProfiles[CameraMode::Follow].orbitAzimuth = 90;
  sessionProfiles[CameraMode::Follow].orbitElevation = 30;
  next.player.reset(&player); // Another live handle, same test layout.
  assert(initializePose(next));
  assert(sessionProfiles[CameraMode::Follow].orbitAzimuth == graphics->cameraProfiles[CameraMode::Follow].orbitAzimuth && sessionProfiles[CameraMode::Follow].orbitElevation == graphics->cameraProfiles[CameraMode::Follow].orbitElevation);
  next.player.reset();
  state.mode = CameraMode::Free;
  assert(initializePose(live));
  assert(std::abs(state.position.x - stageCenter.x) < .0001f && state.pitch == 0);
  assert(math::dot(math::direction(state.yaw,0), stageCenter - state.position) > 5.99f);
  live.player.reset();
  api.arrayLength = {&lengthMethod, &lengthMethod};
  api.arrayValue = {&valueMethod, &valueMethod};
  api.alive = {&aliveMethod, &aliveMethod};
  setActorsOriginal = [](void*, void*, void*) { ++originalCalls; };

  setActorsHook(&player, nullptr, nullptr);
  assert(sessions.size() == 1 && targetActor(sessions.front()) == nullptr && arrayReads == 0);
  setActorsHook(&player, &fullArray, nullptr);
  assert(sessions.size() == 1 && arrayReads == 0);
  assert(targetActor(sessions.front()) == &actor && arrayReads == 1);
  assert(performerCount() == 1);
  api.bone = {&baseGetter, &baseGetter};
  auto& target = sessions.front().target;
  using namespace std::chrono_literals;
  auto now = std::chrono::steady_clock::now();
  assert(!targetBone(target, &actor, HumanBone::Head, now) && target.threw && boneCalls == 1);
  rigReady = true;
  assert(!targetBone(target, &actor, HumanBone::Head, now + 999ms) && boneCalls == 1);
  assert(targetBone(target, &actor, HumanBone::Head, now + 1s) == &head && boneCalls == 2);
  assert(targetBone(target, &actor, HumanBone::Head, now + 2s) == &head && boneCalls == 2);
  clearBoneTargets();
  assert(!target.actor.get() && !target.transform.get() && sessions.front().actors.size() == 1);
  assert(targetBone(target, &actor, HumanBone::Head, now + 2s) == &head && boneCalls == 3);
  assert(!targetBone(target, &actor, HumanBone::Neck, now + 2s) && !target.threw && boneCalls == 4);
  assert(!targetBone(target, &otherActor, HumanBone::Head, now + 2s) && boneCalls == 4);
  setActorsHook(&player, nullptr, nullptr);
  assert(targetActor(sessions.front()) == &actor && arrayReads == 1);
  setActorsHook(&player, &emptyArray, nullptr);
  assert(targetActor(sessions.front()) == nullptr && arrayReads == 2);
  assert(performerCount() == 0);
  sessions.clear();
  assert(originalCalls == 4 && roots.empty());
  api.activeBehaviour = {&activeMethod, &activeMethod};
  api.playing = {&playingMethod, &playingMethod};
  setActorsHook(&player, nullptr, nullptr);
  setActorsHook(&otherPlayer, nullptr, nullptr);
  assert(!currentLive(nullptr));
  assert(currentLive(&player)->player.get() == &player);  // prepared, before Play
  previewPlaying = otherPlaying = true;
  assert(currentLive(&player)->player.get() == &player);  // preview owns the visible frame
  previewPlaying = false;
  assert(currentLive(&player)->player.get() == &player);  // exit capture, after End
  assert(currentLive(nullptr)->player.get() == &otherPlayer);  // preview released
  previewEnabled = false;
  otherPlaying = false;
  assert(!currentLive(&player));
  sessions.clear();
  assert(roots.empty());

  // Two Cinemachine callbacks, one Unity frame: the timeline animates the bone
  // between them. The opening render must get the new bone height, with no easing
  // from the loading pose and no second integration of the orbit controls.
  auto previewSettings = std::make_shared<solis::Settings>();
  previewSettings->cameraEnabled = true;
  previewSettings->cameraMode = CameraMode::Follow;
  previewSettings->cameraProfiles[CameraMode::Follow].smoothFollow = true;
  previewSettings->cameraProfiles[CameraMode::Follow].orbitElevation = 0; // Isolate bone height in this test.
  configured = previewSettings;
  api.cameraMain = api.outputCamera = {&outputMethod, &outputMethod};
  api.frame = {&frameMethod, &frameMethod};
  api.delta = {&deltaMethod, &deltaMethod};
  api.fov = api.clip = {&scalarMethod, &scalarMethod};
  api.setFov = api.setClip = {&setterMethod, &setterMethod};
  api.setPose = {&poseMethod, &poseMethod};
  previewEnabled = rigReady = true;
  previewPlaying = false;
  setActorsHook(&player, &fullArray, nullptr);
  input(0, 0, 1, 0, 0);
  sampledBone = {0, 2, 0};
  applyCamera(&renderCamera);
  assert(writtenPosition.y == 2);
  const auto distance = sessionProfiles[CameraMode::Follow].followDistance;
  previewPlaying = needsPlaybackPose = true;
  sampledBone.y = 4;
  applyCamera(&renderCamera);
  assert(writtenPosition.y == 4 && !needsPlaybackPose);
  assert(sessionProfiles[CameraMode::Follow].followDistance == distance);
  const auto openingPosition = writtenPosition;
  input(0, 0, 0, 0, 0);
  ++unityFrame;
  sampledBone = {0.4f, 4.2f, .1f};
  applyCamera(&renderCamera);
  assert(writtenPosition.x > openingPosition.x && writtenPosition.x < openingPosition.x + .4f);
  assert(writtenPosition.y > 4 && writtenPosition.y < 4.2f);
  const auto once = writtenPosition;
  applyCamera(&renderCamera);
  assert(writtenPosition.x == once.x && writtenPosition.y == once.y); // No second integration.
  ++unityFrame;
  action(CameraAction::ToggleSubmode);
  applyCamera(&renderCamera);
  assert(std::abs(writtenPosition.x - openingPosition.x - .4f) < .0001f && writtenPosition.y == 4.2f);
  restoreCamera();
  sessions.clear();
  assert(roots.empty());
}
