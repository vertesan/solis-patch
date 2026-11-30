#pragma once

namespace solis {
  struct Settings;
  namespace physics {
    void initialize();
    void settingsChanged(const Settings& settings);
  }
}
