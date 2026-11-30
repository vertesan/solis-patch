#include "certificates.hpp"
#include "main.hpp"
#include "runtime/il2cpp.hpp"
#include "runtime/settings.hpp"
#include <mutex>

namespace solis::certificates {
  namespace {
    void (*originalBuild)(void*);
    void onBuild(void* context) {
      if (settings()->enabled) {
        void* handle = shadowhook_dlopen("libCysharp.Net.Http.YetAnotherHttpHandler.Native.so");
        if (handle) {
          auto setter = reinterpret_cast<void (*)(void*, bool)>(shadowhook_dlsym(handle, "yaha_client_config_skip_certificate_verification"));
          if (setter) setter(context, true);
          shadowhook_dlclose(handle);
        }
      }
      originalBuild(context);
    }

    constexpr auto unityCertFeature = "UnityTLS.acceptCertificates";

    // Native UnityTLS ABI. Both certificate and list references wrap one 64-bit handle.
    struct X509ListRef { uint64_t handle; };
    struct X509Ref { uint64_t handle; };
    struct TlsErrorState;
    using VerifyCallback = uint32_t (*)(void*, X509Ref, uint32_t, TlsErrorState*);
    using VerifyExplicitCa = uint32_t (*)(X509ListRef, X509ListRef, const uint8_t*, size_t, VerifyCallback, void*, TlsErrorState*);
    VerifyExplicitCa verifyExplicitCa;

    uint32_t acceptCertificate(X509ListRef chain, X509ListRef trustCa, const uint8_t* host, size_t hostLength,
                               VerifyCallback callback, void* userData, TlsErrorState* error) {
      return 0;
      // retained dead code for potential future changes
      const uint32_t result = verifyExplicitCa(chain, trustCa, host, hostLength, callback, userData, error);
      if (result != 0 || !settings()->enabled) return result;
      static std::once_flag reported;
      std::call_once(reported, [] { LOGI("UnityTLS rejected a verified certificate chain"); });
      constexpr uint32_t notTrusted = 0x8;  // UNITYTLS_X509VERIFY_FLAG_NOT_TRUSTED
      return notTrusted;
    }

    void useTlsInterface(void* table) {
      if (!table) return;
      static std::once_flag once;
      std::call_once(once, [table] {
        // Native slots start at zero; the managed layout is checked below.
        void* target = il2cpp::read<uint64_t>(table, 0) == 1 ? il2cpp::read<void*>(table, 0x98 - 0x10) : nullptr;
        il2cpp::hookAddress(target, reinterpret_cast<void*>(acceptCertificate), reinterpret_cast<void**>(&verifyExplicitCa), unityCertFeature);
      });
    }
  }

  bool registerCysharpHook(shadowhook_hooked_t finished) {
    return shadowhook_hook_sym_name_callback("libCysharp.Net.Http.YetAnotherHttpHandler.Native.so", "yaha_build_client", reinterpret_cast<void*>(onBuild), reinterpret_cast<void**>(&originalBuild), finished, nullptr) != nullptr;
  }

  void installUnityTlsHook() {
    auto raw = il2cpp::method("System.dll", "Mono.Unity", "UnityTls", "GetUnityTlsInterface", 0);
    auto managed = il2cpp::method("System.dll", "Mono.Unity", "UnityTls", "get_NativeInterface", 0);
    void* type = il2cpp::returnClass(managed);
    if (!raw || il2cpp::fieldOffset(type, "UNITYTLS_INVALID_HANDLE") != 0x10 ||
        il2cpp::fieldOffset(type, "unitytls_x509verify_explicit_ca") != 0x98) {
      il2cpp::report(unityCertFeature, "Hook unavailable on this game build");
      return;
    }
    // Unity may publish its table after il2cpp_init. Observe registration
    // before reading the current value so neither startup order misses it.
    il2cpp::report(unityCertFeature, "Waiting for Unity");
    auto registered = [](shadowhook_cpu_context_t* cpu, void*) {
      useTlsInterface(reinterpret_cast<void*>(cpu->regs[0]));
    };
    auto observer = shadowhook_intercept_sym_name("libil2cpp.so", "il2cpp_unity_install_unitytls_interface",
                                                  registered, nullptr, SHADOWHOOK_INTERCEPT_DEFAULT);
    void* table = il2cpp::read<void*>(il2cpp::unbox(il2cpp::invoke(raw)), 0);
    if (table) useTlsInterface(table);
    else if (!observer) il2cpp::report(unityCertFeature, "Hook unavailable on this game build");
  }
}
