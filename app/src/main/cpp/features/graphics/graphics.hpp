#pragma once
#include <memory>

namespace solis {
  struct Settings;
  namespace graphics {
    void install();
    void update(void* manager, const std::shared_ptr<const Settings>& settings);
  }
}
