// Drive the production hooks with model rebuilds and a shared transform, without loading Unity.
#include "../app/src/main/cpp/features/motion/physics.cpp"
#include <cassert>
#include <cstddef>
#include <set>
#include <string_view>

namespace mock {
  using namespace solis;
  struct Transform { bool alive = true; unity::Vec3 scale{2, 3, 4}; };
  struct Limit { int mask = 5; unity::Vec2i axes[3]{{-10, 20}, {-20, 40}, {-30, 60}}; };
  struct Bone {
    bool alive = true;
    float values[4]{.2f, .3f, .4f, .5f};
    bool arm = false;
    Limit* limit{};
    Transform *left{}, *right{};
    int dirties{};
  };
  struct Rig { bool alive = true, active = true, initialized = false; std::vector<void*> list; };
  struct { unity::ArrayHeader header{}; void* items[4]{}; } scene;
  int scanCount{}, listReads{}, visualBinds{}, multiplierWrites{};
  float multiplier = 1;
  std::map<uint32_t, std::set<void*>> visualSources;
  float dampingAtJobCreation{};
  auto configured = std::make_shared<Settings>();
  uint32_t nextHandle{};
  std::map<uint32_t, void*> handles;
  int check, find, isActive, isInitialized, getBones, getCount, getItem, dirty, type;
  il2cpp::Method method(int& id) { return {&id, &id}; }
}

namespace solis::il2cpp {
  uint32_t retain(void* obj) {
    if (!obj) return 0;
    mock::handles[++mock::nextHandle] = obj;
    return mock::nextHandle;
  }
  void* retained(uint32_t id) { return id ? mock::handles.at(id) : nullptr; }
  void release(uint32_t id) { assert(mock::handles.erase(id) == 1); }
  void* unbox(void* obj) { return obj; }
  void* objectClass(void*) { return &mock::type; }
  void* typeObject(void* type) { return type; }
  void* invoke(const Method& m, void* self, void** args) {
    if (m.info == &mock::check) return args[0]; // First field of each simulated Unity object is its alive flag.
    if (m.info == &mock::find) { ++mock::scanCount; return &mock::scene; }
    if (m.info == &mock::isActive) return &static_cast<mock::Rig*>(self)->active;
    if (m.info == &mock::isInitialized) return &static_cast<mock::Rig*>(self)->initialized;
    if (m.info == &mock::getBones) { ++mock::listReads; return &static_cast<mock::Rig*>(self)->list; }
    if (m.info == &mock::getCount) {
      static int count;
      count = static_cast<int>(static_cast<std::vector<void*>*>(self)->size());
      return &count;
    }
    if (m.info == &mock::getItem) return static_cast<std::vector<void*>*>(self)->at(*static_cast<int*>(args[0]));
    if (m.info == &mock::dirty) { ++static_cast<mock::Bone*>(self)->dirties; return nullptr; }
    std::abort();
  }
  Method method(const char*, const char*, const char*, const char* name, int, std::initializer_list<const char*>) {
    if (std::string_view(name) == "op_Implicit") return mock::method(mock::check);
    if (std::string_view(name) == "FindObjectsOfType") return mock::method(mock::find);
    return {};
  }
  void report(const char*, const char*) {}
  void* klass(const char*, const char*, const char*) { std::abort(); }
  int fieldOffset(void*, const char*) { std::abort(); }
  Method methodOn(void*, const char*, int) { std::abort(); }
  void* returnClass(const Method&) { std::abort(); }
  bool hook(const Method&, void*, void**, const char*) { std::abort(); }
}
namespace solis {
  std::shared_ptr<const Settings> settings() { return mock::configured; }
}

namespace solis::skin_scale {
  void initialize() {}
  void bindRig(uint32_t rigHandle, const std::vector<void*>& sources) {
    assert(il2cpp::retained(rigHandle));
    mock::visualSources[rigHandle] = std::set<void*>(sources.begin(), sources.end());
    ++mock::visualBinds;
  }
  void unbindRig(uint32_t rigHandle) {
    assert(il2cpp::retained(rigHandle));
    mock::visualSources.erase(rigHandle);
  }
  void setMultiplier(float multiplier) {
    mock::multiplier = multiplier;
    ++mock::multiplierWrites;
  }
}

int main() {
  using namespace solis;
  using namespace solis::physics;
  offsets = {offsetof(mock::Bone, values), offsetof(mock::Bone, values)+4, offsetof(mock::Bone, values)+8, offsetof(mock::Bone, values)+12};
  armOffset = offsetof(mock::Bone, arm);
  limitOffset = offsetof(mock::Bone, limit);
  leftOffset = offsetof(mock::Bone, left);
  rightOffset = offsetof(mock::Bone, right);
  useLimitOffset = offsetof(mock::Limit, mask);
  axisOffsets = {offsetof(mock::Limit, axes), offsetof(mock::Limit, axes)+8, offsetof(mock::Limit, axes)+16};
  dirty = mock::method(mock::dirty);
  initialized = mock::method(mock::isInitialized);
  active = mock::method(mock::isActive);
  getBones = mock::method(mock::getBones);
  getCount = mock::method(mock::getCount);
  getItem = mock::method(mock::getItem);
  rigType = listType = &mock::type;
  ready = true;
  registerOriginal = [](void* self, void* list, void*) { static_cast<mock::Rig*>(self)->list = *static_cast<std::vector<void*>*>(list); };
  initOriginal = [](void* self, void*, void*) {
    auto* rig = static_cast<mock::Rig*>(self);
    if (!rig->initialized)
      mock::dampingAtJobCreation = static_cast<mock::Bone*>(rig->list.front())->values[0];
    rig->initialized = true;
    return true;
  };
  enableOriginal = [](void* self, void*) { static_cast<mock::Rig*>(self)->active = true; };
  disableOriginal = [](void* self, void*) { static_cast<mock::Rig*>(self)->active = false; };
  clearOriginal = [](void* self, void*) { static_cast<mock::Rig*>(self)->list.clear(); };
  destroyOriginal = [](void* self, void*) { static_cast<mock::Rig*>(self)->initialized = false; };

  mock::Rig first, second, dormant;
  mock::Transform shared, replaced, replacement;
  mock::Limit oldLimit, newLimit;
  mock::Bone a, b;
  a.limit = b.limit = &oldLimit;
  a.left = &shared;
  a.right = &replaced;
  first.list = {&a};
  first.initialized = true;
  mock::scene.items[0] = &first;
  dormant.active = false;
  dormant.initialized = true;
  mock::scene.items[1] = &dormant;
  mock::scene.header.length = 2;
  auto& s = *mock::configured;
  settingsChanged(s);
  assert(mock::scanCount == 0);
  s.motion.physicsEnabled = s.motion.scaleEnabled = true;
  s.motion.boneScale = 1.5f;
  s.motion.limitEnabled = true; // Exercise an explicitly enabled model limit.
  s.motion.limitX = 2;
  settingsChanged(s);
  assert(mock::scanCount == 1 && a.values[0] == s.motion.damping && a.arm);
  assert(rigs.size() == 1 && findRig(&dormant) == rigs.end());
  auto sourcesFor = [&](mock::Rig& rig) -> const std::set<void*>& {
    return mock::visualSources.at(findRig(&rig)->first);
  };
  assert((sourcesFor(first) == std::set<void*>{&shared, &replaced}));
  assert(mock::multiplier == 1.5f && oldLimit.axes[0].x == -20);

  std::vector<void*> secondList{&b, &b}; // Repeated component and cross-rig shared targets.
  registerHook(&second, &secondList, nullptr);
  b.left = &shared; // Transform becomes available between registration and job creation.
  assert(initHook(&second, nullptr, nullptr));
  assert(mock::dampingAtJobCreation == s.motion.damping);
  assert(rigs.size() == 2 && b.dirties == 1 && sourcesFor(second) == std::set<void*>{&shared});
  const int reads = mock::listReads, writes = mock::multiplierWrites, binds = mock::visualBinds;
  s.fps = 120;
  settingsChanged(s);
  assert(mock::listReads == reads && mock::multiplierWrites == writes && mock::visualBinds == binds);
  assert(a.dirties == 1 && b.dirties == 1);
  s.motion.boneScale = 2;
  settingsChanged(s);
  assert(a.dirties == 1 && b.dirties == 1 && mock::multiplier == 2);
  assert(mock::listReads == reads && mock::visualBinds == binds && mock::multiplierWrites == writes + 1);
  s.motion.limitEnabled = false;
  settingsChanged(s);
  assert(mock::listReads == reads && mock::multiplierWrites == writes + 1 && oldLimit.mask == 0);
  s.motion.scaleEnabled = false;
  settingsChanged(s);
  assert(mock::multiplier == 1 && mock::listReads == reads && (shared.scale == unity::Vec3{2,3,4}));
  s.motion.scaleEnabled = true;
  settingsChanged(s);
  assert(mock::multiplier == 2 && mock::visualBinds == binds);

  a.right = &replacement;
  a.limit = &newLimit;
  a.values[0] = .7f; // The game authored a new baseline before rebuilding the same component.
  std::vector<void*> firstList{&a};
  const auto oldHandle = findRig(&first)->first;
  registerHook(&first, &firstList, nullptr);
  assert(mock::visualSources.size() == 2);
  if (oldHandle != findRig(&first)->first) assert(!mock::visualSources.contains(oldHandle));
  assert((sourcesFor(first) == std::set<void*>{&shared, &replacement}));
  assert(sourcesFor(second) == std::set<void*>{&shared});
  assert(a.values[0] == s.motion.damping && newLimit.mask == 0);
  // Game-authored transform scale belongs to the Animator, even when the visual multiplier changes.
  replacement.scale.y = 7;
  newLimit.axes[0].y = 25;
  s.motion.boneScale = 1.5f;
  s.motion.limitX = 3;
  settingsChanged(s);
  assert((replacement.scale == unity::Vec3{2,7,4}) && mock::multiplier == 1.5f);
  assert(newLimit.axes[0].x == -30 && newLimit.axes[0].y == 75);
  replacement.scale.z = 9;
  newLimit.axes[0].x = -5;
  disableHook(&second, nullptr);
  assert(b.values[0] == .2f && oldLimit.mask == 5 && oldLimit.axes[0].x == -10);
  assert(mock::visualSources.size() == 1 && sourcesFor(first).contains(&shared));
  enableHook(&second, nullptr);
  assert(b.values[0] == s.motion.damping && oldLimit.mask == 0);
  assert(sourcesFor(second) == std::set<void*>{&shared});
  s.enabled = false;
  settingsChanged(s);
  assert(a.values[0] == .7f && !a.arm && b.values[0] == .2f && shared.scale.x == 2);
  assert((replacement.scale == unity::Vec3{2,7,9}) && newLimit.mask == 5 && newLimit.axes[0].x == -5 && newLimit.axes[0].y == 25);
  assert(mock::visualSources.empty());
  s.enabled = true;
  settingsChanged(s);
  assert(mock::scanCount == 1 && (shared.scale == unity::Vec3{2,3,4}));
  assert(mock::multiplier == 1.5f && mock::visualSources.size() == 2);
  destroyHook(&first, nullptr);
  clearHook(&first, nullptr);
  assert(a.values[0] == .7f && sourcesFor(second) == std::set<void*>{&shared});
  clearHook(&second, nullptr);
  assert((shared.scale == unity::Vec3{2,3,4}) && mock::handles.empty() && mock::visualSources.empty());
}
