#include "endpoint_url.hpp"
#include "endpoints.hpp"
#include "main.hpp"
#include "runtime/il2cpp.hpp"
#include "runtime/settings.hpp"
#include <mutex>
#include <new>

namespace solis::endpoints {
  namespace {
    int32_t (*setUnityUrl)(void*, void*);
    void* (*toSafeUriString)(void*, const void*);
    void* requestUrl(void* original, std::once_flag& applied, const char* transport) {
      const auto config = settings();
      if (!original || !config->enabled || config->customServerOrigin.empty()) return original;
      try {
        const auto url = replaceOrigin(il2cpp::stringUtf8(original), config->customServerOrigin);
        if (url.empty()) return original;
        void* result = il2cpp::newString(url);
        if (!result) return original;
        std::call_once(applied, [transport] { LOGD("Applied origin replacement to %s", transport); });
        return result;
      } catch (const std::bad_alloc&) {
        return original;
      }
    }

    int32_t unityUrl(void* request, void* url) {
      static std::once_flag applied;
      return setUnityUrl(request, requestUrl(url, applied, "UnityWebRequest"));
    }

    void* cysharpUrl(void* uri, const void* method) {
      static std::once_flag applied;
      return requestUrl(toSafeUriString(uri, method), applied, "Cysharp HTTP");
    }
  }

  void install() {
    // Both normal Unity requests and Octo's reflected InternalSetUrl reach this icall.
    il2cpp::hookInternalCall("UnityEngine.Networking.UnityWebRequest::SetUrl(System.String)", reinterpret_cast<void*>(unityUrl), reinterpret_cast<void**>(&setUnityUrl), "UnityWebRequest.path");
    // GrpcChannel replaces its base path with the RPC method. UnsafeSend consumes
    // this final URI immediately before handing its UTF-8 bytes to the native client.
    auto toString = il2cpp::method("Cysharp.Net.Http.YetAnotherHttpHandler.dll", "Cysharp.Net.Http", "UriHelper", "ToSafeUriString", 1, {"System.Uri"});
    il2cpp::hook(toString, reinterpret_cast<void*>(cysharpUrl), reinterpret_cast<void**>(&toSafeUriString), "Cysharp.Http.path");
  }
}
