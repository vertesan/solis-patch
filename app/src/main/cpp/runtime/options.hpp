#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>

namespace solis {
  // These IDs are stored in settings or sent over JNI. Keep them stable across updates.
  enum class CameraMode : int { Free = 0, Follow = 1, FirstPerson = 2 };
  enum class Orientation : int { Original = 0, Portrait = 1, Landscape = 2 };
  enum class ReflectionQuality : int { Quarter = 0, Third = 1, Half = 2, Full = 3 };
  enum class LodQuality : int { QuarterBias = 0, HalfBias = 1, NormalBias = 2, OneAndHalfBias = 3, DoubleBias = 4, TripleBias = 5 };
  enum class CameraAction : int {
    Reset = 0,
    CycleMode = 1,
    NextPerformer = 2,
    PreviousPerformer = 3,
    NextBone = 4,
    PreviousBone = 5,
    ToggleSubmode = 6,
    IncreaseFov = 7,
    DecreaseFov = 8,
    ToggleCamera = 9,
    IncreaseMoveSpeed = 10,
    DecreaseMoveSpeed = 11,
    IncreaseLookSpeed = 12,
    DecreaseLookSpeed = 13,
    ResetSensitivity = 14,
    ToggleFeedback = 15
  };
  // Named subset of UnityEngine.HumanBodyBones used by the camera. The native
  // settings reader also accepts the intervening Unity IDs through UpperChest.
  enum class HumanBone : int {
    Hips = 0,
    LeftUpperLeg = 1,
    RightUpperLeg = 2,
    LeftLowerLeg = 3,
    RightLowerLeg = 4,
    LeftFoot = 5,
    RightFoot = 6,
    Spine = 7,
    Chest = 8,
    Neck = 9,
    Head = 10,
    LeftShoulder = 11,
    RightShoulder = 12,
    LeftUpperArm = 13,
    RightUpperArm = 14,
    LeftLowerArm = 15,
    RightLowerArm = 16, UpperChest = 54
  };

  template <typename Enum>
  constexpr int id(Enum value) { return static_cast<int>(value); }

  template <typename Enum>
  constexpr Enum boundedOption(int raw, Enum first, Enum last) {
    return static_cast<Enum>(std::clamp(raw, id(first), id(last)));
  }

  inline constexpr std::array cameraModes{CameraMode::Free, CameraMode::Follow, CameraMode::FirstPerson};
  static_assert([] {
    for (std::size_t i = 0; i < cameraModes.size(); ++i)
      if (id(cameraModes[i]) != static_cast<int>(i)) return false;
    return true;
  }(), "Persisted camera-profile slots follow their numeric IDs");
  constexpr const char* profileKey(CameraMode mode) {
    switch (mode) {
      case CameraMode::Free: return "free";
      case CameraMode::Follow: return "follow";
      case CameraMode::FirstPerson: return "firstPerson";
    }
    return nullptr;
  }

  template <typename T>
  struct PerCameraMode {
    std::array<T, cameraModes.size()> values{};
    constexpr T& operator[](CameraMode mode) { return values[id(mode)]; }
    constexpr const T& operator[](CameraMode mode) const { return values[id(mode)]; }
  };

  inline constexpr float portraitFollowDistance = 2.4f;
  inline constexpr float landscapeFollowDistance = 10.f;
  constexpr float defaultFollowDistance(Orientation orientation) {
    return orientation == Orientation::Portrait ? portraitFollowDistance : landscapeFollowDistance;
  }
  constexpr float defaultFov(CameraMode mode) {
    switch (mode) {
      case CameraMode::Free: return 60.f;
      case CameraMode::Follow: return 10.f;
      case CameraMode::FirstPerson: return 80.f;
    }
    return 60.f;
  }
}
