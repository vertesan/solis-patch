#pragma once
#include "il2cpp.hpp"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace solis::unity {
  inline constexpr auto core = "UnityEngine.CoreModule.dll";
  inline il2cpp::Method method(const char* type, const char* name, int count) {
    return il2cpp::method(core, "UnityEngine", type, name, count);
  }
  template <class T>
  T value(const il2cpp::Method& m, void* self = nullptr, void** args = nullptr, T fallback = {}) {
    if (!m) return fallback;
    void* boxed = il2cpp::invoke(m, self, args);
    void* raw   = boxed ? il2cpp::unbox(boxed) : nullptr;
    T result    = fallback;
    if (raw) std::memcpy(&result, raw, sizeof(T));
    return result;
  }
  inline bool alive(void* object) {
    static const auto check = method("Object", "op_Implicit", 1);
    void* args[]            = {object};
    return object && value<bool>(check, nullptr, args);
  }
  // ARM64 IL2CPP array header; the element storage follows max_length.
  struct ArrayHeader {
    void* klass;
    void* monitor;
    void* bounds;
    uintptr_t length;
  };
  inline std::vector<void*> objects(void* type, size_t limit = 128) {
    static const auto find = il2cpp::method(core, "UnityEngine", "Object", "FindObjectsOfType", 1, {"System.Type"});
    void* reflected        = type ? il2cpp::typeObject(type) : nullptr;
    if (!find || !reflected) return {};
    void* args[] = {reflected};
    auto* array  = static_cast<ArrayHeader*>(il2cpp::invoke(find, nullptr, args));
    std::vector<void*> result;
    if (!array || array->length > 65536) return result;
    auto** data = reinterpret_cast<void**>(array + 1);
    for (size_t i = 0; i < array->length && result.size() < limit; ++i) {
      if (data[i]) result.push_back(data[i]);
    }
    return result;
  }
  struct Vec2i {
    int x;
    int y;
  };
  struct Vec3 {
    float x;
    float y;
    float z;
    bool operator==(const Vec3&) const = default;
  };
}
