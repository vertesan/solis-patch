#pragma once

namespace solis {
  struct MotionSettings {
    bool physicsEnabled = false;
    float damping = .4f;
    float stiffness = 0;
    float spring = 1.3f;
    float average = .25f;
    bool armCorrection = true;
    bool scaleEnabled = false;
    float boneScale = 1.1f;
    bool limitEnabled = false;
    float limitX = 1, limitY = 1, limitZ = 1;
  };
}
