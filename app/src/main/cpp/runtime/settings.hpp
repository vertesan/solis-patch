#pragma once
#include "options.hpp"
#include "features/motion/parameters.hpp"
#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace solis {
  struct CameraParameters {
    int targetIndex       = 0;
    HumanBone targetBone  = HumanBone::Head;
    float cameraFov       = defaultFov(CameraMode::Free);
    float moveSpeed       = 2;
    float lookSpeed       = 60;
    float followDistance  = landscapeFollowDistance;
    bool automaticDistance = true;
    float orbitAzimuth    = 0;
    float orbitElevation  = 0;
    float followHeight    = 0;
    float followOffsetX   = 0;
    float followOffsetY   = 0;
    float followOffsetZ   = 0;
    bool smoothFollow     = false;
    bool firstPersonRoll  = false;
    bool hideHead         = true;
    bool disableDof       = true;
    void resetView(CameraMode mode, Orientation orientation) {
      cameraFov = defaultFov(mode);
      followOffsetX = mode == CameraMode::FirstPerson ? .06f : 0.f;
      followOffsetY = followOffsetZ = 0;
      if (mode == CameraMode::Follow) {
        orbitAzimuth = followHeight = 0;
        orbitElevation = 10;
        followDistance = defaultFollowDistance(orientation);
        automaticDistance = true;
      }
    }
    static CameraParameters defaults(CameraMode mode, Orientation orientation) {
      CameraParameters p;
      p.resetView(mode, orientation);
      return p;
    }
  };
  struct Settings {
    bool enabled          = true;
    bool lazyInit         = true;
    std::string customServerOrigin;
    bool cameraEnabled    = false;
    bool dressingRoomWideOrbit = false;
    bool dressingRoomDisableDof = false;
    CameraMode cameraMode = CameraMode::Free;
    PerCameraMode<int64_t> cameraProfileResets{};
    bool perModeResetCounters = true;
    int64_t cameraResetGeneration = 0;
    PerCameraMode<CameraParameters> cameraProfiles = [] {
      PerCameraMode<CameraParameters> profiles;
      for (auto mode : cameraModes) profiles[mode] = CameraParameters::defaults(mode, Orientation::Original);
      return profiles;
    }();
    int fps               = 0;
    Orientation orientation = Orientation::Original;
    bool graphicsEnabled  = false;
    float renderScale     = 1;
    int qualityLevel      = 3;
    int maxBufferPixel    = 3384;
    ReflectionQuality reflectionQuality = ReflectionQuality::Full;
    LodQuality lodQuality = LodQuality::DoubleBias;
    MotionSettings motion;
    bool dumpTextures     = false;
    bool forwardLogs      = true;
    std::string exportDirectory;
  };
  std::shared_ptr<const Settings> settings();
  bool applySettings(const std::string& json);
}
