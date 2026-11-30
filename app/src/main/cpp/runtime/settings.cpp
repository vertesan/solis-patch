#include "settings.hpp"
#include "vendor/nlohmann/json.hpp"
#include <atomic>
#include <algorithm>
#include <cmath>

namespace solis {
  namespace {
    std::shared_ptr<const Settings> current = std::make_shared<const Settings>();
  }
  std::shared_ptr<const Settings> settings() {
    return std::atomic_load(&current);
  }
  bool applySettings(const std::string& text) {
    try {
      auto j = nlohmann::json::parse(text);
      if (!j.is_object()) return false;
      Settings s;
#define GET(n) \
  if (j.contains(#n)) s.n = j.at(#n).get<decltype(s.n)>()
      GET(enabled);
      GET(lazyInit);
      GET(customServerOrigin);
      GET(cameraEnabled);
      GET(dressingRoomWideOrbit);
      GET(dressingRoomDisableDof);
      GET(cameraResetGeneration);
      GET(fps);
      GET(graphicsEnabled);
      GET(renderScale);
      GET(qualityLevel);
      GET(maxBufferPixel);
      GET(dumpTextures);
      GET(forwardLogs);
      GET(exportDirectory);
#undef GET
      auto& m = s.motion;
      m.physicsEnabled = j.value("physicsEnabled", m.physicsEnabled);
      m.damping = j.value("damping", m.damping);
      m.stiffness = j.value("stiffness", m.stiffness);
      m.spring = j.value("spring", m.spring);
      m.average = j.value("average", m.average);
      m.armCorrection = j.value("armCorrection", m.armCorrection);
      m.scaleEnabled = j.value("scaleEnabled", m.scaleEnabled);
      m.boneScale = j.value("boneScale", m.boneScale);
      m.limitEnabled = j.value("limitEnabled", m.limitEnabled);
      m.limitX = j.value("limitX", m.limitX);
      m.limitY = j.value("limitY", m.limitY);
      m.limitZ = j.value("limitZ", m.limitZ);
      auto clamp          = [](float v, float lo, float hi, float fallback) { return std::isfinite(v) ? std::clamp(v, lo, hi) : fallback; };
      s.cameraMode = boundedOption(j.value("cameraMode", id(s.cameraMode)), CameraMode::Free, CameraMode::FirstPerson);
      s.perModeResetCounters = j.contains("cameraProfileResets");
      if (s.perModeResetCounters)
        j.at("cameraProfileResets").get_to(s.cameraProfileResets.values);
      s.fps               = std::clamp(s.fps, 0, 240);
      s.orientation = boundedOption(j.value("orientation", id(s.orientation)), Orientation::Original, Orientation::Landscape);
      const auto profiles = j.find("cameraProfiles");
      for (CameraMode mode : cameraModes) {
        const auto defaults = CameraParameters::defaults(mode, s.orientation);
        auto& p = s.cameraProfiles[mode];
        p = defaults;
        const nlohmann::json* overrides = nullptr;
        if (profiles != j.end()) {
          if (!profiles->is_object()) return false;
          auto entry = profiles->find(profileKey(mode));
          if (entry != profiles->end()) overrides = &*entry;
        } else if (mode == s.cameraMode) {
          overrides = &j;  // Older companion snapshots supply flat parameters.
        }
        if (!overrides) continue;
        if (!overrides->is_object()) return false;
#define CAMERA_PARAM(n) if (overrides->contains(#n)) overrides->at(#n).get_to(p.n)
        CAMERA_PARAM(targetIndex);
        CAMERA_PARAM(cameraFov);
        CAMERA_PARAM(moveSpeed);
        CAMERA_PARAM(lookSpeed);
        CAMERA_PARAM(followDistance);
        p.automaticDistance = !overrides->contains("followDistance");
        CAMERA_PARAM(orbitAzimuth);
        CAMERA_PARAM(orbitElevation);
        CAMERA_PARAM(followHeight);
        CAMERA_PARAM(followOffsetX);
        CAMERA_PARAM(followOffsetY);
        CAMERA_PARAM(followOffsetZ);
        CAMERA_PARAM(smoothFollow);
        CAMERA_PARAM(firstPersonRoll);
        CAMERA_PARAM(hideHead);
        CAMERA_PARAM(disableDof);
#undef CAMERA_PARAM
        p.targetIndex       = std::clamp(p.targetIndex, 0, 9);
        p.targetBone = boundedOption(overrides->value("targetBone", id(p.targetBone)), HumanBone::Hips, HumanBone::UpperChest);
        p.cameraFov         = clamp(p.cameraFov, 10, 120, defaults.cameraFov);
        p.moveSpeed         = clamp(p.moveSpeed, .05f, 20, 2);
        p.lookSpeed         = clamp(p.lookSpeed, 1, 360, 60);
        p.followDistance    = clamp(p.followDistance, .05f, 50, defaults.followDistance);
        p.orbitAzimuth      = clamp(p.orbitAzimuth, -180, 180, 0);
        p.orbitElevation    = clamp(p.orbitElevation, -85, 85, defaults.orbitElevation);
        p.followHeight      = clamp(p.followHeight, -20, 20, 0);
        p.followOffsetX     = clamp(p.followOffsetX, -20, 20, defaults.followOffsetX);
        p.followOffsetY     = clamp(p.followOffsetY, -20, 20, 0);
        p.followOffsetZ     = clamp(p.followOffsetZ, -20, 20, 0);
      }
      s.renderScale       = clamp(s.renderScale, .25f, 2, 1);
      s.qualityLevel      = std::clamp(s.qualityLevel, 0, 5);
      s.maxBufferPixel    = std::clamp(s.maxBufferPixel, 720, 7680);
      s.reflectionQuality = boundedOption(j.value("reflectionQuality", id(s.reflectionQuality)), ReflectionQuality::Quarter, ReflectionQuality::Full);
      s.lodQuality = boundedOption(j.value("lodQuality", id(s.lodQuality)), LodQuality::QuarterBias, LodQuality::TripleBias);
      const MotionSettings defaults;
      m.damping           = clamp(m.damping, 0, 1, defaults.damping);
      m.stiffness         = clamp(m.stiffness, 0, 1, defaults.stiffness);
      m.spring            = clamp(m.spring, 0, 5, defaults.spring);
      m.average           = clamp(m.average, 0, 1, defaults.average);
      m.boneScale         = clamp(m.boneScale, .5f, 2, defaults.boneScale);
      m.limitX            = clamp(m.limitX, 0, 3, defaults.limitX);
      m.limitY            = clamp(m.limitY, 0, 3, defaults.limitY);
      m.limitZ            = clamp(m.limitZ, 0, 3, defaults.limitZ);
      std::atomic_store(&current, std::make_shared<const Settings>(std::move(s)));
      return true;
    } catch (...) {
      return false;
    }
  }
}
