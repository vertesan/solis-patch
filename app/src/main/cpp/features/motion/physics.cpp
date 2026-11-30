#include "physics.hpp"
#include "skin_scale.hpp"
#include "runtime/unity_access.hpp"
#include "runtime/settings.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <optional>

namespace solis::physics {
  namespace {
    constexpr auto image = "ActorSwing.Runtime.dll";
    constexpr auto ns = "ActorSwing";
    constexpr auto rigName = "ActorSwingRig";
    void* rigType{};
    void* listType{};
    std::array<int, 4> offsets{};
    int armOffset, limitOffset, useLimitOffset, leftOffset, rightOffset;
    std::array<int, 3> axisOffsets{};
    il2cpp::Method dirty, getBones, getCount, getItem, initialized, active;
    bool ready = false, seeded = false;

    struct Motion {
      std::array<float, 4> values;
      bool arm, limits;
      std::array<float, 3> factors;
      float scale;
      bool operator==(const Motion&) const = default;
    };
    std::optional<Motion> motion;

    // If the game has authored a different value since our last write, that value
    // is the new baseline. Multipliers always use the baseline, including on rebind.
    template<class T> struct Saved {
      T original{};
      std::optional<T> last;
      template<class Transform> T next(T actual, bool overrideValue, Transform transform) {
        if (!last || *last != actual) original = actual;
        if (overrideValue) last = transform(original);
        else last.reset();
        return last.value_or(original);
      }
    };
    struct Component {
      std::array<Saved<float>, 4> values;
      Saved<bool> arm;
      void apply(void* object, const Motion* m) {
        if (!unity::alive(object)) return;
        for (size_t i = 0; i < values.size(); ++i) {
          auto v = values[i].next(il2cpp::read<float>(object, offsets[i]), m != nullptr, [&](float) { return m->values[i]; });
          il2cpp::write(object, offsets[i], v);
        }
        auto v = arm.next(il2cpp::read<bool>(object, armOffset), m != nullptr, [&](bool) { return m->arm; });
        il2cpp::write(object, armOffset, v);
        il2cpp::invoke(dirty, object);
      }
    };
    struct Limit {
      Saved<int> mask;
      struct Bounds { Saved<int> low, high; };
      std::array<Bounds, 3> axes;
      void apply(void* object, const Motion* m) {
        if (!object) return;
        auto flags = mask.next(il2cpp::read<int>(object, useLimitOffset), m && !m->limits, [](int) { return 0; });
        il2cpp::write(object, useLimitOffset, flags);
        for (size_t i = 0; i < axes.size(); ++i) {
          const auto actual = il2cpp::read<unity::Vec2i>(object, axisOffsets[i]);
          auto multiply = [&](int base) { return static_cast<int>(std::lround(base * m->factors[i])); };
          unity::Vec2i v{axes[i].low.next(actual.x, m != nullptr, multiply), axes[i].high.next(actual.y, m != nullptr, multiply)};
          il2cpp::write(object, axisOffsets[i], v);
        }
      }
    };

    // Rigs may briefly share components or transforms during a model swap.
    // Capture each underlying object once and restore it when its last owner leaves.
    using Handles = std::vector<uint32_t>;
    template<class Patch> struct Targets {
      struct Entry { size_t owners{}; Patch patch{}; };
      std::map<uint32_t, Entry> entries;
      void bind(Handles& owners, void* object, const Motion& m) {
        if (!object) return;
        auto it = std::find_if(entries.begin(), entries.end(), [&](const auto& e) { return il2cpp::retained(e.first) == object; });
        if (it == entries.end()) {
          auto handle = il2cpp::retain(object);
          if (!handle) return;
          it = entries.try_emplace(handle).first;
        }
        if (std::find(owners.begin(), owners.end(), it->first) != owners.end()) return;
        owners.push_back(it->first);
        ++it->second.owners;
        it->second.patch.apply(object, &m);
      }
      void unbind(Handles& owners) {
        for (auto handle : owners) {
          auto it = entries.find(handle);
          if (--it->second.owners == 0) {
            it->second.patch.apply(il2cpp::retained(handle), nullptr);
            il2cpp::release(handle);
            entries.erase(it);
          }
        }
        owners.clear();
      }
      void update(const Motion& m) {
        for (auto& [handle, entry] : entries) entry.patch.apply(il2cpp::retained(handle), &m);
      }
    };
    Targets<Component> components;
    Targets<Limit> limits;
    struct Rig { Handles bones, limits; };
    std::map<uint32_t, Rig> rigs;

    void reportBindings() {
      // Counts are in rig-handle order; one column per tracked actor rig.
      std::string counts;
      for (const auto& [handle, rig] : rigs) {
        if (!counts.empty()) counts += ", ";
        counts += std::to_string(handle) + " → " + std::to_string(rig.bones.size());
      }
      if (counts.empty()) counts = "0";
      il2cpp::report("physics.rigs", counts.c_str());
    }
    void bind(Rig& rig, uint32_t handle) {
      void* self = il2cpp::retained(handle);
      if (!motion || !unity::alive(self)) return;
      void* list = il2cpp::invoke(getBones, self);
      if (!list) return;
      if (il2cpp::objectClass(list) != listType) {
        il2cpp::report("ActorSwingRig.breastBones", "Unavailable or ambiguous on this game build");
        return;
      }
      const int count = unity::value<int>(getCount, list);
      std::vector<void*> visualBones;
      for (int i = 0; i < count; ++i) {
        void* args[]{&i};
        void* bone = il2cpp::invoke(getItem, list, args);
        if (!unity::alive(bone)) continue;
        limits.bind(rig.limits, il2cpp::read<void*>(bone, limitOffset), *motion);
        for (int offset : {leftOffset, rightOffset}) {
          auto* t = il2cpp::read<void*>(bone, offset);
          if (unity::alive(t)) visualBones.push_back(t);
        }
        components.bind(rig.bones, bone, *motion);
      }
      skin_scale::bindRig(handle, visualBones);
    }
    void unbind(Rig& rig, uint32_t handle) {
      skin_scale::unbindRig(handle);
      limits.unbind(rig.limits);
      components.unbind(rig.bones);
    }
    auto findRig(void* self) {
      return std::find_if(rigs.begin(), rigs.end(), [self](const auto& r) { return il2cpp::retained(r.first) == self; });
    }
    void track(void* self) {
      if (!ready || findRig(self) != rigs.end()) return;
      auto handle = il2cpp::retain(self);
      if (!handle) return;
      bind(rigs[handle], handle);
      reportBindings();
    }
    void forget(void* self) {
      auto it = findRig(self);
      if (it == rigs.end()) return;
      unbind(it->second, it->first);
      il2cpp::release(it->first);
      rigs.erase(it);
      reportBindings();
    }
    void trackCurrent(void* self) {
      if (!ready) return;
      // A job can be created before the quality manager has seen the latest settings.
      settingsChanged(*settings());
      track(self);
    }

    void (*registerOriginal)(void*, void*, void*);
    bool (*initOriginal)(void*, void*, void*);
    void (*enableOriginal)(void*, void*);
    void (*disableOriginal)(void*, void*);
    void (*clearOriginal)(void*, void*);
    void (*destroyOriginal)(void*, void*);
    void registerHook(void* self, void* data, void* info) {
      forget(self);
      registerOriginal(self, data, info);
      // In the normal build path Initialize follows registration. Bind at job
      // creation, or immediately if this was a re-registration on a live job.
      if (ready && unity::value<bool>(initialized, self)) trackCurrent(self);
    }
    bool initHook(void* self, void* animator, void* info) {
      trackCurrent(self); // Includes serialized rigs; the game can now build the job with our values.
      const bool ok = initOriginal(self, animator, info);
      if (!ok) forget(self);
      return ok;
    }
    void enableHook(void* self, void* info) {
      enableOriginal(self, info);
      if (ready && unity::value<bool>(initialized, self)) trackCurrent(self);
    }
    void disableHook(void* self, void* info) { forget(self); disableOriginal(self, info); }
    void clearHook(void* self, void* info) { forget(self); clearOriginal(self, info); }
    void destroyHook(void* self, void* info) { forget(self); destroyOriginal(self, info); }
  }

  void settingsChanged(const Settings& s) {
    if (!ready) return;
    std::optional<Motion> next;
    if (s.enabled && s.motion.physicsEnabled)
      next = Motion{{s.motion.damping, s.motion.stiffness, s.motion.spring, s.motion.average}, s.motion.armCorrection, s.motion.limitEnabled,
                    {s.motion.limitX, s.motion.limitY, s.motion.limitZ}, s.motion.scaleEnabled ? s.motion.boneScale : 1.f};
    if (next == motion) return;
    auto previous = motion;
    motion = next;
    const float scale = motion ? motion->scale : 1.f;
    if (scale != (previous ? previous->scale : 1.f)) skin_scale::setMultiplier(scale);
    if (!motion) {
      for (auto& [handle, rig] : rigs) unbind(rig, handle);
    } else if (previous) {
      const bool limitsChanged = previous->limits != motion->limits || previous->factors != motion->factors;
      if (limitsChanged) limits.update(*motion);
      if (limitsChanged || previous->values != motion->values || previous->arm != motion->arm)
        components.update(*motion); // The job copies both limits and scalar fields when marked dirty.
      return;
    } else {
      for (auto& [handle, rig] : rigs) bind(rig, handle);
      if (!seeded) {
        seeded = true;
        for (void* rig : unity::objects(rigType, std::numeric_limits<size_t>::max()))
          if (unity::value<bool>(active, rig) && unity::value<bool>(initialized, rig)) track(rig);
      }
    }
    reportBindings();
  }

  void initialize() {
    auto* bone = il2cpp::klass(image, ns, "ActorSwingBreastBone");
    auto* limit = il2cpp::klass(image, ns, "LimitInfo");
    rigType = il2cpp::klass(image, ns, rigName);
    const char* fields[]{"damping", "stiffness", "spring", "average"};
    const char* axes[]{"axisX", "axisY", "axisZ"};
    for (size_t i = 0; i < offsets.size(); ++i) offsets[i] = il2cpp::fieldOffset(bone, fields[i]);
    for (size_t i = 0; i < axisOffsets.size(); ++i) axisOffsets[i] = il2cpp::fieldOffset(limit, axes[i]);
    armOffset = il2cpp::fieldOffset(bone, "useArmCorrection");
    limitOffset = il2cpp::fieldOffset(bone, "limitInfo");
    leftOffset = il2cpp::fieldOffset(bone, "leftBreast");
    rightOffset = il2cpp::fieldOffset(bone, "rightBreast");
    useLimitOffset = il2cpp::fieldOffset(limit, "useLimit");
    dirty = il2cpp::method(image, ns, "ActorSwingBreastBone", "SetDirty", 0);
    active = unity::method("Behaviour", "get_isActiveAndEnabled", 0);
    initialized = il2cpp::method(image, ns, rigName, "get_isInitialized", 0);
    getBones = il2cpp::method(image, ns, rigName, "get_breastBones", 0);
    // In 6.1.1 the enumerable getter returns RigData's concrete List<ActorSwingBreastBone>.
    listType = il2cpp::returnClass(il2cpp::method(image, ns, "ActorSwingRigData", "get_breastBones", 0));
    getCount = il2cpp::methodOn(listType, "get_Count", 0);
    getItem = il2cpp::methodOn(listType, "get_Item", 1);
    if (!rigType || !dirty || !active || !initialized || !getBones || !getCount || !getItem ||
        armOffset < 0 || limitOffset < 0 || leftOffset < 0 || rightOffset < 0 || useLimitOffset < 0 ||
        std::ranges::min(offsets) < 0 || std::ranges::min(axisOffsets) < 0) {
      il2cpp::report("physics", "unavailable: required bone fields missing");
      return;
    }
    // Install teardown first. Any partial registration remains a pass-through while ready is false.
    auto hook = [](const char* name, auto replacement, auto& original, std::initializer_list<const char*> params = {}) {
      auto method = il2cpp::method(image, ns, rigName, name, static_cast<int>(params.size()), params);
      const auto label = std::string(rigName) + "." + name;
      return il2cpp::hook(method, reinterpret_cast<void*>(replacement), reinterpret_cast<void**>(&original), label.c_str());
    };
    ready = hook("Clear", clearHook, clearOriginal) && hook("Destroy", destroyHook, destroyOriginal) &&
            hook("OnDisable", disableHook, disableOriginal) && hook("OnEnable", enableHook, enableOriginal) &&
            hook("Initialize", initHook, initOriginal, {"UnityEngine.Animator"}) &&
            hook("RegisterBones", registerHook, registerOriginal, {"ActorSwing.ActorSwingInitializeData"});
    il2cpp::report("physics", ready ? "Hook installed" : "Hook unavailable on this game build");
    il2cpp::report("physics.unsupported", "6.1.1 has no pendulum, pendulumRange or rootWeight fields");
    if (ready) skin_scale::initialize();
  }
}
