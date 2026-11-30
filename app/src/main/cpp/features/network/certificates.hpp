#pragma once
#include "shadowhook.h"

namespace solis::certificates {
  bool registerCysharpHook(shadowhook_hooked_t finished);
  void installUnityTlsHook();
}
