#include "panorama_overlay.hpp"
#include "portrait_rect.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>

namespace solis::panorama_overlay {
  namespace {
    using portrait_rect::Edit;
    using portrait_rect::Vec2;
    constexpr auto feature = "graphics.portraitLive.controls";
    struct Rect { float x, y, width, height; };
    struct Dock {
      const char* child;
      Vec2 anchor;
      Edit edit{};
    };
    // In level5 these controls have offsets authored on the landscape frame.
    // CommonPreview, the directional arrows and the virtual pads already have edge anchors.
    Dock docks[] = {{"ModeButton", {1, 0}}, {"ModeBalloon", {1, 0}}, {"SpotOrCharacter", {.5f, 0}},
                    {"OshiButtons", {.5f, 0}}, {"DollyButtons", {.5f, 0}}, {"SpotButtons", {.5f, 0}},
                    {"CharacterButtons", {.5f, 0}}, {"FocusBar", {1, 1}}, {"DOFBar", {1, 1}},
                    {"DroneUI/Buttons", {1, 1}}};
    Edit frame, menu;
    il2cpp::Method transform, parent, find, safeArea;
    bool applied = false;
    std::chrono::steady_clock::time_point nextInsetCheck{};

    void* transformOf(void* component) {
      return unity::alive(component) ? il2cpp::invoke(transform, component) : nullptr;
    }
    void* parentOf(void* child) {
      return unity::alive(child) ? il2cpp::invoke(parent, child) : nullptr;
    }
    void* childOf(void* root, const char* name) {
      if (!unity::alive(root)) return nullptr;
      void* args[]{il2cpp::newString(name)};
      return il2cpp::invoke(find, root, args);
    }
    bool fixedAnchors(const Edit& edit) {
      return edit.original.min.x == edit.original.max.x && edit.original.min.y == edit.original.max.y;
    }
    void dock(Edit& edit, Vec2 anchor) {
      // Changing the anchor on the original frame would move the control. Subtract
      // that displacement to preserve its edge margin when the frame then expands.
      const auto size = frame.original.size;
      edit.portrait.min = edit.portrait.max = anchor;
      edit.portrait.position = {edit.original.position.x + (edit.original.min.x - anchor.x) * size.x,
                                edit.original.position.y + (edit.original.min.y - anchor.y) * size.y};
    }
    bool capture(void* owner) {
      if (!transform || !parent || !find || !safeArea) return false;
      void* contentView = il2cpp::fieldObject(owner, "_contentView");
      void* endButton = il2cpp::fieldObject(contentView, "_endButton");
      void* safe = parentOf(parentOf(transformOf(endButton)));
      void* live = transformOf(il2cpp::fieldObject(owner, "_livePresenter"));
      if (!live || parentOf(safe) != live || !portrait_rect::capture(safe, frame)) return false;
      if (!fixedAnchors(frame) || !(frame.original.size.x > 0 && frame.original.size.y > 0)) return false;
      frame.resize = true;
      for (auto& control : docks) {
        if (!portrait_rect::capture(childOf(safe, control.child), control.edit) || !fixedAnchors(control.edit)) return false;
        dock(control.edit, control.anchor);
      }
      // The menu mask is a sibling of LivePresenter, not a child of SafeArea.
      if (!portrait_rect::capture(childOf(transformOf(owner), "SideMenu"), menu) || !fixedAnchors(menu)) return false;
      dock(menu, {1, 0});
      return true;
    }
  }

  void initialize() {
    transform = unity::method("Component", "get_transform", 0);
    parent = unity::method("Transform", "get_parent", 0);
    find = il2cpp::method(unity::core, "UnityEngine", "Transform", "Find", 1, {"System.String"});
    safeArea = unity::method("Screen", "get_safeArea", 0);
  }

  void restore() {
    bool ok = true;
    auto clear = [&](Edit& edit) {
      if (applied && edit.handle && !portrait_rect::apply(edit, false)) ok = false;
      portrait_rect::release(edit);
    };
    clear(frame);
    for (auto& control : docks) clear(control.edit);
    clear(menu);
    if (applied) il2cpp::report(feature, ok ? "restored game framing" : "could not fully restore game framing");
    applied = false;
  }

  void refreshInsets(int width, int height) {
    if (!frame.handle) return;
    const auto now = std::chrono::steady_clock::now();
    if (now < nextInsetCheck) return;
    nextInsetCheck = now + std::chrono::milliseconds(500);
    // Android can deliver usable insets after Unity reports the new resolution,
    // or change the insets while the surface dimensions stay the same.
    const Rect safe = unity::value<Rect>(safeArea);
    if (!std::isfinite(safe.x) || !std::isfinite(safe.y) || !(safe.width > 0 && safe.height > 0) ||
        !std::isfinite(safe.width) || !std::isfinite(safe.height)) return;
    const Vec2 min{std::clamp(safe.x / width, 0.f, 1.f), std::clamp(safe.y / height, 0.f, 1.f)};
    const Vec2 max{std::clamp((safe.x + safe.width) / width, 0.f, 1.f), std::clamp((safe.y + safe.height) / height, 0.f, 1.f)};
    if (min.x >= max.x || min.y >= max.y) return;
    if (applied && frame.portrait.min == min && frame.portrait.max == max) return;
    frame.portrait = {min, max, {}, {}};
    menu.portrait.min = menu.portrait.max = {max.x, min.y};
    applied = true;
    bool ok = portrait_rect::apply(frame, true) && portrait_rect::apply(menu, true);
    for (auto& control : docks) {
      if (ok) ok = portrait_rect::apply(control.edit, true);
    }
    if (!ok) {
      restore();
      il2cpp::report(feature, "unavailable: concert layout refresh failed");
      return;
    }
    il2cpp::report(feature, "360° controls fitted to safe area");
  }

  void apply(void* owner, int width, int height) {
    if (!frame.handle && !capture(owner)) {
      restore();
      il2cpp::report(feature, "unavailable: concert camera or layout missing");
      return;
    }
    nextInsetCheck = {};
    refreshInsets(width, height);
  }
}
