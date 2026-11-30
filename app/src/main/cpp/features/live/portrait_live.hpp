#pragma once

namespace solis::portrait_live {
  void install();
  void tick(bool forcePortrait);
  float followFramingScale();
  // The 3D player whose preview is being displayed, including the opening and exit capture.
  // Read only on Unity's game thread. Available in either screen orientation.
  void* previewPlayer();
}
