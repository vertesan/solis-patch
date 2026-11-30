#include "diagnostics.hpp"
#include "runtime/unity_access.hpp"
#include "runtime/settings.hpp"
#include <android/log.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace solis::diagnostics {
  namespace {
    constexpr size_t maxTextures                       = 256;
    constexpr size_t maxBytes                          = 256u * 1024 * 1024;
    constexpr int maxDimension                         = 4096;
    void (*logOriginal)(int, int, void*, void*) = nullptr;
    void (*exceptionOriginal)(void*, void*)     = nullptr;
    void (*textureOriginal)(void*, void*, void*)       = nullptr;
    il2cpp::Method textureSetter, getName, getId, getWidth, getHeight, textureCtor, encodePng;
    il2cpp::Method getActive, setActive, getTemporary, releaseTemporary, blit, readPixels, applyTexture, destroy;
    void* textureClass = nullptr;
    bool textureReady  = false;
    std::mutex bindingMutex;
    std::mutex logMutex;
    thread_local bool forwardingException = false;
    struct Binding {
      uint32_t renderer{}, original{};
    };
    std::unordered_map<void*, Binding> bindings;
    std::unordered_set<int> dumped;
    size_t writtenBytes = 0;
    bool lastDump = false;
    auto nextCleanup = std::chrono::steady_clock::time_point{};
    auto nextExport     = std::chrono::steady_clock::time_point{};

    std::string safeName(std::string name) {
      for (char& c : name)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) c = '_';
      if (name.size() > 100) name.resize(100);
      return name.empty() ? "texture" : name;
    }
    void destroyOwned(uint32_t& handle) {
      if (!handle) return;
      void* object = il2cpp::retained(handle);
      if (unity::alive(object)) {
        void* args[] = {object};
        il2cpp::invoke(destroy, nullptr, args);
      }
      il2cpp::release(handle);
      handle = 0;
    }
    void releaseBinding(Binding& b) {
      if (b.original) il2cpp::release(b.original);
      if (b.renderer) il2cpp::release(b.renderer);
    }
    void appendLog(const Settings& s, const std::string& message) {
      if (s.exportDirectory.empty()) return;
      std::lock_guard lock(logMutex);
      try {
        auto directory = std::filesystem::path(s.exportDirectory);
        std::filesystem::create_directories(directory);
        auto file = directory / "unity.log";
        std::error_code error;
        if (std::filesystem::file_size(file, error) > 4u * 1024 * 1024 && !error) {
          auto previous = directory / "unity.previous.log";
          std::filesystem::remove(previous, error);
          std::filesystem::rename(file, previous, error);
        }
        std::ofstream stream(file, std::ios::app);
        const auto time = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        stream << time << " " << message << '\n';
      } catch (const std::exception&) {
      }
    }
    enum class UnityLogType : int { Error = 0, Assert = 1, Warning = 2, Log = 3, Exception = 4 };
    enum class TextureFormat : int { RGBA32 = 4 };

    int logPriority(UnityLogType type) {
      switch (type) {
        case UnityLogType::Error:
        case UnityLogType::Assert:
        case UnityLogType::Exception: return ANDROID_LOG_ERROR;
        case UnityLogType::Warning: return ANDROID_LOG_WARN;
        case UnityLogType::Log: return ANDROID_LOG_INFO;
      }
      return ANDROID_LOG_INFO;
    }
    void logHook(int type, int options, void* message, void* context) {
      const auto s = settings();
      if (s->enabled && s->forwardLogs) {
        const int priority = logPriority(static_cast<UnityLogType>(type));
        auto text    = il2cpp::stringUtf8(message);
        if (text.size() > 8192) text.resize(8192);
        __android_log_write(priority, "SolisPatch.Unity", text.c_str());
        appendLog(*s, text);
      }
      logOriginal(type, options, message, context);
    }
    void exceptionHook(void* exception, void* context) {
      const auto s = settings();
      if (s->enabled && s->forwardLogs && exception && !forwardingException) {
        forwardingException = true;
        // Resolve the concrete exception override, preserving its message/stack where provided.
        auto toString = il2cpp::methodOn(il2cpp::objectClass(exception), "ToString", 0);
        auto text     = il2cpp::stringUtf8(il2cpp::invoke(toString, exception));
        if (text.size() > 8192) text.resize(8192);
        __android_log_write(ANDROID_LOG_ERROR, "SolisPatch.Unity", text.c_str());
        appendLog(*s, text);
        forwardingException = false;
      }
      exceptionOriginal(exception, context);
    }
    void textureHook(void* renderer, void* texture, void* info) {
      textureOriginal(renderer, texture, info);
      if (!textureReady || !renderer) return;
      std::lock_guard lock(bindingMutex);
      auto it = bindings.find(renderer);
      if (it != bindings.end()) {
        if (il2cpp::retained(it->second.original) == texture) return;
        releaseBinding(it->second);
        bindings.erase(it);
      }
      // Keep a bounded set even while disabled so enabling applies to visible UI immediately.
      if (!texture || bindings.size() >= maxTextures) return;
      bindings.emplace(renderer, Binding{il2cpp::retain(renderer), il2cpp::retain(texture)});
    }
    uint32_t createTexture(int width, int height) {
      void* texture = il2cpp::newObject(textureClass);
      if (!texture) return 0;
      uint32_t handle = il2cpp::retain(texture);
      auto format = TextureFormat::RGBA32;
      bool mipmap     = false;
      void* args[]    = {&width, &height, &format, &mipmap};
      il2cpp::invoke(textureCtor, texture, args);
      if (!unity::alive(texture)) {
        il2cpp::release(handle);
        return 0;
      }
      return handle;
    }
    std::vector<unsigned char> png(void* source, int width, int height) {
      // Always use a readable RGBA copy: compressed/non-readable source textures are supported.
      void* sizeArgs[] = {&width, &height};
      void* temporary  = il2cpp::invoke(getTemporary, nullptr, sizeArgs);
      if (!temporary) return {};
      uint32_t temporaryHandle = il2cpp::retain(temporary);
      void* previous           = il2cpp::invoke(getActive);
      uint32_t previousHandle  = previous ? il2cpp::retain(previous) : 0;
      uint32_t copyHandle      = createTexture(width, height);
      std::vector<unsigned char> result;
      if (copyHandle) {
        void* copy       = il2cpp::retained(copyHandle);
        void* blitArgs[] = {source, temporary};
        il2cpp::invoke(blit, nullptr, blitArgs);
        void* activeArgs[] = {temporary};
        il2cpp::invoke(setActive, nullptr, activeArgs);
        std::array<float, 4> rect{0, 0, static_cast<float>(width), static_cast<float>(height)};
        int zero         = 0;
        bool noMipmaps   = false;
        void* readArgs[] = {rect.data(), &zero, &zero, &noMipmaps};
        il2cpp::invoke(readPixels, copy, readArgs);
        void* applyArgs[] = {&noMipmaps, &noMipmaps};
        il2cpp::invoke(applyTexture, copy, applyArgs);
        void* encodeArgs[] = {copy};
        auto* data         = static_cast<unity::ArrayHeader*>(il2cpp::invoke(encodePng, nullptr, encodeArgs));
        if (data && data->length > 8 && data->length <= 32u * 1024 * 1024) {
          auto* bytes                     = reinterpret_cast<unsigned char*>(data + 1);
          const unsigned char signature[] = {137, 80, 78, 71, 13, 10, 26, 10};
          if (std::equal(std::begin(signature), std::end(signature), bytes)) result.assign(bytes, bytes + data->length);
        }
      }
      void* restoreArgs[] = {previousHandle ? il2cpp::retained(previousHandle) : nullptr};
      il2cpp::invoke(setActive, nullptr, restoreArgs);
      void* releaseArgs[] = {il2cpp::retained(temporaryHandle)};
      il2cpp::invoke(releaseTemporary, nullptr, releaseArgs);
      il2cpp::release(temporaryHandle);
      if (previousHandle) il2cpp::release(previousHandle);
      destroyOwned(copyHandle);
      return result;
    }
    void dump(void* texture, const Settings& s) {
      if (s.exportDirectory.empty() || dumped.size() >= maxTextures || writtenBytes >= maxBytes) return;
      int id = unity::value<int>(getId, texture);
      if (dumped.contains(id)) return;
      auto now = std::chrono::steady_clock::now();
      if (now < nextExport) return;
      nextExport = now + std::chrono::milliseconds(250);
      dumped.insert(id);
      int width  = unity::value<int>(il2cpp::methodOn(il2cpp::objectClass(texture), "get_width", 0), texture);
      int height = unity::value<int>(il2cpp::methodOn(il2cpp::objectClass(texture), "get_height", 0), texture);
      if (width <= 0 || height <= 0 || width > maxDimension || height > maxDimension) return;
      auto data = png(texture, width, height);
      if (data.empty() || data.size() > maxBytes - writtenBytes) return;
      try {
        auto directory = std::filesystem::path(s.exportDirectory) / "texture2d";
        std::filesystem::create_directories(directory);
        auto name = safeName(il2cpp::stringUtf8(il2cpp::invoke(getName, texture)));
        auto path = directory / (name + ".png");
        if (std::filesystem::exists(path)) path = directory / (name + "_" + std::to_string(id) + ".png");
        auto staging = path;
        staging += ".tmp";
        std::ofstream file(staging, std::ios::binary);
        file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
        file.flush();
        const bool good = static_cast<bool>(file);
        file.close();
        if (good) {
          std::filesystem::rename(staging, path);
          writtenBytes += data.size();
          il2cpp::report("textures.export", ("saved " + path.filename().string()).c_str());
        }
      } catch (const std::exception&) {
        il2cpp::report("textures.export", "failed to write export directory");
      }
    }
  }

  void tick() {
    if (!textureReady) return;
    const auto s = settings();
    bool exporting = s->enabled && s->dumpTextures;
    if (!exporting && !lastDump && std::chrono::steady_clock::now() < nextCleanup) return;
    nextCleanup = std::chrono::steady_clock::now() + std::chrono::seconds(1);
    std::lock_guard lock(bindingMutex);
    if (exporting && !lastDump) {
      dumped.clear();
      writtenBytes = 0;
    }
    lastDump = exporting;
    for (auto it = bindings.begin(); it != bindings.end();) {
      auto& b        = it->second;
      void* renderer = il2cpp::retained(b.renderer);
      void* source   = il2cpp::retained(b.original);
      if (!unity::alive(renderer) || !unity::alive(source)) {
        releaseBinding(b);
        it = bindings.erase(it);
        continue;
      }
      if (exporting) dump(source, *s);
      ++it;
    }
  }

  void install() {
    // In 6.1.1 LogFormat and LogException branch straight to the engine icalls.
    // These native entry points take no trailing managed MethodInfo argument.
    il2cpp::hookInternalCall("UnityEngine.DebugLogHandler::Internal_Log(UnityEngine.LogType,UnityEngine.LogOption,System.String,UnityEngine.Object)",
                             reinterpret_cast<void*>(logHook), reinterpret_cast<void**>(&logOriginal), "logs.messages");
    il2cpp::hookInternalCall("UnityEngine.DebugLogHandler::Internal_LogException(System.Exception,UnityEngine.Object)",
                             reinterpret_cast<void*>(exceptionHook), reinterpret_cast<void**>(&exceptionOriginal), "logs.exceptions");
    textureSetter    = il2cpp::method("UnityEngine.UIModule.dll", "UnityEngine", "CanvasRenderer", "SetTexture", 1, {"UnityEngine.Texture"});
    getName          = unity::method("Object", "get_name", 0);
    getId            = unity::method("Object", "GetInstanceID", 0);
    getWidth         = unity::method("Texture", "get_width", 0);
    getHeight        = unity::method("Texture", "get_height", 0);
    textureClass     = il2cpp::klass(unity::core, "UnityEngine", "Texture2D");
    textureCtor      = il2cpp::method(unity::core, "UnityEngine", "Texture2D", ".ctor", 4, {"System.Int32", "System.Int32", "UnityEngine.TextureFormat", "System.Boolean"});
    encodePng        = il2cpp::method("UnityEngine.ImageConversionModule.dll", "UnityEngine", "ImageConversion", "EncodeToPNG", 1);
    getActive        = unity::method("RenderTexture", "get_active", 0);
    setActive        = unity::method("RenderTexture", "set_active", 1);
    getTemporary     = unity::method("RenderTexture", "GetTemporary", 2);
    releaseTemporary = unity::method("RenderTexture", "ReleaseTemporary", 1);
    blit             = il2cpp::method(unity::core, "UnityEngine", "Graphics", "Blit", 2, {"UnityEngine.Texture", "UnityEngine.RenderTexture"});
    readPixels       = unity::method("Texture2D", "ReadPixels", 4);
    applyTexture     = unity::method("Texture2D", "Apply", 2);
    destroy          = unity::method("Object", "Destroy", 1);
    textureReady     = textureClass && textureCtor && encodePng && getWidth && getHeight && getTemporary && releaseTemporary && getActive && setActive && blit && readPixels && applyTexture && destroy;
    if (textureReady)
      il2cpp::hook(textureSetter, reinterpret_cast<void*>(textureHook), reinterpret_cast<void**>(&textureOriginal), "textures.canvas");
    else
      il2cpp::report("textures.canvas", "unavailable: required GPU readback methods missing");
  }
}
