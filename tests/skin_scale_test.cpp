// Drive the renderer-scale backend with Unity-shaped arrays and real lifecycle callbacks.
#include "../app/src/main/cpp/features/motion/skin_scale.cpp"
#include <array>
#include <cassert>
#include <deque>
#include <functional>
#include <string>
#include <string_view>

namespace mock {
  using solis::unity::Vec3;
  struct GameObject;
  struct Transform {
    bool alive = true;
    GameObject* owner{};
    Transform* parent{};
    Vec3 position{};
    std::array<float, 4> rotation{0, 0, 0, 1};
    Vec3 scale{1, 1, 1};
  };
  struct GameObject {
    bool alive = false;
    Transform transform;
  };
  struct Renderer {
    bool alive = true;
    std::vector<void*> slots;
  };
  struct Part {
    bool alive = true;
    std::vector<void*> renderers;
    std::function<bool()> remap;
    std::vector<void*> skinRenderers{};
  };
  struct Array {
    solis::unity::ArrayHeader header{};
    void* items[16]{};
  };
  static_assert(offsetof(Array, items) == sizeof(solis::unity::ArrayHeader));
  std::deque<Array> arrays;
  std::deque<GameObject> children;
  std::map<uint32_t, void*> handles;
  std::map<uint32_t, void*> weakHandles;
  uint32_t nextHandle{};
  int rendererType, objectType, exception, rendererReads, rendererWrites, registeredBones, scaleWrites;
  int rejectArrayIndex = -1;
  Renderer* rejectSetterOnce{};
  bool (*gameRemap)(void*, void*, void*);
  bool (*gameRegisterBone)(void*, void*, int, void*);
  void* (*gameGetBones)(void*, void*);
  void* array(const std::vector<void*>& v) {
    Array& a = arrays.emplace_back();
    assert(v.size() <= std::size(a.items));
    a.header.length = v.size();
    std::copy(v.begin(), v.end(), a.items);
    return &a;
  }
  bool remap(void* part, void*, void*) {
    return static_cast<Part*>(part)->remap();
  }
  void* getBones(void* renderer, void*) {
    ++rendererReads;
    return array(static_cast<Renderer*>(renderer)->slots);
  }
  std::vector<void*> gameReads(Renderer& renderer) {
    auto* a = static_cast<Array*>(gameGetBones(&renderer, nullptr));
    assert(a);
    return std::vector<void*>(a->items, a->items + a->header.length);
  }
  bool registerBone(void*, void*, int, void*) {
    ++registeredBones;
    return true;
  }
  bool allDestroyed() {
    return std::ranges::all_of(children, [](const auto& go) { return !go.alive && !go.transform.alive && !go.transform.parent; });
  }
}

namespace solis::il2cpp {
  uint32_t retain(void* obj) {
    if (!obj) return 0;
    mock::handles[++mock::nextHandle] = obj;
    return mock::nextHandle;
  }
  uint32_t retainWeak(void* obj) {
    if (!obj) return 0;
    mock::weakHandles[++mock::nextHandle] = obj;
    return mock::nextHandle;
  }
  void* retained(uint32_t id) {
    if (!id) return nullptr;
    auto it = mock::handles.find(id);
    return it != mock::handles.end() ? it->second : mock::weakHandles.at(id);
  }
  void release(uint32_t id) {
    if (id) assert(mock::handles.erase(id) + mock::weakHandles.erase(id) == 1);
  }
  bool supportsWeakHandlesAndArrayWrites() {
    return true;
  }
  bool setArrayReference(void* array, void** slot, void* value) {
    auto* a    = static_cast<mock::Array*>(array);
    auto index = slot - a->items;
    assert(index >= 0 && static_cast<size_t>(index) < a->header.length);
    if (index == mock::rejectArrayIndex) return false;
    *slot = value;
    return true;
  }
  void* klass(const char*, const char*, const char* name) {
    if (std::string_view(name) == "SkinnedMeshRenderer") return &mock::rendererType;
    if (std::string_view(name) == "GameObject") return &mock::objectType;
    std::abort();
  }
  void* typeObject(void* type) {
    return type;
  }
  void* fieldObject(void* part, const char* field) {
    assert(std::string_view(field) == "skinRenderers");
    return &static_cast<mock::Part*>(part)->skinRenderers;
  }
  void* objectClass(void*) {
    static int listType;
    return &listType;
  }
  void* newObject(void* type) {
    assert(type == &mock::objectType);
    auto& go           = mock::children.emplace_back();
    go.transform.owner = &go;
    return &go;
  }
  void* newString(const std::string&) {
    static int name;
    return &name;
  }
  Method method(const char*, const char*, const char*, const char* name, int, std::initializer_list<const char*>) {
    static std::map<std::string, std::string> methods;
    auto& key = methods.try_emplace(name, name).first->second;
    return {&key, &key};
  }
  Method methodOn(void*, const char* name, int args) {
    return method(nullptr, nullptr, nullptr, name, args, {});
  }
  bool hook(const Method& m, void* replacement, void** original, const char*) {
    const auto& name = *static_cast<std::string*>(m.info);
    if (name == "UpdateSkinnedMeshRenderers") {
      mock::gameRemap = reinterpret_cast<decltype(mock::gameRemap)>(replacement);
      *original       = reinterpret_cast<void*>(mock::remap);
    } else if (name == "RegisterBone") {
      mock::gameRegisterBone = reinterpret_cast<decltype(mock::gameRegisterBone)>(replacement);
      *original              = reinterpret_cast<void*>(mock::registerBone);
    } else if (name == "get_bones") {
      mock::gameGetBones = reinterpret_cast<decltype(mock::gameGetBones)>(replacement);
      *original          = reinterpret_cast<void*>(mock::getBones);
    } else
      std::abort();
    return true;
  }
  void report(const char*, const char*) {}
  void* unbox(void* obj) {
    return obj;
  }
  void* tryInvoke(const Method& m, void* self, void** args, void*& ex) {
    ex               = nullptr;
    const auto& name = *static_cast<std::string*>(m.info);
    if (name == "op_Implicit") return args[0];  // The first member of each mock Unity object is its alive flag.
    if (name == "GetComponentsInChildren") {
      assert(args[0] == &mock::rendererType && *static_cast<bool*>(args[1]));
      return mock::array(static_cast<mock::Part*>(self)->renderers);
    }
    if (name == "get_bones") {
      return mock::gameGetBones(self, m.info);
    }
    if (name == "get_Count") {
      static int count;
      count = static_cast<int>(static_cast<std::vector<void*>*>(self)->size());
      return &count;
    }
    if (name == "get_Item") return static_cast<std::vector<void*>*>(self)->at(*static_cast<int*>(args[0]));
    if (name == "set_bones") {
      auto* renderer = static_cast<mock::Renderer*>(self);
      if (renderer == mock::rejectSetterOnce) {
        mock::rejectSetterOnce = nullptr;
        ex                     = &mock::exception;
        return nullptr;
      }
      const auto* a = static_cast<mock::Array*>(args[0]);
      renderer->slots.assign(a->items, a->items + a->header.length);
      ++mock::rendererWrites;
    } else if (name == ".ctor") {
      static_cast<mock::GameObject*>(self)->alive = true;
    } else if (name == "get_transform") {
      return &static_cast<mock::GameObject*>(self)->transform;
    } else if (name == "get_gameObject") {
      return static_cast<mock::Transform*>(self)->owner;
    } else if (name == "SetParent") {
      auto* t = static_cast<mock::Transform*>(self);
      assert(t->owner && !*static_cast<bool*>(args[1]));
      t->parent = static_cast<mock::Transform*>(args[0]);
    } else if (name == "set_localScale") {
      auto* t = static_cast<mock::Transform*>(self);
      assert(t->owner && t->alive);  // All scale writes go to helper children.
      t->scale = *static_cast<mock::Vec3*>(args[0]);
      ++mock::scaleWrites;
    } else if (name == "Destroy") {
      auto* go = static_cast<mock::GameObject*>(args[0]);
      assert(go->alive);
      go->alive = go->transform.alive = false;
    } else
      std::abort();
    return nullptr;
  }
  void* invoke(const Method& m, void* self, void** args) {
    void* ex{};
    return tryInvoke(m, self, args, ex);
  }
}

int main() {
  using namespace solis;
  using namespace solis::skin_scale;
  mock::Transform left, right, late, unrelated;
  left.scale = {2, 3, 4};
  mock::Renderer body{true, {&unrelated, &left, &left, nullptr, &right}};
  mock::Renderer outfit{true, {&left, &unrelated}};
  mock::Renderer newOutfit{true, {&unrelated}}, external{true, {&left, &late}};
  mock::Part rig{true, {&body}, {}}, other{true, {&outfit}, {}};
  auto first = il2cpp::retain(&rig), second = il2cpp::retain(&other);

  initialize();
  // This part was remapped before any rig registered, and its renderer is
  // outside every actor subtree. Later enable must still find it via the part list.
  mock::Part early{true, {}, [] { return true; }, {&external}};
  assert(mock::gameRemap(&early, nullptr, nullptr));
  bindRig(first, {&left, &left, &right});
  assert(mock::rendererReads == 0 && mock::children.empty());
  setMultiplier(1.5f);
  auto* l = static_cast<mock::Transform*>(body.slots[1]);
  auto* r = static_cast<mock::Transform*>(body.slots[4]);
  assert(l != &left && r != &right && l != r && l->parent == &left && r->parent == &right);
  assert((body.slots == std::vector<void*>{&unrelated, l, l, nullptr, r}));
  assert((l->position == unity::Vec3{}) && (l->rotation == std::array<float, 4>{0, 0, 0, 1}));
  assert((l->scale == unity::Vec3{1.5f, 1.5f, 1.5f}) && (left.scale == unity::Vec3{2, 3, 4}));
  assert(external.slots[0] == l && external.slots[1] == &late && mock::gameReads(body) == body.slots);
  assert(mock::gameRegisterBone(&rig, l, 2, nullptr) && !mock::registeredBones);
  assert(mock::gameRegisterBone(&rig, &left, 2, nullptr) && mock::registeredBones == 1);

  bindRig(second, {&left, &late});
  assert(outfit.slots[0] == l && mock::children.size() == 3);
  assert(static_cast<mock::Transform*>(external.slots[1])->parent == &late);
  const int reads = mock::rendererReads, writes = mock::rendererWrites;
  setMultiplier(.75f);
  assert((l->scale == unity::Vec3{.75f, .75f, .75f}) && r->scale == l->scale);
  const int resized = mock::scaleWrites;
  setMultiplier(.75f);
  assert(mock::rendererReads == reads && mock::rendererWrites == writes && mock::scaleWrites == resized);

  // The game reorders its slots and introduces an outfit during the remap. It
  // must see authored bones and get its new array back when overrides end.
  mock::Part rebuild{true, {&body, &outfit}, [&] {
                       assert((mock::gameReads(body) == std::vector<void*>{&unrelated, &left, &left, nullptr, &right}));
                       assert(outfit.slots[0] == l);  // A transform descendant that this part does not remap.
                       body.slots = {&right, nullptr, &unrelated};
                       return false;  // Earlier slots may already have changed before the game encounters an unknown bone.
                     }};
  rebuild.skinRenderers = {&body, &newOutfit};  // Cached outfit renderer outside the part's subtree.
  assert(!mock::gameRemap(&rebuild, nullptr, nullptr));
  assert((body.slots == std::vector<void*>{r, nullptr, &unrelated}));
  rebuild.remap = [&] {
    assert((mock::gameReads(body) == std::vector<void*>{&right, nullptr, &unrelated}));
    body.slots      = {&right, &unrelated, &left};
    newOutfit.slots = {&left, &right, &unrelated};
    return true;
  };
  assert(mock::gameRemap(&rebuild, nullptr, nullptr));
  assert((body.slots == std::vector<void*>{r, &unrelated, l}));
  assert((newOutfit.slots == std::vector<void*>{l, r, &unrelated}));
  body.slots[0]      = &unrelated;
  newOutfit.slots[1] = nullptr;
  unbindRig(first);
  assert(!r->alive && l->alive && l->parent == &left);
  assert((body.slots == std::vector<void*>{&unrelated, &unrelated, l}));
  setMultiplier(1.f);
  assert((body.slots == std::vector<void*>{&unrelated, &unrelated, &left}));
  assert((newOutfit.slots == std::vector<void*>{&left, nullptr, &unrelated}) && outfit.slots[0] == &left);
  assert(external.slots[0] == &left);
  assert(mock::allDestroyed());
  setMultiplier(1.25f);
  assert(external.slots[0] != &left && static_cast<mock::Transform*>(external.slots[0])->parent == &left);
  unbindRig(second);
  il2cpp::release(first);
  il2cpp::release(second);
  assert(mock::handles.empty());
  // Simulate collection of an older part shell. Its weak catalogue entry must
  // never be dereferenced on a later bind/enable.
  for (auto& [_, p] : mock::weakHandles)
    if (p == &early || p == &rebuild) p = nullptr;

  // Failure to populate a private copy leaves the renderer's whole array intact.
  mock::Renderer limited{true, {&left, &right}};
  mock::Part retry{true, {&limited}, {}};
  auto id = il2cpp::retain(&retry);
  setMultiplier(2);
  mock::rejectArrayIndex = 1;
  bindRig(id, {&left, &right});
  assert((limited.slots == std::vector<void*>{&left, &right}) && mock::allDestroyed());
  assert(mock::weakHandles.empty());
  mock::rejectArrayIndex = -1;
  setMultiplier(1);
  setMultiplier(2);
  auto* retained = static_cast<mock::Transform*>(limited.slots[0]);
  assert(retained->parent == &left && retained->scale.x == 2);

  // If restore fails, the renderer still points at a live neutral child. A
  // later enable must set the new factor even if it reuses that same child.
  mock::rejectSetterOnce = &limited;
  setMultiplier(1);
  assert(limited.slots[0] == retained && retained->alive && retained->scale.x == 1);
  mock::Part rejected{true, {}, [&] {
                        assert(limited.slots[0] == retained);  // Its physical renderer still carries the neutral child.
                        assert((mock::gameReads(limited) == std::vector<void*>{&left, &right}));
                        return false;
                      },
                      {&limited}};
  mock::rejectSetterOnce = &limited;
  assert(!mock::gameRemap(&rejected, nullptr, nullptr));
  setMultiplier(1.5f);
  assert(static_cast<mock::Transform*>(limited.slots[0])->scale.x == 1.5f);
  // The same recovery is needed if the last rig owner disappeared while the
  // renderer rejected its restore, then reacquires the targets at a non-unit scale.
  mock::rejectSetterOnce = &limited;
  unbindRig(id);
  retained = static_cast<mock::Transform*>(limited.slots[0]);
  assert(retained != &left && retained->alive && retained->scale.x == 1);
  bindRig(id, {&left, &right});
  assert(static_cast<mock::Transform*>(limited.slots[0])->scale.x == 1.5f);
  unbindRig(id);
  il2cpp::release(id);
  assert((limited.slots == std::vector<void*>{&left, &right}) && mock::handles.empty() && mock::allDestroyed());
}
