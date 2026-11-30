#pragma once
#include <cstdint>
#include <vector>

namespace solis::skin_scale {
  void initialize();
  // The rig handle is owned by physics and remains valid until unbindRig.
  void bindRig(uint32_t rigHandle, const std::vector<void*>& sources);
  void unbindRig(uint32_t rigHandle);
  void setMultiplier(float value);
}
