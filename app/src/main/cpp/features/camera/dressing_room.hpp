#pragma once

namespace solis {
  struct Settings;
  namespace dressing_room {
    void install();
    void settingsChanged(const Settings& settings);
  }
}
