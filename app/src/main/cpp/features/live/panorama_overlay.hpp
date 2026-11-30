#pragma once

namespace solis::panorama_overlay {
  void initialize();
  void apply(void* owner, int width, int height);
  void refreshInsets(int width, int height);
  void restore();
}
