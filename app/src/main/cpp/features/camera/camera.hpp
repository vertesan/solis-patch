#pragma once
#include "runtime/options.hpp"

namespace solis::camera {
  void install();
  void input(float moveX, float moveY, float moveZ, float lookX, float lookY);
  void action(CameraAction action);
  bool active();
  bool requested(); // game thread, includes temporary input overrides
  std::optional<CameraMode> activeMode();
  int performerCount();
}
