#pragma once

namespace solis::preview_reveal {
  void install();
  void bind(void* commonUi);
  void unbind();
  bool needsPose(void* camera);
  void expectRender(void* camera);
  void tick();
}
