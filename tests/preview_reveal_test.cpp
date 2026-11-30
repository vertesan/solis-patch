// Exercise the preview cover lifecycle without loading a game or graphics pipeline.
#include "../app/src/main/cpp/features/live/preview_reveal.cpp"
#include <cassert>
#include <map>

namespace {
  int ui, unrelated, cameraA, cameraB;
  int currentFrame = 18, hides = 0, shows = 0, renders = 0;
  bool manual = true;
  std::map<uint32_t, void*> handles;
  uint32_t next = 0;
  int getFrameCount(void*) { return currentFrame; }
  void cover(void*, bool show, void*) { if (show) ++shows; else ++hides; }
}

namespace solis::camera {
  bool requested() { return manual; }
}

namespace solis::il2cpp {
  uint32_t retain(void* o) { handles[++next] = o; return next; }
  void release(uint32_t h) { if (h) assert(handles.erase(h) == 1); }
  void* retained(uint32_t h) { return h ? handles.at(h) : nullptr; }
  void* invoke(const Method&, void*, void** args) { static bool alive; alive = args && args[0]; return &alive; }
  void* unbox(void* o) { return o; }
  Method method(const char*,const char*,const char*,const char*,int,std::initializer_list<const char*>) { return {&ui,&ui}; }
  bool hook(const Method&, void*, void**, const char*) { std::abort(); }
  void report(const char*, const char*) {}
}

int main() {
  using namespace solis::preview_reveal;
  getFrame = {&ui, reinterpret_cast<void*>(getFrameCount)};
  coverOriginal = cover;
  endOriginal = [](RenderContext, void*, void*) { ++renders; };
  bind(&ui);
  coverHook(&unrelated, false, nullptr);
  assert(hides == 1 && !needsPose(&cameraA));
  coverHook(&ui, false, nullptr);
  coverHook(&ui, false, nullptr);
  assert(needsPose(&cameraA) && hides == 1);
  renderEndHook({}, &cameraA, nullptr); // pre-play render cannot reveal
  expectRender(&cameraA);
  renderEndHook({}, &cameraB, nullptr);
  assert(!needsPose(&cameraA) && needsPose(&cameraB) && hides == 1);
  renderEndHook({}, &cameraA, nullptr);
  assert(!needsPose(&cameraA) && hides == 2 && renders == 3);
  coverHook(&ui, false, nullptr); // only the opening handoff is delayed
  assert(!needsPose(&cameraA) && hides == 3);
  unbind();
  assert(handles.empty());

  bind(&ui); coverHook(&ui, false, nullptr); expectRender(&cameraA);
  coverHook(&ui, true, nullptr); // game's newer cover takes priority
  renderEndHook({}, &cameraA, nullptr);
  assert(shows == 1 && hides == 3 && !needsPose(&cameraA));
  unbind();
  bind(&ui); coverHook(&ui, false, nullptr);
  currentFrame += 4; tick(); assert(!needsPose(&cameraA) && hides == 4);
  unbind();
  bind(&ui); coverHook(&ui, false, nullptr); unbind();
  assert(hides == 5 && handles.empty());

  manual = false; bind(&ui); coverHook(&ui, false, nullptr);
  assert(!needsPose(&cameraA) && hides == 6); unbind();
  assert(handles.empty());
}
