// IAVis: IA Real-Time Visualization Library
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

/**
 * @file gui_tests.cpp
 * @brief Draws a GUI on top of a scene without a window, uses it as a person would, and looks at the pictures.
 *
 * Needs a Vulkan driver, for which one that runs on the CPU is enough. Skipped if there is none.
 * The build for WebGL 2 draws the same pictures in a browser.
 */

#include <cstdlib>
#include <utility>

#include <imgui.h>

#include <auxid/macros.hpp>
#include <auxid/validator.hpp>

import auxid;
import auxid.test;
import iamath;
import iavis;
import iavis.gui;

using namespace au;

AU_PROFILE(trusted, "it calls Dear ImGui, and registers tests before main");

namespace
{
  constexpr u32 WIDTH = 320;
  constexpr u32 HEIGHT = 240;
  constexpr int SKIPPED = 77; // SKIP_RETURN_CODE in CMakeLists.txt

  auto make_context() -> Result<iavis::Context>
  {
    return iavis::Context::create({.app_name = "iavis gui", .has_validation = true, .width = WIDTH, .height = HEIGHT});
  }

  auto expect(bool is_right, StringView what) -> Result<void>
  {
    if (!is_right)
      return fail("{}", what);
    return {};
  }

  struct View
  {
    iavis::Context context;
    iavis::Scene scene;
    iavis::Gui gui;
    Vec<u8> pixels;

    static auto create(const iavis::GuiOptions &options = {}) -> Result<View>
    {
      auto context = AU_TRY(make_context());
      auto scene = AU_TRY(context.create_scene());
      auto gui = AU_TRY(iavis::Gui::create(context, options));
      return View{std::move(context), std::move(scene), std::move(gui), {}};
    }

    template<typename F> auto draw(F show) -> Result<void>
    {
      gui.begin(1.0f / 60.0f);
      show();
      AU_TRY_DISCARD(expect(AU_TRY(gui.draw(scene)), "nothing was drawn"));
      return {};
    }

    template<typename F> auto draw_and_read(F show) -> Result<void>
    {
      AU_TRY_DISCARD(draw(show));
      pixels.resize(static_cast<usize>(WIDTH) * HEIGHT * 4);
      return context.read_screen_into(pixels);
    }

    [[nodiscard]] auto is_color_at(u32 x, u32 y, i32 r, i32 g, i32 b, i32 tolerance = 3) const -> bool
    {
      const usize at = (static_cast<usize>(y) * WIDTH + x) * 4;
      const bool is_right = std::abs(pixels[at] - r) <= tolerance && std::abs(pixels[at + 1] - g) <= tolerance &&
                            std::abs(pixels[at + 2] - b) <= tolerance;
      if (!is_right)
        auxid::get_thread_logger().error("({}, {}) is {} {} {}, and not {} {} {}", x, y, pixels[at], pixels[at + 1],
                                         pixels[at + 2], r, g, b);
      return is_right;
    }
  };

  /// A window without anything of its own around what is in it.
  template<typename F> auto show_window(F show) -> void
  {
    ImGui::SetNextWindowPos({0.0f, 0.0f});
    ImGui::SetNextWindowSize({300.0f, 200.0f});
    ImGui::Begin("window", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
    show();
    ImGui::End();
  }

  auto test_place_and_color() -> Result<void>
  {
    auto view = AU_TRY(View::create());
    AU_TRY_DISCARD(view.draw_and_read([] {
      ImDrawList *list = ImGui::GetForegroundDrawList();
      list->AddRectFilled({40.0f, 20.0f}, {80.0f, 60.0f}, IM_COL32(200, 100, 50, 255));
      list->PushClipRect({100.0f, 100.0f}, {120.0f, 120.0f});
      list->AddRectFilled({90.0f, 90.0f}, {200.0f, 200.0f}, IM_COL32(20, 220, 120, 255));
      list->PopClipRect();
    }));
    AU_TRY_DISCARD(expect(view.is_color_at(41, 21, 200, 100, 50), "the top left has its color"));
    AU_TRY_DISCARD(expect(view.is_color_at(78, 58, 200, 100, 50), "the bottom right has its color"));
    AU_TRY_DISCARD(expect(view.is_color_at(38, 40, 0, 0, 0), "nothing is left of it"));
    AU_TRY_DISCARD(expect(view.is_color_at(60, 62, 0, 0, 0), "nothing is below it"));
    AU_TRY_DISCARD(expect(view.is_color_at(110, 110, 20, 220, 120), "what is inside of the clip is drawn"));
    AU_TRY_DISCARD(expect(view.is_color_at(98, 110, 0, 0, 0), "what is left of the clip is not"));
    return expect(view.is_color_at(110, 122, 0, 0, 0), "what is below the clip is not");
  }

  auto test_scale() -> Result<void>
  {
    auto view = AU_TRY(View::create({.scale = 2.0f}));
    AU_TRY_DISCARD(view.draw_and_read([] {
      ImDrawList *list = ImGui::GetForegroundDrawList();
      list->PushClipRect({0.0f, 0.0f}, {30.0f, 30.0f});
      list->AddRectFilled({10.0f, 10.0f}, {90.0f, 90.0f}, IM_COL32(255, 0, 0, 255));
      list->PopClipRect();
    }));
    AU_TRY_DISCARD(expect(view.is_color_at(18, 40, 0, 0, 0), "it starts at 20 pixels"));
    AU_TRY_DISCARD(expect(view.is_color_at(22, 40, 255, 0, 0), "it starts at 20 pixels"));
    AU_TRY_DISCARD(expect(view.is_color_at(58, 40, 255, 0, 0), "the clip ends at 60 pixels"));
    return expect(view.is_color_at(62, 40, 0, 0, 0), "the clip ends at 60 pixels");
  }

  auto test_scene_below() -> Result<void>
  {
    auto view = AU_TRY(View::create());
    view.context.set_background_color({1.0f, 0.0f, 0.0f});
    AU_TRY_DISCARD(view.draw_and_read([] {
      ImGui::GetForegroundDrawList()->AddRectFilled({0.0f, 0.0f}, {100.0f, 100.0f}, IM_COL32(0, 0, 255, 255));
      ImGui::GetForegroundDrawList()->AddRectFilled({150.0f, 0.0f}, {250.0f, 100.0f}, IM_COL32(0, 0, 0, 0));
    }));
    AU_TRY_DISCARD(expect(view.is_color_at(50, 50, 0, 0, 255), "the GUI is on top"));
    AU_TRY_DISCARD(expect(view.is_color_at(200, 50, 255, 0, 0), "what is invisible hides nothing"));
    AU_TRY_DISCARD(expect(view.is_color_at(50, 150, 255, 0, 0), "the scene is below"));
    AU_TRY_DISCARD(expect(AU_TRY(view.scene.draw()), "the scene is drawn alone"));
    AU_TRY_DISCARD(view.context.read_screen_into(view.pixels));
    return expect(view.is_color_at(50, 50, 255, 0, 0), "a scene without the GUI has nothing of it");
  }

  auto test_letters() -> Result<void>
  {
    auto view = AU_TRY(View::create());
    // A size that comes later needs new letters in the texture.
    for (const f32 size : {20.0f, 48.0f})
    {
      AU_TRY_DISCARD(view.draw_and_read([size] {
        ImGui::GetForegroundDrawList()->AddText(nullptr, size, {10.0f, 10.0f}, IM_COL32_WHITE, "HHHH");
      }));
      u32 lit = 0;
      for (usize i = 0; i < view.pixels.size(); i += 4)
        lit += view.pixels[i] > 200;
      // Two thick lines and one between them, but no full boxes.
      const f32 part = static_cast<f32>(lit) / (size * size * 4.0f);
      AU_TRY_DISCARD(expect(part > 0.03f && part < 0.4f, "letters are drawn"));
    }
    return {};
  }

  /// With more points than 16 bits can count.
  auto test_much() -> Result<void>
  {
    auto view = AU_TRY(View::create());
    AU_TRY_DISCARD(view.draw_and_read([] {
      ImDrawList *list = ImGui::GetForegroundDrawList();
      for (u32 i = 0; i < 40000; ++i)
        list->AddRectFilled({0.0f, 0.0f}, {2.0f, 2.0f}, IM_COL32(0, 255, 0, 255));
      list->AddRectFilled({100.0f, 100.0f}, {140.0f, 140.0f}, IM_COL32(255, 0, 255, 255));
    }));
    AU_TRY_DISCARD(expect(view.is_color_at(120, 120, 255, 0, 255), "the last one is where it should be"));
    return expect(view.is_color_at(200, 60, 0, 0, 0), "nothing is anywhere else");
  }

  auto test_button() -> Result<void>
  {
    auto view = AU_TRY(View::create());
    u32 clicks = 0;
    const auto show = [&clicks] { show_window([&clicks] { clicks += ImGui::Button("click", {100.0f, 40.0f}); }); };
    AU_TRY_DISCARD(view.draw(show));
    AU_TRY_DISCARD(view.draw(show));
    AU_TRY_DISCARD(expect(!view.gui.uses_pointer(), "without a pointer, the GUI does not use it"));
    // Down and up come before the next picture, as with a quick tap.
    view.gui.move_pointer(50.0f, 30.0f);
    view.gui.press_pointer(iavis::PointerButton::Left, true);
    view.gui.press_pointer(iavis::PointerButton::Left, false);
    for (u32 i = 0; i < 5; ++i)
      AU_TRY_DISCARD(view.draw(show));
    AU_TRY_DISCARD(expect(clicks == 1, "a tap is one click"));
    AU_TRY_DISCARD(expect(view.gui.uses_pointer(), "above a window, the GUI uses the pointer"));
    view.gui.move_pointer(310.0f, 230.0f);
    AU_TRY_DISCARD(view.draw(show));
    AU_TRY_DISCARD(view.draw(show));
    return expect(!view.gui.uses_pointer(), "next to it, it does not");
  }

  auto test_text(bool is_mac) -> Result<void>
  {
    auto view = AU_TRY(View::create({.is_mac = is_mac}));
    char text[64] = "";
    bool has_focus = false;
    const auto show = [&] {
      show_window([&] {
        if (!std::exchange(has_focus, true))
          ImGui::SetKeyboardFocusHere();
        ImGui::InputText("text", text, sizeof(text));
      });
    };
    const auto draw_some = [&]() -> Result<void> {
      for (u32 i = 0; i < 6; ++i)
        AU_TRY_DISCARD(view.draw(show));
      return {};
    };
    const auto press = [&view](StringView key) {
      view.gui.press_key(key, true);
      view.gui.press_key(key, false);
    };
    const StringView shortcut = is_mac ? "MetaLeft" : "ControlLeft";

    AU_TRY_DISCARD(draw_some());
    AU_TRY_DISCARD(expect(view.gui.uses_text() && view.gui.uses_keys(), "the field takes text"));
    view.gui.type_text("Gr\u00fc\u00dfe");
    AU_TRY_DISCARD(draw_some());
    AU_TRY_DISCARD(expect(StringView(text) == "Gr\u00fc\u00dfe", "typed text arrives"));
    press("Backspace");
    AU_TRY_DISCARD(draw_some());
    AU_TRY_DISCARD(expect(StringView(text) == "Gr\u00fc\u00df", "a key deletes a letter"));

    AU_TRY_DISCARD(expect(!view.gui.take_copied_text().has_value(), "nothing is copied yet"));
    view.gui.press_key(shortcut, true);
    press("KeyA");
    press("KeyC");
    view.gui.press_key(shortcut, false);
    AU_TRY_DISCARD(draw_some());
    const auto copied = view.gui.take_copied_text();
    AU_TRY_DISCARD(expect(copied.has_value() && *copied == "Gr\u00fc\u00df", "the text is copied"));
    AU_TRY_DISCARD(expect(!view.gui.take_copied_text().has_value(), "it is taken only once"));

    // Everything is still selected.
    view.gui.paste("new");
    AU_TRY_DISCARD(draw_some());
    return expect(StringView(text) == "new", "pasting replaces what is selected");
  }

  /// On a Mac, the browser does not say that a key is up if that was while Cmd was down.
  auto test_lost_key() -> Result<void>
  {
    auto view = AU_TRY(View::create({.is_mac = true}));
    const auto show = [] { ImGui::GetForegroundDrawList(); };
    view.gui.press_key("MetaLeft", true);
    view.gui.press_key("KeyA", true);
    for (u32 i = 0; i < 4; ++i)
      AU_TRY_DISCARD(view.draw(show));
    AU_TRY_DISCARD(expect(ImGui::IsKeyDown(ImGuiKey_A), "the key is down"));
    view.gui.press_key("MetaLeft", false);
    for (u32 i = 0; i < 4; ++i)
      AU_TRY_DISCARD(view.draw(show));
    return expect(!ImGui::IsKeyDown(ImGuiKey_A), "the key is up with Cmd");
  }

  auto test_rest() -> Result<void>
  {
    auto view = AU_TRY(View::create());
    const auto show = [] { show_window([] { ImGui::TextUnformatted("text"); }); };
    for (u32 i = 0; i < 5; ++i)
      AU_TRY_DISCARD(view.draw(show));
    AU_TRY_DISCARD(expect(!view.gui.needs_picture(), "nothing happens, so no picture is needed"));
    view.gui.move_pointer(10.0f, 10.0f);
    return expect(view.gui.needs_picture(), "the pointer moves, so one is needed");
  }

  auto test_lives() -> Result<void>
  {
    // Two at once, one that is moved, one that outlives the rest, and one that never drew.
    auto first = AU_TRY(View::create());
    Option<iavis::Gui> late;
    {
      auto second = AU_TRY(View::create());
      const auto show = [] {
        ImGui::GetForegroundDrawList()->AddRectFilled({0.0f, 0.0f}, {50.0f, 50.0f}, IM_COL32(0, 0, 255, 255));
      };
      AU_TRY_DISCARD(first.draw(show));
      AU_TRY_DISCARD(second.draw_and_read(show));
      AU_TRY_DISCARD(expect(second.is_color_at(20, 20, 0, 0, 255), "the second draws"));
      AU_TRY_DISCARD(first.draw_and_read(show));
      AU_TRY_DISCARD(expect(first.is_color_at(20, 20, 0, 0, 255), "the first draws again"));
      const auto unused = AU_TRY(iavis::Gui::create(second.context));
      late = std::move(second.gui);
    }
    late->begin(0.1f);
    return {};
  }

  auto test_mistakes() -> Result<void>
  {
    auto view = AU_TRY(View::create());
    AU_TRY_DISCARD(expect(view.gui.draw(view.scene).is_err(), "draw() without begin() is an error"));
    view.gui.begin(0.1f);
    // Twice is a picture that nobody saw.
    AU_TRY_DISCARD(view.draw([] {}));
    AU_TRY_DISCARD(expect(iavis::Gui::create(view.context, {.scale = 0.0f}).is_err(), "a scale of 0 is an error"));
    view.gui.press_key("NoSuchKey", true);
    return {};
  }

  struct GuiTests final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "iavis gui";
    }

    auto declare_tests() -> void override
    {
      add("shapes have their place and color", test_place_and_color);
      add("a scale makes everything larger", test_scale);
      add("the scene is below the GUI", test_scene_below);
      add("letters are drawn, also in a new size", test_letters);
      add("there can be more than 65536 points", test_much);
      add("a button can be clicked", test_button);
      add("text can be typed, copied and pasted", [] { return test_text(false); });
      add("the same with the keys of a Mac", [] { return test_text(true); });
      add("no key stays down on a Mac", test_lost_key);
      add("without news, no picture is needed", test_rest);
      add("several can be there, and go in any order", test_lives);
      add("mistakes are errors", test_mistakes);
    }

    template<typename F> auto add(const char *name, F run) -> void
    {
      add_test(name, [this, run] {
        const Result<void> result = run();
        if (result.is_err())
          auxid::get_thread_logger().error("{}", result.error().describe());
        return check(result.is_ok(), "it works");
      });
    }
  };

  const test::AutoRegister<GuiTests> _registered;
} // namespace

auto main() -> int
{
  auxid::MainThreadGuard guard;
  if (const auto context = make_context(); context.is_err())
  {
    auxid::get_thread_logger().warn("skipped, there is nothing to draw with: {}", context.unwrap_err().describe());
    return SKIPPED;
  }
  return test::TestRegistry::run_all();
}
