// IAVis: IA Real-Time Visualization Library
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

// What attachGui() of web/iavis-canvas calls. The page and the program are on the same thread.

module;

#include <utility>

#include <emscripten.h>

#include <auxid/macros.hpp>
#include <auxid/validator.hpp>

module iavis.gui;

import auxid;
import iaghi;
import iavis;

AU_PROFILE(trusted, "JavaScript calls these functions, and knows only one Gui");

namespace iavis
{
  namespace
  {
    Gui *g_connected = nullptr;
    // For the last call of iavis_gui_take_copied_text().
    String g_copied_text;
  } // namespace

  auto Gui::connect_to_page() -> void
  {
    g_connected = this;
  }

  auto Gui::reconnect_page(const Gui *from, Gui *to) -> void
  {
    if (g_connected == from)
      g_connected = to;
  }
} // namespace iavis

using iavis::g_connected;

// Without a Gui, they do nothing.
extern "C"
{
  EMSCRIPTEN_KEEPALIVE auto iavis_gui_is_connected() -> int
  {
    return g_connected != nullptr;
  }

  EMSCRIPTEN_KEEPALIVE auto iavis_gui_move_pointer(float x, float y) -> void
  {
    if (g_connected)
      g_connected->move_pointer(x, y);
  }

  EMSCRIPTEN_KEEPALIVE auto iavis_gui_remove_pointer() -> void
  {
    if (g_connected)
      g_connected->remove_pointer();
  }

  // `button` is as of iavis::PointerButton.
  EMSCRIPTEN_KEEPALIVE auto iavis_gui_press_pointer(int button, int is_down) -> void
  {
    if (g_connected && button >= 0 && button <= 2)
      g_connected->press_pointer(static_cast<iavis::PointerButton>(button), is_down != 0);
  }

  EMSCRIPTEN_KEEPALIVE auto iavis_gui_turn_wheel(float x, float y) -> void
  {
    if (g_connected)
      g_connected->turn_wheel(x, y);
  }

  EMSCRIPTEN_KEEPALIVE auto iavis_gui_press_key(const char *code, int is_down) -> void
  {
    if (g_connected)
      g_connected->press_key(code, is_down != 0);
  }

  EMSCRIPTEN_KEEPALIVE auto iavis_gui_type_text(const char *text) -> void
  {
    if (g_connected)
      g_connected->type_text(text);
  }

  EMSCRIPTEN_KEEPALIVE auto iavis_gui_paste(const char *text) -> void
  {
    if (g_connected)
      g_connected->paste(text);
  }

  EMSCRIPTEN_KEEPALIVE auto iavis_gui_set_has_focus(int has_focus) -> void
  {
    if (g_connected)
      g_connected->set_has_focus(has_focus != 0);
  }

  EMSCRIPTEN_KEEPALIVE auto iavis_gui_set_scale(float scale) -> void
  {
    if (g_connected)
      g_connected->set_scale(scale);
  }

  EMSCRIPTEN_KEEPALIVE auto iavis_gui_uses_pointer() -> int
  {
    return g_connected && g_connected->uses_pointer();
  }

  EMSCRIPTEN_KEEPALIVE auto iavis_gui_uses_keys() -> int
  {
    return g_connected && g_connected->uses_keys();
  }

  EMSCRIPTEN_KEEPALIVE auto iavis_gui_uses_text() -> int
  {
    return g_connected && g_connected->uses_text();
  }

  // All cursors are literals, which end with a 0.
  EMSCRIPTEN_KEEPALIVE auto iavis_gui_cursor() -> const char *
  {
    return g_connected ? g_connected->cursor().data() : "default";
  }

  // Null if nothing was copied. The text is there until the next call.
  EMSCRIPTEN_KEEPALIVE auto iavis_gui_take_copied_text() -> const char *
  {
    if (!g_connected)
      return nullptr;
    auto text = g_connected->take_copied_text();
    if (!text.has_value())
      return nullptr;
    iavis::g_copied_text = std::move(*text);
    return iavis::g_copied_text.c_str();
  }
}
