#pragma once
#include "runtime/unity_access.hpp"
#include <array>

namespace solis::portrait_rect {
  struct Vec2 {
    float x, y;
    bool operator==(const Vec2&) const = default;
  };
  struct Layout {
    Vec2 min, max, size, position;
  };
  struct Edit {
    uint32_t handle = 0;
    Layout original{}, portrait{};
    bool resize = false;
  };

  struct Property {
    const char* name;
    Vec2 Layout::*member;
    il2cpp::Method get, set;
  };
  inline void* rectClass = nullptr;
  inline std::array<Property, 4> properties{{
    {"anchorMin", &Layout::min, {}, {}}, {"anchorMax", &Layout::max, {}, {}},
    {"sizeDelta", &Layout::size, {}, {}}, {"anchoredPosition", &Layout::position, {}, {}},
  }};

  inline bool initialize() {
    rectClass = il2cpp::klass(unity::core, "UnityEngine", "RectTransform");
    bool ready = rectClass != nullptr;
    for (auto& property : properties) {
      property.get = unity::method("RectTransform", (std::string("get_") + property.name).c_str(), 0);
      property.set = il2cpp::method(unity::core, "UnityEngine", "RectTransform", (std::string("set_") + property.name).c_str(), 1, {"UnityEngine.Vector2"});
      if (!property.get || !property.set) ready = false;
    }
    return ready;
  }

  inline bool capture(void* rect, Edit& edit) {
    if (!unity::alive(rect) || il2cpp::objectClass(rect) != rectClass) return false;
    for (auto& property : properties) {
      void* boxed = il2cpp::invoke(property.get, rect);
      void* value = boxed ? il2cpp::unbox(boxed) : nullptr;
      if (!value) return false;
      std::memcpy(&(edit.original.*property.member), value, sizeof(Vec2));
    }
    edit.portrait = edit.original;
    edit.handle = il2cpp::retain(rect);
    return edit.handle != 0;
  }

  inline bool apply(Edit& edit, bool portrait) {
    void* rect = il2cpp::retained(edit.handle);
    if (!unity::alive(rect)) return !portrait;
    auto& layout = portrait ? edit.portrait : edit.original;
    bool ok = true;
    for (auto& property : properties) {
      // ContentSizeFitter and the game's animations own the size of individual controls.
      if (!edit.resize && property.member == &Layout::size) continue;
      void* args[]{&(layout.*property.member)};
      void* exception = nullptr;
      il2cpp::tryInvoke(property.set, rect, args, exception);
      if (exception) ok = false;
    }
    return ok;
  }

  inline void release(Edit& edit) {
    il2cpp::release(edit.handle);
    edit = {};
  }
}
