#include "skin_scale.hpp"
#include "runtime/unity_access.hpp"
#include <algorithm>
#include <map>
#include <unordered_map>
#include <unordered_set>

namespace solis::skin_scale {
  namespace {
    using Handles = std::vector<uint32_t>;
    using Array   = unity::ArrayHeader;
    void *skinnedType{}, *gameObjectType{};
    il2cpp::Method children, bones, setBones, ctor, transform, gameObject, parent, localScale, destroy;
    bool ready{};
    float multiplier = 1;

    struct Source {
      size_t owners{};
      uint32_t child{};
      float applied = 1;
    };
    std::map<uint32_t, Source> sources;    // Keys own GC handles to the animated transforms.
    std::map<uint32_t, Handles> rigBones;  // Rig handles are borrowed from the physics registry.
    std::map<uint32_t, Handles> bindings;  // Renderer handle -> sources used by its current slots.
    Handles parts;                         // Weak model-part references; a part's renderer list can extend outside the rig hierarchy.
    thread_local bool authoredPalette = false;
    struct PaletteScope {
      bool previous;
      explicit PaletteScope(bool authored)
          : previous(authoredPalette) {
        authoredPalette = authored;
      }
      ~PaletteScope() {
        authoredPalette = previous;
      }
    };
    void* (*getBonesOriginal)(void*, void*);
    void* getBonesHook(void* renderer, void* info) {
      auto* a = static_cast<Array*>(getBonesOriginal(renderer, info));
      if (!authoredPalette || !a || a->length > 65536 || bindings.empty()) return a;
      auto bound = std::find_if(bindings.begin(), bindings.end(), [renderer](const auto& b) { return il2cpp::retained(b.first) == renderer; });
      if (bound == bindings.end()) return a;
      auto** items = reinterpret_cast<void**>(a + 1);
      for (auto id : bound->second) {
        auto* child = il2cpp::retained(sources.at(id).child);
        if (!child) continue;
        for (size_t i = 0; i < a->length; ++i)
          if (items[i] == child) il2cpp::setArrayReference(a, &items[i], il2cpp::retained(id));
      }
      return a;
    }

    bool call(const il2cpp::Method& m, void* self, void** args) {
      void* exception{};
      il2cpp::tryInvoke(m, self, args, exception);
      return !exception;
    }
    void remember(Handles& ids, uint32_t id) {
      if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
    }
    template <class T>
    auto findObject(T& table, void* ptr) {
      return std::find_if(table.begin(), table.end(), [ptr](const auto& e) { return il2cpp::retained(e.first) == ptr; });
    }
    class Root {
      uint32_t id;

     public:
      explicit Root(void* p)
          : id(il2cpp::retain(p)) {}
      ~Root() {
        il2cpp::release(id);
      }
      Root(const Root&)            = delete;
      Root& operator=(const Root&) = delete;
      void* get() const {
        return il2cpp::retained(id);
      }
    };
    bool setScale(void* child, float value) {
      unity::Vec3 scale{value, value, value};
      void* args[]{&scale};
      return call(localScale, child, args);
    }
    bool updateChild(Source& source, float value) {
      if (source.applied == value) return true;
      void* child = il2cpp::retained(source.child);
      if (!unity::alive(child) || !setScale(child, value)) return false;
      source.applied = value;
      return true;
    }
    void destroyObject(void* object) {
      if (unity::alive(object)) {
        void* args[]{object};
        il2cpp::invoke(destroy, nullptr, args);
      }
    }
    void* getChild(uint32_t id, Source& source) {
      if (void* child = il2cpp::retained(source.child); unity::alive(child))
        return updateChild(source, multiplier) ? child : nullptr;
      il2cpp::release(source.child);
      source.child   = 0;
      void* original = il2cpp::retained(id);
      if (!unity::alive(original)) return nullptr;
      Root go(il2cpp::newObject(gameObjectType));
      if (!go.get()) return nullptr;
      void* name[]{il2cpp::newString("SolisPatch.VisualScale")};
      if (!call(ctor, go.get(), name) || !unity::alive(go.get())) {
        destroyObject(go.get());
        return nullptr;
      }
      void* child    = il2cpp::invoke(transform, go.get());
      bool keepWorld = false;  // New GameObject has identity local position/rotation.
      void* args[]{original, &keepWorld};
      if (unity::alive(child) && call(parent, child, args) && setScale(child, multiplier))
        source.child = il2cpp::retain(child);
      if (!source.child)
        destroyObject(go.get());
      else
        source.applied = multiplier;
      return il2cpp::retained(source.child);
    }

    // Re-read the renderer's current array. Only our child references are ever
    // restored; a replacement/null slot supplied by the game remains its own.
    void reconcile(void* renderer, bool allowBinding) {
      auto existing = findObject(bindings, renderer);
      if (existing == bindings.end() && (!allowBinding || multiplier == 1)) return;
      void* exception{};
      PaletteScope raw(false);
      Root array(il2cpp::tryInvoke(bones, renderer, nullptr, exception));
      auto* a = static_cast<Array*>(array.get());
      if (exception || !a || a->length > 65536) return;
      std::unordered_map<void*, uint32_t> lookup;
      for (auto& [id, source] : sources) {
        if (allowBinding && multiplier != 1 && source.owners) lookup.emplace(il2cpp::retained(id), id);
        if (source.child) lookup.emplace(il2cpp::retained(source.child), id);
      }
      auto** items = reinterpret_cast<void**>(a + 1);
      Handles used;
      bool changed = false;
      for (size_t i = 0; i < a->length; ++i) {
        if (!items[i]) continue;
        auto found = lookup.find(items[i]);
        if (found == lookup.end()) continue;
        const uint32_t id = found->second;
        auto& source      = sources.at(id);
        void* replacement = il2cpp::retained(id);
        if (allowBinding && multiplier != 1 && source.owners) {
          if (void* child = getChild(id, source)) {
            replacement = child;
            remember(used, id);
          }
        }
        if (replacement == items[i]) continue;
        if (!il2cpp::setArrayReference(a, &items[i], replacement)) return;
        changed = true;
      }
      uint32_t handle = existing == bindings.end() ? 0 : existing->first;
      if (!handle && !used.empty()) {
        handle = il2cpp::retain(renderer);
        if (!handle) return;
      }
      void* args[]{a};
      if (changed && !call(setBones, renderer, args)) {
        if (existing == bindings.end()) il2cpp::release(handle);
        return;
      }
      if (!used.empty())
        bindings[handle] = std::move(used);
      else if (existing != bindings.end()) {
        il2cpp::release(handle);
        bindings.erase(existing);
      }
    }
    using Visited = std::unordered_set<void*>;
    void visitRenderers(void* component, Visited& seen) {
      if (!unity::alive(component)) return;
      bool includeInactive = true;
      void* args[]{il2cpp::typeObject(skinnedType), &includeInactive};
      Root array(il2cpp::invoke(children, component, args));
      auto* a = static_cast<Array*>(array.get());
      if (!a || a->length > 65536) return;
      auto** items = reinterpret_cast<void**>(a + 1);
      for (size_t i = 0; i < a->length; ++i)
        if (unity::alive(items[i]) && seen.insert(items[i]).second) reconcile(items[i], true);
    }
    void visitPartRenderers(void* part, Visited& seen) {
      // ProcessBones has filled this list by the time the game enters its remapper.
      void* list = il2cpp::fieldObject(part, "skinRenderers");
      if (!list) return;
      void* type       = il2cpp::objectClass(list);
      const auto count = il2cpp::methodOn(type, "get_Count", 0);
      const auto item  = il2cpp::methodOn(type, "get_Item", 1);
      if (!count || !item) {
        il2cpp::report("VLActorModelParts.skinRenderers", "Unavailable or ambiguous on this game build");
        return;
      }
      const int size = unity::value<int>(count, list);
      for (int i = 0; i < size; ++i) {
        void* args[]{&i};
        void* renderer = il2cpp::invoke(item, list, args);
        if (unity::alive(renderer) && seen.insert(renderer).second) reconcile(renderer, true);
      }
    }
    void pruneParts() {
      std::erase_if(parts, [](uint32_t h) {
        if (unity::alive(il2cpp::retained(h))) return false;
        il2cpp::release(h);
        return true;
      });
    }
    void visitKnownParts(Visited& seen) {
      pruneParts();
      for (auto h : parts) visitPartRenderers(il2cpp::retained(h), seen);
    }
    void retireUnused() {
      std::erase_if(bindings, [](const auto& e) {
        if (unity::alive(il2cpp::retained(e.first))) return false;
        il2cpp::release(e.first);
        return true;
      });
      for (auto it = sources.begin(); it != sources.end();) {
        auto& [id, source] = *it;
        bool inUse         = std::any_of(bindings.begin(), bindings.end(), [&](const auto& renderer) {
          return std::find(renderer.second.begin(), renderer.second.end(), id) != renderer.second.end();
        });
        if (source.child && !inUse) {
          void* child = il2cpp::retained(source.child);
          if (unity::alive(child)) {
            // Destroy is deferred. Remove the helper from the model's bone traversal now.
            bool keepWorld = false;
            void* args[]{nullptr, &keepWorld};
            il2cpp::invoke(parent, child, args);
            destroyObject(il2cpp::invoke(gameObject, child));
          }
          il2cpp::release(source.child);
          source.child = 0;
        } else if (inUse && (!source.owners || multiplier == 1)) {
          // A failed renderer setter can be retried at the next lifecycle event.
          updateChild(source, 1);
        }
        if (!source.owners && !inUse) {
          il2cpp::release(id);
          it = sources.erase(it);
        } else
          ++it;
      }
      static std::string lastCounts;
      const auto childCount = std::count_if(sources.begin(), sources.end(), [](const auto& entry) { return entry.second.child != 0; });
      auto counts           = std::to_string(bindings.size()) + " / " + std::to_string(childCount);
      if (counts != lastCounts) {
        il2cpp::report("physics.skinBindings", counts.c_str());
        lastCounts = std::move(counts);
      }
    }
    bool (*registerBoneOriginal)(void*, void*, int, void*);
    bool registerBoneHook(void* part, void* bone, int layer, void* info) {
      // The game indexes every non-renderer transform by name during ProcessBones.
      // Our leaf children are for skinning only. True is its normal successful return.
      for (const auto& [_, s] : sources)
        if (s.child && il2cpp::retained(s.child) == bone) return true;
      return registerBoneOriginal(part, bone, layer, info);
    }
    bool (*remapOriginal)(void*, void*, void*);
    bool remapHook(void* part, void* root, void* info) {
      if (!ready) return remapOriginal(part, root, info);
      bool ok;
      {
        // Return authored identities in the game's private array copy even if a
        // previous renderer assignment failed. Its default-bone and AABB tables
        // must never receive helpers.
        PaletteScope authored(true);
        ok = remapOriginal(part, root, info);
      }
      pruneParts();
      if (std::none_of(parts.begin(), parts.end(), [part](uint32_t h) { return il2cpp::retained(h) == part; }))
        if (auto h = il2cpp::retainWeak(part)) parts.push_back(h);
      // A false result flags an unmapped slot; the game still updates the others.
      if ((!sources.empty() && multiplier != 1) || !bindings.empty()) {
        Visited seen;
        visitPartRenderers(part, seen);
      }
      retireUnused();
      return ok;
    }
  }

  void bindRig(uint32_t rig, const std::vector<void*>& bonesToScale) {
    if (!ready || bonesToScale.empty()) return;
    auto& owned = rigBones[rig];
    for (void* bone : bonesToScale) {
      if (!unity::alive(bone)) continue;
      auto it = findObject(sources, bone);
      if (it == sources.end()) {
        auto id = il2cpp::retain(bone);
        if (!id) continue;
        it = sources.try_emplace(id).first;
      }
      if (std::find(owned.begin(), owned.end(), it->first) == owned.end()) {
        owned.push_back(it->first);
        ++it->second.owners;
      }
    }
    if (multiplier != 1) {
      Visited seen;
      visitRenderers(il2cpp::retained(rig), seen);
      visitKnownParts(seen);
    }
    retireUnused();
  }
  void unbindRig(uint32_t rig) {
    auto r = rigBones.find(rig);
    if (r == rigBones.end()) return;
    for (auto id : r->second) --sources.at(id).owners;
    rigBones.erase(r);
    pruneParts();
    for (auto it = bindings.begin(); it != bindings.end();) {
      const auto& entry = *it++;
      if (std::any_of(entry.second.begin(), entry.second.end(), [](auto id) { return !sources.at(id).owners; })) {
        auto* renderer = il2cpp::retained(entry.first);
        if (unity::alive(renderer)) reconcile(renderer, true);
      }
    }
    retireUnused();
  }
  void setMultiplier(float value) {
    if (!ready || multiplier == value) return;
    const bool wasNeutral = multiplier == 1;
    multiplier            = value;
    if (value == 1) {
      for (auto it = bindings.begin(); it != bindings.end();) {
        void* renderer = il2cpp::retained((it++)->first);
        if (unity::alive(renderer)) reconcile(renderer, false);
      }
    } else if (wasNeutral) {
      Visited seen;
      for (const auto& [rig, _] : rigBones) visitRenderers(il2cpp::retained(rig), seen);
      visitKnownParts(seen);
    } else {
      for (auto& [_, s] : sources)
        if (s.owners && s.child) updateChild(s, value);
    }
    retireUnused();
  }
  void initialize() {
    skinnedType    = il2cpp::klass(unity::core, "UnityEngine", "SkinnedMeshRenderer");
    gameObjectType = il2cpp::klass(unity::core, "UnityEngine", "GameObject");
    auto resolve   = [](const char* type, const char* method, std::initializer_list<const char*> params = {}) {
      return il2cpp::method(unity::core, "UnityEngine", type, method, static_cast<int>(params.size()), params);
    };
    children   = resolve("Component", "GetComponentsInChildren", {"System.Type", "System.Boolean"});
    bones      = resolve("SkinnedMeshRenderer", "get_bones");
    setBones   = resolve("SkinnedMeshRenderer", "set_bones", {"UnityEngine.Transform[]"});
    ctor       = resolve("GameObject", ".ctor", {"System.String"});
    transform  = resolve("GameObject", "get_transform");
    gameObject = resolve("Component", "get_gameObject");
    parent     = resolve("Transform", "SetParent", {"UnityEngine.Transform", "System.Boolean"});
    localScale = resolve("Transform", "set_localScale", {"UnityEngine.Vector3"});
    destroy    = resolve("Object", "Destroy", {"UnityEngine.Object"});
    if (!skinnedType || !gameObjectType || !children || !bones || !setBones || !ctor || !transform || !gameObject ||
        !parent || !localScale || !destroy || !il2cpp::supportsWeakHandlesAndArrayWrites()) {
      il2cpp::report("physics.skinScale", "Unavailable or ambiguous on this game build");
      return;
    }
    constexpr auto assembly = "vl-unity.Runtime.dll";
    auto reg                = il2cpp::method(assembly, "VL.Core", "VLActorModelParts", "RegisterBone", 2, {"UnityEngine.Transform", "System.Int32"});
    auto remap              = il2cpp::method(assembly, "VL.Core", "VLActorModelParts", "UpdateSkinnedMeshRenderers", 1, {"UnityEngine.Transform"});
    ready                   = il2cpp::hook(bones, reinterpret_cast<void*>(getBonesHook), reinterpret_cast<void**>(&getBonesOriginal), "SkinnedMeshRenderer.get_bones") &&
            il2cpp::hook(reg, reinterpret_cast<void*>(registerBoneHook), reinterpret_cast<void**>(&registerBoneOriginal), "VLActorModelParts.RegisterBone") &&
            il2cpp::hook(remap, reinterpret_cast<void*>(remapHook), reinterpret_cast<void**>(&remapOriginal), "VLActorModelParts.UpdateSkinnedMeshRenderers");
    il2cpp::report("physics.skinScale", ready ? "Hook installed" : "Hook unavailable on this game build");
  }
}
