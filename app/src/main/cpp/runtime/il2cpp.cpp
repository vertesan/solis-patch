#include "il2cpp.hpp"
#include "settings.hpp"
#include "UnityResolve.hpp/UnityResolve.hpp"
#include "main.hpp"
#include "xdl.h"
#include "shadowhook.h"
#include "vendor/nlohmann/json.hpp"
#include <atomic>
#include <mutex>
#include <map>
#include <cstring>
#include <codecvt>
#include <locale>

namespace solis::il2cpp {
  namespace {
    void* library;
    void* (*classMethods)(void*, void**);
    const char* (*methodName)(void*);
    uint32_t (*paramCount)(void*);
    void* (*paramType)(void*, uint32_t);
    void* (*returnType)(void*);
    void* (*classFromType)(void*);
    char* (*typeName)(void*);
    void (*freeMemory)(void*);
    void* (*classField)(void*, const char*);
    size_t (*fieldGetOffset)(void*);
    void* (*runtimeInvoke)(void*, void*, void**, void**);
    void* (*objectUnbox)(void*);
    void* (*objectNew)(void*);
    void* (*stringNew)(const char*);
    int32_t (*stringLength)(void*);
    const char16_t* (*stringChars)(void*);
    void* (*getClass)(void*);
    void* (*methodClass)(void*);
    bool (*assignable)(void*, void*);
    void* (*virtualMethod)(void*, void*);
    void* (*classParent)(void*);
    void* (*classType)(void*);
    void* (*typeGetObject)(void*);
    void* (*arrayNew)(void*, size_t);
    void* (*fieldValueObject)(void*, void*);
    uint32_t (*gcNew)(void*, bool);
    uint32_t (*gcWeakNew)(void*, bool);
    void (*gcWrite)(void*, void**, void*);
    void* (*gcGet)(uint32_t);
    void (*gcFree)(uint32_t);
    std::mutex mutex;
    std::map<std::string, void*> classes;
    std::map<std::string, std::string> statuses;
    std::atomic<int64_t> statusRevision{1};
    std::map<void*, void*> installed;
    template <class T>
    bool bind(T& value, const char* name) {
      value = reinterpret_cast<T>(xdl_sym(library, name, nullptr));
      if (!value) LOGE("missing IL2CPP export: %s", name);
      return value != nullptr;
    }
    Method find(void* type, const char* name, int count, std::initializer_list<const char*> params) {
      if (!type || !classMethods) return {};
      void* iter = nullptr;
      Method result{};
      while (void* info = classMethods(type, &iter)) {
        if (std::strcmp(methodName(info), name) != 0 || paramCount(info) != static_cast<uint32_t>(count)) continue;
        bool matches   = true;
        uint32_t index = 0;
        for (auto expected : params) {
          char* actual = typeName(paramType(info, index++));
          matches      = matches && actual && std::strcmp(actual, expected) == 0;
          if (actual) freeMemory(actual);
        }
        if (!matches) continue;
        if (result.info) return {};  // Never guess between overloads.
        result = {info, *reinterpret_cast<void**>(info)};
      }
      return result;
    }
  }
  void report(const char* feature, const char* message) {
    std::lock_guard lock(mutex);
    auto [entry, inserted] = statuses.try_emplace(feature);
    if (inserted || entry->second != message) {
      entry->second = message;
      notifyStatusChanged();
    }
    LOGI("%s: %s", feature, message);
  }
  void notifyStatusChanged() {
    statusRevision.fetch_add(1);
    statusRevision.notify_one();
  }
  int64_t awaitStatusChange(int64_t previous) {
    statusRevision.wait(previous);
    return statusRevision.load();
  }
  std::string statusJson() {
    std::lock_guard lock(mutex);
    return nlohmann::json(statuses).dump();
  }
  bool initialize(void*) {
    library = xdl_open("libil2cpp.so", XDL_DEFAULT);
    if (!library) {
      report("runtime", "IL2CPP library unavailable");
      return false;
    }
    bool ok = true;
#define B(v, n) ok = bind(v, "il2cpp_" n) && ok
    B(classMethods, "class_get_methods");
    B(methodName, "method_get_name");
    B(paramCount, "method_get_param_count");
    B(paramType, "method_get_param");
    bind(returnType, "il2cpp_method_get_return_type");
    bind(classFromType, "il2cpp_class_from_type");
    B(typeName, "type_get_name");
    B(freeMemory, "free");
    B(classField, "class_get_field_from_name");
    B(fieldGetOffset, "field_get_offset");
    B(runtimeInvoke, "runtime_invoke");
    B(objectUnbox, "object_unbox");
    B(objectNew, "object_new");
    B(stringNew, "string_new");
    B(stringLength, "string_length");
    B(stringChars, "string_chars");
    B(getClass, "object_get_class");
    // Only performer tracking requires these exports.
    bind(methodClass, "il2cpp_method_get_class");
    bind(assignable, "il2cpp_class_is_assignable_from");
    bind(virtualMethod, "il2cpp_object_get_virtual_method");
    B(classParent, "class_get_parent");
    B(classType, "class_get_type");
    B(typeGetObject, "type_get_object");
    B(arrayNew, "array_new");
    B(fieldValueObject, "field_get_value_object");
    B(gcNew, "gchandle_new");
    bind(gcWeakNew, "il2cpp_gchandle_new_weakref");
    bind(gcWrite, "il2cpp_gc_wbarrier_set_field");
    B(gcGet, "gchandle_get_target");
    B(gcFree, "gchandle_free");
#undef B
    if (!ok) {
      report("runtime", "Required IL2CPP exports missing");
      return false;
    }
    // Called after the game's original il2cpp_init, on its VM thread.
    UnityResolve::Init(library, UnityResolve::Mode::Il2Cpp, !settings()->lazyInit);
    report("runtime", "Resolving features");
    return true;
  }
  void* klass(const char* image, const char* ns, const char* name) {
    std::string key = std::string(image) + ":" + ns + ":" + name;
    {
      std::lock_guard lock(mutex);
      auto it = classes.find(key);
      if (it != classes.end()) return it->second;
    }
    auto* assembly = UnityResolve::Get(image);
    if (!assembly) return nullptr;
    auto* indexed = assembly->Get(name, ns);
    void* result = indexed ? indexed->address : nullptr;
    if (result) {
      std::lock_guard lock(mutex);
      classes[key] = result;
    }
    return result;
  }
  Method method(const char* image, const char* ns, const char* type, const char* name, int count, std::initializer_list<const char*> params) {
    auto result = find(klass(image, ns, type), name, count, params);
    if (!result) {
      std::string label = std::string(type) + "." + name;
      report(label.c_str(), "Unavailable or ambiguous on this game build");
    }
    return result;
  }
  std::string parameterTypeName(const Method& method, uint32_t index) {
    if (!method || index >= paramCount(method.info)) return {};
    char* name = typeName(paramType(method.info, index));
    if (!name) return {};
    std::string result(name);
    freeMemory(name);
    return result;
  }
  Method methodOn(void* type, const char* name, int count) {
    for (auto t = type; t; t = classParent(t)) {
      auto m = find(t, name, count, {});
      if (m) return m;
    }
    return {};
  }
  void* returnClass(const Method& method) {
    return method && returnType && classFromType ? classFromType(returnType(method.info)) : nullptr;
  }
  int fieldOffset(void* type, const char* name) {
    if (!type || !classField) return -1;
    auto f = classField(type, name);
    return f ? static_cast<int>(fieldGetOffset(f)) : -1;
  }
  Method virtualOverride(const Method& declaration, void* self) {
    if (!self || !declaration || !virtualMethod || !methodClass || !assignable) return {};
    auto* owner = methodClass(declaration.info);
    auto* actual = objectClass(self);
    if (!owner || !actual || !assignable(owner, actual)) return {};
    auto* impl = virtualMethod(self, declaration.info);
    if (!impl || impl == declaration.info) return {};
    auto* address = *static_cast<void**>(impl);
    return address != declaration.address ? Method{impl, address} : Method{};
  }
  void* tryInvoke(const Method& m, void* self, void** args, void*& exception) {
    exception = nullptr;
    if (!m.info || !runtimeInvoke) return nullptr;
    auto value = runtimeInvoke(m.info, self, args, &exception);
    return exception ? nullptr : value;
  }
  void* invoke(const Method& m, void* self, void** args) {
    void* exception = nullptr;
    auto value = tryInvoke(m, self, args, exception);
    if (exception) {
      LOGE("managed invocation failed: %s", methodName(m.info));
      return nullptr;
    }
    return value;
  }
  void* unbox(void* o) {
    return o && objectUnbox ? objectUnbox(o) : nullptr;
  }
  void* newObject(void* c) {
    return c && objectNew ? objectNew(c) : nullptr;
  }
  void* newString(const std::string& s) {
    return stringNew ? stringNew(s.c_str()) : nullptr;
  }
  std::string stringUtf8(void* s) {
    if (!s || !stringChars) return {};
    try {
      auto p = stringChars(s);
      return std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t>{}.to_bytes(p, p + stringLength(s));
    } catch (...) {
      return "[invalid UTF-16]";
    }
  }
  void* objectClass(void* o) {
    return o && getClass ? getClass(o) : nullptr;
  }
  void* typeObject(void* c) {
    return c && classType && typeGetObject ? typeGetObject(classType(c)) : nullptr;
  }
  void* newArray(void* c, size_t n) {
    return c && arrayNew ? arrayNew(c, n) : nullptr;
  }
  void* fieldObject(void* o, const char* name) {
    if (!o || !fieldValueObject) return nullptr;
    auto f = classField(objectClass(o), name);
    return f ? fieldValueObject(f, o) : nullptr;
  }
  uint32_t retain(void* o) {
    return o && gcNew ? gcNew(o, false) : 0;
  }
  uint32_t retainWeak(void* o) {
    return o && gcWeakNew ? gcWeakNew(o, false) : 0;
  }
  bool supportsWeakHandles() {
    return gcWeakNew != nullptr;
  }
  bool supportsWeakHandlesAndArrayWrites() {
    return gcWeakNew && gcWrite;
  }
  bool setArrayReference(void* array, void** slot, void* object) {
    if (!array || !slot || !gcWrite) return false;
    gcWrite(array, slot, object);
    return true;
  }
  void* retained(uint32_t h) {
    return h && gcGet ? gcGet(h) : nullptr;
  }
  void release(uint32_t h) {
    if (h && gcFree) gcFree(h);
  }
  bool hookAddress(void* address, void* replacement, void** original, const char* feature) {
    if (!address) {
      report(feature, "Hook unavailable on this game build");
      return false;
    }
    {
      std::lock_guard lock(mutex);
      if (installed.count(address)) return false;
    }
    auto stub = shadowhook_hook_func_addr(address, replacement, original);
    if (!stub) {
      report(feature, shadowhook_to_errmsg(shadowhook_get_errno()));
      return false;
    }
    {
      std::lock_guard lock(mutex);
      installed[address] = stub;
    }
    report(feature, "Hook installed");
    return true;
  }
  bool hook(const Method& m, void* replacement, void** original, const char* feature) {
    return hookAddress(m ? m.address : nullptr, replacement, original, feature);
  }
  bool hookInternalCall(const char* signature, void* replacement, void** original, const char* feature) {
    auto resolve = reinterpret_cast<void* (*)(const char*)>(xdl_sym(library, "il2cpp_resolve_icall", nullptr));
    return hookAddress(resolve ? resolve(signature) : nullptr, replacement, original, feature);
  }
}
