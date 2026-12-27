// IAVis: IA Real-Time Visualization Library
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

// A GUI on top of a scene, made with Dear ImGui. Between begin() and draw(), call the functions of <imgui.h>, which
// comes with the target IAVis::Gui.

module;

#include <memory>

#include <auxid/macros.hpp>
#include <auxid/validator.hpp>

export module iavis.gui;

import auxid;
import iavis;

export namespace iavis
{
  using namespace au;

  struct AU_LIFETIME(a) GuiOptions
  {
    // How many pixels one unit of the GUI is, such as window.devicePixelRatio.
    f32 scale{1.0f};
    // Of the text, in units of the GUI.
    f32 font_size{15.0f};
    // A TrueType font. The Gui keeps a copy. Without one, it has the font of Dear ImGui.
    Span<const u8> AU_IN(a) font{};
    // Shortcuts use Cmd as on a Mac.
    bool is_mac{false};
    // Windows can be docked to each other.
    bool has_docking{true};
  };

  enum class PointerButton
  {
    Left,
    Right,
    Middle,
  };

  // What Dear ImGui keeps, and how to draw it. For the thread of its context. With several of them, the functions of
  // Dear ImGui are for the one that began last.
  class Gui
  {
public:
    // Keeps what it needs of the context, so the order in which the two go does not matter.
    [[nodiscard]] static auto create(Context &context, const GuiOptions &options = {}) -> Result<Gui>;

    Gui(const Gui &) = delete;
    auto operator=(const Gui &) -> Gui & = delete;
    Gui(Gui &&) noexcept;
    auto operator=(Gui &&) noexcept -> Gui &;
    // Waits for the GPU.
    ~Gui();

    // Starts the GUI of the next picture. `seconds` is the time since the last one.
    auto begin(f32 seconds) -> void;
    // Draws the scene, and the GUI on top of it. The result is as of Scene::draw().
    [[nodiscard]] auto draw(Scene &scene) -> Result<bool>;

    auto set_scale(f32 scale) -> void;

    // ---------------------------------------------------------------------------
    // What the user does, in the order in which it happens. Positions are in units of the GUI, from the top left.
    // ---------------------------------------------------------------------------

    auto move_pointer(f32 x, f32 y) -> void;
    // The pointer is not over the window any more.
    auto remove_pointer() -> void;
    auto press_pointer(PointerButton button, bool is_down) -> void;
    // About 1 for one step of a wheel. More than 0 goes up, or left.
    auto turn_wheel(f32 x, f32 y) -> void;
    // `code` is as of KeyboardEvent.code on the web, such as "KeyA" or "ArrowLeft". Others do nothing.
    auto press_key(StringView code, bool is_down) -> void;
    // What the user has typed, in UTF-8.
    auto type_text(StringView text) -> void;
    // As if the user had pressed the keys for it.
    auto paste(StringView text) -> void;
    auto set_has_focus(bool has_focus) -> void;

    // ---------------------------------------------------------------------------
    // What the window has to know
    // ---------------------------------------------------------------------------

    // The GUI uses the pointer or the keys, so nothing below it should.
    [[nodiscard]] auto uses_pointer() const -> bool;
    [[nodiscard]] auto uses_keys() const -> bool;
    // A text is being edited, so show the keyboard of a touch screen.
    [[nodiscard]] auto uses_text() const -> bool;
    // As in CSS, such as "pointer".
    [[nodiscard]] auto cursor() const -> StringView AU_IN(static);
    // What the user has copied since the last call.
    [[nodiscard]] auto take_copied_text() -> Option<String>;
    // Something has happened, or a cursor blinks. If not, the last picture is still right, unless the scene changed.
    [[nodiscard]] auto needs_picture() const -> bool;
    // For what the GUI cannot know, such as news from the program itself.
    auto request_picture() -> void;

#if defined(__EMSCRIPTEN__)
    // Takes what the page sends with attachGui() of iavis-canvas, until this Gui goes or another one calls it.
    auto connect_to_page() -> void;
#endif

    // Only for IAVis itself.
    struct State;

private:
    explicit Gui(Box<State> state);

#if defined(__EMSCRIPTEN__)
    // The page calls the one at `to` instead of the one at `from`.
    static auto reconnect_page(const Gui *from, Gui *to) -> void;
#endif

    Box<State> m_state;
    AU_INVARIANT(m_state != nullptr);
  };
} // namespace iavis
