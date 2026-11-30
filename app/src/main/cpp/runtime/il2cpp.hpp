#pragma once
#include <initializer_list>
#include <string>
#include <cstdint>
#include <cstddef>

namespace solis::il2cpp {
  struct Method {
    void* info    = nullptr;
    void* address = nullptr;
    explicit operator bool() const {
      return info && address;
    }
  };
  bool initialize(void* library);
  void* klass(const char* image, const char* namespaze, const char* type);
  Method method(const char* image, const char* namespaze, const char* type, const char* name, int count, std::initializer_list<const char*> parameterTypes = {});
  int fieldOffset(void* type, const char* field);
  void* invoke(const Method& method, void* instance = nullptr, void** args = nullptr);
  void* tryInvoke(const Method& method, void* instance, void** args, void*& exception);
  Method virtualOverride(const Method& declaration, void* instance);
  void* unbox(void* object);
  void* newObject(void* type);
  void* newString(const std::string& text);
  std::string stringUtf8(void* string);
  void* objectClass(void* object);
  Method methodOn(void* type, const char* name, int count);
  std::string parameterTypeName(const Method& method, uint32_t index);
  void* returnClass(const Method& method);
  void* typeObject(void* type);
  void* newArray(void* elementClass, size_t length);
  void* fieldObject(void* instance, const char* field);
  uint32_t retain(void* object);
  uint32_t retainWeak(void* object);
  bool supportsWeakHandles();
  bool supportsWeakHandlesAndArrayWrites();
  bool setArrayReference(void* array, void** slot, void* object);
  void* retained(uint32_t handle);
  void release(uint32_t handle);
  bool hookAddress(void* address, void* replacement, void** original, const char* feature);
  bool hook(const Method& method, void* replacement, void** original, const char* feature);
  bool hookInternalCall(const char* signature, void* replacement, void** original, const char* feature);
  void report(const char* feature, const char* message);
  void notifyStatusChanged();
  int64_t awaitStatusChange(int64_t previous);
  std::string statusJson();
  template <class T>
  T read(void* object, int offset, T fallback = {}) {
    return object && offset >= 0 ? *reinterpret_cast<T*>(static_cast<char*>(object) + offset) : fallback;
  }
  template <class T>
  void write(void* object, int offset, T value) {
    if (object && offset >= 0) *reinterpret_cast<T*>(static_cast<char*>(object) + offset) = value;
  }
}
