// IAVis: IA Real-Time Visualization Library
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module;

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <memory>
#include <utility>

#include <imgui.h>

#include <auxid/macros.hpp>
#include <auxid/validator.hpp>

module iavis.gui;

import auxid;
import iaghi;
import iaghi.utils;
import iavis;

#include "../hpp/iavis_gui_shaders.hpp"

AU_PROFILE(trusted, "Dear ImGui gives and takes pointers, and has one current context for all of its functions");

namespace iavis
{
  struct GuiTexture
  {
    iaghi::Image image{};
    // Its number is what Dear ImGui knows the texture by.
    iaghi::DescriptorTable table{};
  };

  // Of one of the frames that the GPU can be working on at the same time.
  struct GuiBuffers
  {
    iaghi::Buffer vertices{};
    u64 vertex_size{0};
    iaghi::Buffer indices{};
    u64 index_size{0};
  };

  struct DestroyImGui
  {
    auto operator()(ImGuiContext *imgui) const -> void
    {
      ImGui::DestroyContext(imgui);
    }
  };

  struct Gui::State
  {
    explicit State(Context context);
    State(const State &) = delete;
    auto operator=(const State &) -> State & = delete;
    State(State &&) = delete;
    auto operator=(State &&) -> State & = delete;
    ~State();

    [[nodiscard]] auto create_resources() -> Result<void>;
    // Does what Dear ImGui wants with its textures, before a frame begins.
    [[nodiscard]] auto update_textures() -> Result<void>;
    auto destroy_texture(u64 id) -> void;
    [[nodiscard]] auto write_buffers(GuiBuffers &buffers) -> Result<void>;
    [[nodiscard]] auto draw(iaghi::Frame &frame) -> Result<void>;
    // Makes the functions of Dear ImGui work with this one, and wants some more pictures.
    auto wake() -> void;

    Context context;
    std::unique_ptr<ImGuiContext, DestroyImGui> imgui{};
    f32 scale{1.0f};
    bool is_mac{false};
    // begin() was called, and draw() was not yet.
    bool has_begun{false};
    // Dear ImGui needs a few pictures until everything has its size and its place.
    u32 wanted_picture_count{3};
    // What was pasted, or copied last.
    String clipboard{};
    bool has_copied{false};

    iaghi::BindingLayout screen_layout{};
    iaghi::BindingLayout texture_layout{};
    iaghi::Pipeline pipeline{};
    iaghi::Sampler sampler{};
    iaghi::Buffer screen_buffer{};
    iaghi::DescriptorTable screen_table{};
    Vec<GuiBuffers> buffers{};
    Vec<GuiTexture> textures{};
  };

  namespace
  {
    using iaghi::BindingType;
    using iaghi::Format;
    using iaghi::ShaderStage;

    // What the shaders read.
    struct ScreenData
    {
      f32 to_clip[2]{};
      f32 is_srgb{0.0f};
      f32 pad{0.0f};
    };
    static_assert(sizeof(ScreenData) == 16);
    // Index 65535 of 16 bits has a meaning of its own in WebGL 2.
    static_assert(sizeof(ImDrawIdx) == 4 && sizeof(ImDrawVert) == 20 && sizeof(ImTextureID) == 8);

    auto is_srgb(Format format) -> bool
    {
      return format == Format::R8G8B8A8Srgb || format == Format::B8G8R8A8Srgb;
    }

    struct GuiShaders
    {
      iaghi::Shader vertex{};
      iaghi::Shader fragment{};
    };

    auto create_shaders(iaghi::Device &device) -> Result<GuiShaders>
    {
      GuiShaders shaders;
#if defined(IAVIS_BACKEND_WEBGL2)
      shaders.vertex = AU_TRY(device.create_shader_from_glsl_es(gui_shaders::VERTEX, ShaderStage::Vertex));
      shaders.fragment = AU_TRY(device.create_shader_from_glsl_es(gui_shaders::FRAGMENT, ShaderStage::Fragment));
#elif defined(__EMSCRIPTEN__) || defined(IAVIS_BACKEND_WEBGPU)
      shaders.vertex = AU_TRY(device.create_shader_from_wgsl(gui_shaders::CODE, ShaderStage::Vertex, "vs_main"));
      shaders.fragment = AU_TRY(device.create_shader_from_wgsl(gui_shaders::CODE, ShaderStage::Fragment, "fs_main"));
#else
      using iaghi::utils::create_shader_from_glsl;
      shaders.vertex = AU_TRY(create_shader_from_glsl(device, gui_shaders::VERTEX, ShaderStage::Vertex));
      shaders.fragment = AU_TRY(create_shader_from_glsl(device, gui_shaders::FRAGMENT, ShaderStage::Fragment));
#endif
      return shaders;
    }

    // Of the current one, which is what Dear ImGui calls these functions for.
    auto current_state() -> Gui::State &
    {
      return *static_cast<Gui::State *>(ImGui::GetPlatformIO().Platform_ClipboardUserData);
    }

    // 0xRRGGBB
    auto color_of(u32 rgb, f32 alpha = 1.0f) -> ImVec4
    {
      const auto channel = [rgb](u32 shift) { return static_cast<f32>((rgb >> shift) & 0xFF) / 255.0f; };
      return {channel(16), channel(8), channel(0), alpha};
    }

    auto set_theme(ImGuiStyle &style) -> void
    {
      constexpr u32 ACCENT = 0x38BDF8;
      constexpr u32 PANEL = 0x12161F;
      constexpr u32 RAISED = 0x232A38;
      constexpr u32 RAISED_MORE = 0x303A4D;
      ImGui::StyleColorsDark(&style);
      style.WindowPadding = {12.0f, 10.0f};
      style.FramePadding = {9.0f, 5.0f};
      style.ItemSpacing = {8.0f, 7.0f};
      style.WindowRounding = 8.0f;
      style.ChildRounding = 6.0f;
      style.FrameRounding = 6.0f;
      style.PopupRounding = 8.0f;
      style.GrabRounding = 5.0f;
      style.TabRounding = 6.0f;
      style.ScrollbarRounding = 8.0f;
      style.ScrollbarSize = 11.0f;
      style.WindowBorderSize = 1.0f;
      style.WindowTitleAlign = {0.0f, 0.5f};

      const auto set = [&style](ImGuiCol place, const ImVec4 &color) { style.Colors[place] = color; };
      set(ImGuiCol_Text, color_of(0xE6EAF2));
      set(ImGuiCol_TextDisabled, color_of(0x8A94A6));
      set(ImGuiCol_WindowBg, color_of(PANEL, 0.96f));
      set(ImGuiCol_PopupBg, color_of(0x171C27, 0.98f));
      set(ImGuiCol_Border, color_of(0x2C3546));
      set(ImGuiCol_FrameBg, color_of(0x1C222E));
      set(ImGuiCol_FrameBgHovered, color_of(RAISED));
      set(ImGuiCol_FrameBgActive, color_of(RAISED_MORE));
      set(ImGuiCol_TitleBg, color_of(0x0D1017));
      set(ImGuiCol_TitleBgActive, color_of(0x0D1017));
      set(ImGuiCol_TitleBgCollapsed, color_of(0x0D1017, 0.9f));
      set(ImGuiCol_MenuBarBg, color_of(0x0D1017));
      set(ImGuiCol_ScrollbarBg, color_of(PANEL, 0.0f));
      set(ImGuiCol_ScrollbarGrab, color_of(RAISED_MORE));
      set(ImGuiCol_CheckMark, color_of(ACCENT));
      set(ImGuiCol_SliderGrab, color_of(ACCENT, 0.85f));
      set(ImGuiCol_SliderGrabActive, color_of(ACCENT));
      set(ImGuiCol_Button, color_of(RAISED));
      set(ImGuiCol_ButtonHovered, color_of(RAISED_MORE));
      set(ImGuiCol_ButtonActive, color_of(ACCENT, 0.45f));
      set(ImGuiCol_Header, color_of(ACCENT, 0.18f));
      set(ImGuiCol_HeaderHovered, color_of(ACCENT, 0.26f));
      set(ImGuiCol_HeaderActive, color_of(ACCENT, 0.36f));
      set(ImGuiCol_Separator, color_of(0x2C3546));
      set(ImGuiCol_SeparatorHovered, color_of(ACCENT, 0.6f));
      set(ImGuiCol_SeparatorActive, color_of(ACCENT));
      set(ImGuiCol_ResizeGrip, color_of(ACCENT, 0.0f));
      set(ImGuiCol_ResizeGripHovered, color_of(ACCENT, 0.4f));
      set(ImGuiCol_ResizeGripActive, color_of(ACCENT, 0.7f));
      set(ImGuiCol_Tab, color_of(0x0D1017));
      set(ImGuiCol_TabHovered, color_of(RAISED_MORE));
      set(ImGuiCol_TabSelected, color_of(RAISED));
      set(ImGuiCol_TabSelectedOverline, color_of(ACCENT));
      set(ImGuiCol_TabDimmed, color_of(0x0D1017));
      set(ImGuiCol_TabDimmedSelected, color_of(0x1C222E));
      set(ImGuiCol_DockingPreview, color_of(ACCENT, 0.4f));
      set(ImGuiCol_DockingEmptyBg, color_of(0x0D1017, 0.0f));
      set(ImGuiCol_TableHeaderBg, color_of(0x1C222E));
      set(ImGuiCol_TextSelectedBg, color_of(ACCENT, 0.35f));
      set(ImGuiCol_TextLink, color_of(ACCENT));
      set(ImGuiCol_NavCursor, color_of(ACCENT));
    }

    struct NamedKey
    {
      StringView code;
      ImGuiKey key;
    };

    constexpr NamedKey KEYS[] = {
        {"Tab", ImGuiKey_Tab},
        {"ArrowLeft", ImGuiKey_LeftArrow},
        {"ArrowRight", ImGuiKey_RightArrow},
        {"ArrowUp", ImGuiKey_UpArrow},
        {"ArrowDown", ImGuiKey_DownArrow},
        {"PageUp", ImGuiKey_PageUp},
        {"PageDown", ImGuiKey_PageDown},
        {"Home", ImGuiKey_Home},
        {"End", ImGuiKey_End},
        {"Insert", ImGuiKey_Insert},
        {"Delete", ImGuiKey_Delete},
        {"Backspace", ImGuiKey_Backspace},
        {"Space", ImGuiKey_Space},
        {"Enter", ImGuiKey_Enter},
        {"Escape", ImGuiKey_Escape},
        {"ControlLeft", ImGuiKey_LeftCtrl},
        {"ControlRight", ImGuiKey_RightCtrl},
        {"ShiftLeft", ImGuiKey_LeftShift},
        {"ShiftRight", ImGuiKey_RightShift},
        {"AltLeft", ImGuiKey_LeftAlt},
        {"AltRight", ImGuiKey_RightAlt},
        {"MetaLeft", ImGuiKey_LeftSuper},
        {"MetaRight", ImGuiKey_RightSuper},
        {"ContextMenu", ImGuiKey_Menu},
        {"Quote", ImGuiKey_Apostrophe},
        {"Comma", ImGuiKey_Comma},
        {"Minus", ImGuiKey_Minus},
        {"Period", ImGuiKey_Period},
        {"Slash", ImGuiKey_Slash},
        {"Semicolon", ImGuiKey_Semicolon},
        {"Equal", ImGuiKey_Equal},
        {"BracketLeft", ImGuiKey_LeftBracket},
        {"Backslash", ImGuiKey_Backslash},
        {"BracketRight", ImGuiKey_RightBracket},
        {"Backquote", ImGuiKey_GraveAccent},
        {"CapsLock", ImGuiKey_CapsLock},
        {"NumpadDecimal", ImGuiKey_KeypadDecimal},
        {"NumpadDivide", ImGuiKey_KeypadDivide},
        {"NumpadMultiply", ImGuiKey_KeypadMultiply},
        {"NumpadSubtract", ImGuiKey_KeypadSubtract},
        {"NumpadAdd", ImGuiKey_KeypadAdd},
        {"NumpadEnter", ImGuiKey_KeypadEnter},
        {"F10", ImGuiKey_F10},
        {"F11", ImGuiKey_F11},
        {"F12", ImGuiKey_F12},
    };

    // The key `first` plus how far the last character of `code` is from `from`.
    auto key_in_row(StringView code, StringView start, char from, char to, ImGuiKey first) -> ImGuiKey
    {
      if (code.size() != start.size() + 1 || !code.starts_with(start) || code.back() < from || code.back() > to)
        return ImGuiKey_None;
      return static_cast<ImGuiKey>(first + (code.back() - from));
    }

    auto key_of(StringView code) -> ImGuiKey
    {
      for (const ImGuiKey key :
           {key_in_row(code, "Key", 'A', 'Z', ImGuiKey_A), key_in_row(code, "Digit", '0', '9', ImGuiKey_0),
            key_in_row(code, "Numpad", '0', '9', ImGuiKey_Keypad0), key_in_row(code, "F", '1', '9', ImGuiKey_F1)})
      {
        if (key != ImGuiKey_None)
          return key;
      }
      for (const NamedKey &named : KEYS)
      {
        if (named.code == code)
          return named.key;
      }
      return ImGuiKey_None;
    }

    struct Modifier
    {
      ImGuiKey modifier;
      ImGuiKey left;
      ImGuiKey right;
    };

    constexpr Modifier MODIFIERS[] = {
        {ImGuiMod_Ctrl, ImGuiKey_LeftCtrl, ImGuiKey_RightCtrl},
        {ImGuiMod_Shift, ImGuiKey_LeftShift, ImGuiKey_RightShift},
        {ImGuiMod_Alt, ImGuiKey_LeftAlt, ImGuiKey_RightAlt},
        {ImGuiMod_Super, ImGuiKey_LeftSuper, ImGuiKey_RightSuper},
    };

    auto bytes_of(const auto &list) -> Span<const u8>
    {
      return {reinterpret_cast<const u8 *>(list.Data), static_cast<usize>(list.size_in_bytes())};
    }
  } // namespace

  // -----------------------------------------------------------------------------
  // What it draws with
  // -----------------------------------------------------------------------------

  Gui::State::State(Context context) : context(std::move(context)), imgui(ImGui::CreateContext())
  {
  }

  Gui::State::~State()
  {
    iaghi::Device &device = context.device();
    device.wait_idle();
    ImGui::SetCurrentContext(imgui.get());
    for (ImTextureData *texture : ImGui::GetPlatformIO().Textures)
    {
      texture->SetTexID(ImTextureID_Invalid);
      texture->SetStatus(ImTextureStatus_Destroyed);
    }
    imgui.reset();
    for (const GuiTexture &texture : textures)
    {
      device.destroy_descriptor_table(texture.table);
      device.destroy_image(texture.image);
    }
    for (const GuiBuffers &buffer : buffers)
    {
      device.destroy_buffer(buffer.vertices);
      device.destroy_buffer(buffer.indices);
    }
    device.destroy_descriptor_table(screen_table);
    device.destroy_buffer(screen_buffer);
    device.destroy_sampler(sampler);
    device.destroy_pipeline(pipeline);
    device.destroy_binding_layout(texture_layout);
    device.destroy_binding_layout(screen_layout);
  }

  auto Gui::State::create_resources() -> Result<void>
  {
    iaghi::Device &device = context.device();
    const iaghi::BindingLayoutEntry screen_entries[] = {
        {.binding = 0, .stages = ShaderStage::Vertex | ShaderStage::Fragment, .type = BindingType::UniformBuffer}};
    const iaghi::BindingLayoutEntry texture_entries[] = {{.binding = 0, .type = BindingType::SampledImage},
                                                         {.binding = 1, .type = BindingType::Sampler}};
    screen_layout = AU_TRY(device.create_binding_layout(screen_entries));
    texture_layout = AU_TRY(device.create_binding_layout(texture_entries));

    const GuiShaders shaders = AU_TRY(create_shaders(device));
    const iaghi::BindingLayout layouts[] = {screen_layout, texture_layout};
    const iaghi::VertexBinding vertex_bindings[] = {{.binding = 0, .stride = sizeof(ImDrawVert)}};
    const iaghi::VertexAttribute vertex_attributes[] = {
        {.location = 0, .binding = 0, .format = Format::R32G32Float, .offset = offsetof(ImDrawVert, pos)},
        {.location = 1, .binding = 0, .format = Format::R32G32Float, .offset = offsetof(ImDrawVert, uv)},
        {.location = 2, .binding = 0, .format = Format::R8G8B8A8Unorm, .offset = offsetof(ImDrawVert, col)},
    };
    auto made = device.create_graphics_pipeline({
        .vertex_shader = shaders.vertex,
        .fragment_shader = shaders.fragment,
        // The pass of a scene has depths, and the GUI leaves them alone.
        .depth_format = device.screen_depth_format(),
        .has_depth_test = false,
        .cull_mode = iaghi::CullMode::None,
        .blend_mode = iaghi::BlendMode::Alpha,
        .binding_layouts = layouts,
        .vertex_bindings = vertex_bindings,
        .vertex_attributes = vertex_attributes,
    });
    device.destroy_shader(shaders.vertex);
    device.destroy_shader(shaders.fragment);
    pipeline = AU_TRY(std::move(made));

    sampler = AU_TRY(device.create_sampler({.is_repeating = false, .name = "gui"}));
    screen_buffer = AU_TRY(device.create_buffer({
        .size = sizeof(ScreenData),
        .usage = iaghi::BufferUsage::FrameBoundUniform,
        .is_cpu_visible = true,
        .name = "gui screen",
    }));
    screen_table = AU_TRY(device.create_descriptor_table(screen_layout, {.is_frame_bound = true}));
    const iaghi::DescriptorUpdate updates[] = {{.binding = 0, .buffer = screen_buffer}};
    return device.update_descriptor_table(screen_table, updates);
  }

  auto Gui::State::destroy_texture(u64 id) -> void
  {
    const auto found = std::find_if(textures.begin(), textures.end(),
                                    [id](const GuiTexture &texture) { return texture.table.value == id; });
    if (found == textures.end())
      return;
    // The device waits until no frame uses them.
    context.device().destroy_descriptor_table(found->table);
    context.device().destroy_image(found->image);
    textures.erase(found);
  }

  auto Gui::State::update_textures() -> Result<void>
  {
    iaghi::Device &device = context.device();
    for (ImTextureData *texture : ImGui::GetPlatformIO().Textures)
    {
      const u64 old = texture->TexID;
      if (texture->Status == ImTextureStatus_WantDestroy)
      {
        // It says so only once the pictures that are being drawn do not use it.
        destroy_texture(old);
        texture->SetTexID(ImTextureID_Invalid);
        texture->SetStatus(ImTextureStatus_Destroyed);
        continue;
      }
      if (texture->Status != ImTextureStatus_WantCreate && texture->Status != ImTextureStatus_WantUpdates)
        continue;
      // A frame can still be reading the old one, so new letters make a new one. That is rare.
      GuiTexture made;
      made.image = AU_TRY(iaghi::utils::create_image_from_rgba(
          device, static_cast<u32>(texture->Width), static_cast<u32>(texture->Height),
          Span<const u8>(static_cast<const u8 *>(texture->GetPixels()), static_cast<usize>(texture->GetSizeInBytes())),
          {.format = Format::R8G8B8A8Unorm, .has_mip_maps = false, .name = "gui"}));
      auto table = device.create_descriptor_table(texture_layout);
      if (table.is_err())
      {
        device.destroy_image(made.image);
        return fail(std::move(table).unwrap_err());
      }
      made.table = table.unwrap();
      textures.push_back(made);
      const iaghi::DescriptorUpdate updates[] = {{.binding = 0, .image = made.image},
                                                 {.binding = 1, .sampler = sampler}};
      AU_TRY_DISCARD(device.update_descriptor_table(made.table, updates));
      destroy_texture(old);
      texture->SetTexID(made.table.value);
      texture->SetStatus(ImTextureStatus_OK);
    }
    return {};
  }

  auto Gui::State::write_buffers(GuiBuffers &target) -> Result<void>
  {
    iaghi::Device &device = context.device();
    const ImDrawData &data = *ImGui::GetDrawData();
    const auto grow = [&device](iaghi::Buffer &buffer, u64 &size, u64 wanted, iaghi::BufferUsage usage,
                                StringView name) -> Result<void> {
      if (size >= wanted)
        return {};
      const u64 new_size = std::max<u64>(wanted + wanted / 2, 65536) / 4 * 4;
      const auto made =
          AU_TRY(device.create_buffer({.size = new_size, .usage = usage, .is_cpu_visible = true, .name = name}));
      device.destroy_buffer(buffer);
      buffer = made;
      size = new_size;
      return {};
    };
    AU_TRY_DISCARD(grow(target.vertices, target.vertex_size, static_cast<u64>(data.TotalVtxCount) * sizeof(ImDrawVert),
                        iaghi::BufferUsage::Vertex, "gui vertices"));
    AU_TRY_DISCARD(grow(target.indices, target.index_size, static_cast<u64>(data.TotalIdxCount) * sizeof(ImDrawIdx),
                        iaghi::BufferUsage::Index, "gui indices"));
    u64 vertex_offset = 0;
    u64 index_offset = 0;
    for (const ImDrawList *list : data.CmdLists)
    {
      AU_TRY_DISCARD(device.write_buffer(target.vertices, bytes_of(list->VtxBuffer), vertex_offset));
      AU_TRY_DISCARD(device.write_buffer(target.indices, bytes_of(list->IdxBuffer), index_offset));
      vertex_offset += static_cast<u64>(list->VtxBuffer.size_in_bytes());
      index_offset += static_cast<u64>(list->IdxBuffer.size_in_bytes());
    }
    return {};
  }

  auto Gui::State::draw(iaghi::Frame &frame) -> Result<void>
  {
    const ImDrawData &data = *ImGui::GetDrawData();
    if (data.TotalIdxCount == 0 || data.DisplaySize.x <= 0.0f || data.DisplaySize.y <= 0.0f)
      return {};
    iaghi::Device &device = context.device();
    while (buffers.size() <= frame.index())
      buffers.push_back({});
    GuiBuffers &target = buffers[frame.index()];
    AU_TRY_DISCARD(write_buffers(target));
    const ScreenData screen{.to_clip = {2.0f / data.DisplaySize.x, 2.0f / data.DisplaySize.y},
                            .is_srgb = is_srgb(device.screen_format()) ? 1.0f : 0.0f};
    AU_TRY_DISCARD(device.write_buffer(screen_buffer, iaghi::bytes_of(screen)));

    const auto set_up = [&] {
      frame.bind_pipeline(pipeline);
      frame.bind_descriptor_table(0, screen_table);
      frame.bind_vertex_buffer(0, target.vertices);
      frame.bind_index_buffer(target.indices, iaghi::IndexType::U32);
    };
    set_up();
    const iaghi::Size size = device.screen_size();
    const auto width = static_cast<f32>(size.width);
    const auto height = static_cast<f32>(size.height);
    u64 bound_texture = 0;
    u32 first_index = 0;
    i32 first_vertex = 0;
    for (const ImDrawList *list : data.CmdLists)
    {
      for (const ImDrawCmd &command : list->CmdBuffer)
      {
        if (command.UserCallback != nullptr)
        {
          command.UserCallback(list, &command);
          set_up();
          bound_texture = 0;
          continue;
        }
        const f32 left = std::clamp(std::floor(command.ClipRect.x * scale), 0.0f, width);
        const f32 top = std::clamp(std::floor(command.ClipRect.y * scale), 0.0f, height);
        const f32 right = std::clamp(std::ceil(command.ClipRect.z * scale), 0.0f, width);
        const f32 bottom = std::clamp(std::ceil(command.ClipRect.w * scale), 0.0f, height);
        if (right <= left || bottom <= top || command.ElemCount == 0)
          continue;
        if (const u64 texture = command.GetTexID(); texture != bound_texture)
        {
          frame.bind_descriptor_table(1, iaghi::DescriptorTable{texture});
          bound_texture = texture;
        }
        frame.set_scissor(static_cast<i32>(left), static_cast<i32>(top), static_cast<i32>(right - left),
                          static_cast<i32>(bottom - top));
        frame.draw_indexed(command.ElemCount, 1, first_index + command.IdxOffset,
                           first_vertex + static_cast<i32>(command.VtxOffset));
      }
      first_index += static_cast<u32>(list->IdxBuffer.Size);
      first_vertex += list->VtxBuffer.Size;
    }
    frame.set_scissor(0, 0, static_cast<i32>(size.width), static_cast<i32>(size.height));
    return {};
  }

  auto Gui::State::wake() -> void
  {
    ImGui::SetCurrentContext(imgui.get());
    wanted_picture_count = 3;
  }

  // -----------------------------------------------------------------------------
  // Gui
  // -----------------------------------------------------------------------------

  Gui::Gui(Box<State> state) : m_state(std::move(state))
  {
  }

#if defined(__EMSCRIPTEN__)
  Gui::Gui(Gui &&other) noexcept : m_state(std::move(other.m_state))
  {
    reconnect_page(&other, this);
  }

  auto Gui::operator=(Gui &&other) noexcept -> Gui &
  {
    m_state = std::move(other.m_state);
    reconnect_page(&other, this);
    return *this;
  }

  Gui::~Gui()
  {
    reconnect_page(this, nullptr);
  }
#else
  Gui::Gui(Gui &&) noexcept = default;
  auto Gui::operator=(Gui &&) noexcept -> Gui & = default;
  Gui::~Gui() = default;
#endif

  auto Gui::create(Context &context, const GuiOptions &options) -> Result<Gui>
  {
    if (!(options.scale > 0.0f) || !(options.font_size > 0.0f))
      return fail(Status::InvalidArgument, "the scale and the size of the text must be more than 0");
    IMGUI_CHECKVERSION();
    auto state = memory::make_box<State>(context.share());
    state->scale = options.scale;
    state->is_mac = options.is_mac;
    AU_TRY_DISCARD(state->create_resources());

    ImGui::SetCurrentContext(state->imgui.get());
    ImGuiIO &io = ImGui::GetIO();
    // The program says where its files are, if it has any.
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.BackendRendererName = "iavis";
    io.BackendPlatformName = "iavis";
    io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures |
                       ImGuiBackendFlags_HasMouseCursors;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    if (options.has_docking)
      io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigMacOSXBehaviors = options.is_mac;

    ImGuiPlatformIO &platform = ImGui::GetPlatformIO();
    platform.Platform_ClipboardUserData = state.get();
    platform.Platform_GetClipboardTextFn = [](ImGuiContext *) -> const char * {
      return current_state().clipboard.c_str();
    };
    platform.Platform_SetClipboardTextFn = [](ImGuiContext *, const char *text) {
      State &target = current_state();
      target.clipboard = String(text);
      target.has_copied = true;
    };

    // draw() does it after each callback anyway.
    platform.DrawCallback_ResetRenderState = [](const ImDrawList *, const ImDrawCmd *) {};

    ImGuiStyle &style = ImGui::GetStyle();
    set_theme(style);
    style.FontSizeBase = options.font_size;
    if (options.font.empty())
    {
      io.Fonts->AddFontDefaultVector();
    }
    else
    {
      // The atlas frees it.
      void *copy = ImGui::MemAlloc(options.font.size());
      std::copy(options.font.begin(), options.font.end(), static_cast<u8 *>(copy));
      if (io.Fonts->AddFontFromMemoryTTF(copy, static_cast<int>(options.font.size())) == nullptr)
        return fail(Status::InvalidArgument, "the font is not a TrueType font");
    }
    return Gui(std::move(state));
  }

  auto Gui::begin(f32 seconds) -> void
  {
    State &state = *m_state;
    ImGui::SetCurrentContext(state.imgui.get());
    if (state.has_begun)
      ImGui::EndFrame();
    ImGuiIO &io = ImGui::GetIO();
    const Size size = state.context.screen_size();
    io.DisplaySize = {static_cast<f32>(size.width) / state.scale, static_cast<f32>(size.height) / state.scale};
    io.DisplayFramebufferScale = {state.scale, state.scale};
    io.DeltaTime = std::max(seconds, 0.0001f);
    ImGui::NewFrame();
    state.has_begun = true;
    if (state.wanted_picture_count > 0)
      --state.wanted_picture_count;
  }

  auto Gui::draw(Scene &scene) -> Result<bool>
  {
    State &state = *m_state;
    ImGui::SetCurrentContext(state.imgui.get());
    if (!state.has_begun)
      return fail(Status::InvalidState, "begin() comes before draw()");
    state.has_begun = false;
    ImGui::Render();
    AU_TRY_DISCARD(state.update_textures());
    return scene.draw_with([&state](iaghi::Frame &frame) { return state.draw(frame); });
  }

  auto Gui::set_scale(f32 scale) -> void
  {
    if (!(scale > 0.0f))
      return;
    m_state->scale = scale;
    m_state->wake();
  }

  auto Gui::move_pointer(f32 x, f32 y) -> void
  {
    m_state->wake();
    ImGui::GetIO().AddMousePosEvent(x, y);
  }

  auto Gui::remove_pointer() -> void
  {
    m_state->wake();
    ImGui::GetIO().AddMousePosEvent(-FLT_MAX, -FLT_MAX);
  }

  auto Gui::press_pointer(PointerButton button, bool is_down) -> void
  {
    m_state->wake();
    ImGui::GetIO().AddMouseButtonEvent(static_cast<int>(button), is_down);
  }

  auto Gui::turn_wheel(f32 x, f32 y) -> void
  {
    m_state->wake();
    ImGui::GetIO().AddMouseWheelEvent(x, y);
  }

  auto Gui::press_key(StringView code, bool is_down) -> void
  {
    const ImGuiKey key = key_of(code);
    if (key == ImGuiKey_None)
      return;
    m_state->wake();
    ImGuiIO &io = ImGui::GetIO();
    for (const Modifier &modifier : MODIFIERS)
    {
      if (key != modifier.left && key != modifier.right)
        continue;
      const ImGuiKey other = key == modifier.left ? modifier.right : modifier.left;
      io.AddKeyEvent(modifier.modifier, is_down || ImGui::IsKeyDown(other));
      // A Mac does not say that a key is up while Cmd is down.
      if (modifier.modifier == ImGuiMod_Super && m_state->is_mac && !is_down)
      {
        for (int each = ImGuiKey_Tab; each <= ImGuiKey_KeypadEqual; ++each)
        {
          const bool is_modifier = each >= ImGuiKey_LeftCtrl && each <= ImGuiKey_RightSuper;
          if (!is_modifier && ImGui::IsKeyDown(static_cast<ImGuiKey>(each)))
            io.AddKeyEvent(static_cast<ImGuiKey>(each), false);
        }
      }
    }
    io.AddKeyEvent(key, is_down);
  }

  auto Gui::type_text(StringView text) -> void
  {
    m_state->wake();
    const String ended(text);
    ImGui::GetIO().AddInputCharactersUTF8(ended.c_str());
  }

  auto Gui::paste(StringView text) -> void
  {
    m_state->wake();
    m_state->clipboard = String(text);
    ImGuiIO &io = ImGui::GetIO();
    const ImGuiKey modifier = m_state->is_mac ? ImGuiMod_Super : ImGuiMod_Ctrl;
    const bool was_down = ImGui::IsKeyDown(modifier);
    io.AddKeyEvent(modifier, true);
    io.AddKeyEvent(ImGuiKey_V, true);
    io.AddKeyEvent(ImGuiKey_V, false);
    if (!was_down)
      io.AddKeyEvent(modifier, false);
  }

  auto Gui::set_has_focus(bool has_focus) -> void
  {
    m_state->wake();
    ImGui::GetIO().AddFocusEvent(has_focus);
  }

  auto Gui::uses_pointer() const -> bool
  {
    ImGui::SetCurrentContext(m_state->imgui.get());
    return ImGui::GetIO().WantCaptureMouse;
  }

  auto Gui::uses_keys() const -> bool
  {
    ImGui::SetCurrentContext(m_state->imgui.get());
    return ImGui::GetIO().WantCaptureKeyboard;
  }

  auto Gui::uses_text() const -> bool
  {
    ImGui::SetCurrentContext(m_state->imgui.get());
    return ImGui::GetIO().WantTextInput;
  }

  auto Gui::cursor() const -> StringView
  {
    ImGui::SetCurrentContext(m_state->imgui.get());
    switch (ImGui::GetMouseCursor())
    {
    case ImGuiMouseCursor_None:
      return "none";
    case ImGuiMouseCursor_TextInput:
      return "text";
    case ImGuiMouseCursor_ResizeAll:
      return "move";
    case ImGuiMouseCursor_ResizeNS:
      return "ns-resize";
    case ImGuiMouseCursor_ResizeEW:
      return "ew-resize";
    case ImGuiMouseCursor_ResizeNESW:
      return "nesw-resize";
    case ImGuiMouseCursor_ResizeNWSE:
      return "nwse-resize";
    case ImGuiMouseCursor_Hand:
      return "pointer";
    case ImGuiMouseCursor_NotAllowed:
      return "not-allowed";
    default:
      return "default";
    }
  }

  auto Gui::take_copied_text() -> Option<String>
  {
    if (!std::exchange(m_state->has_copied, false))
      return nullopt;
    return String(m_state->clipboard);
  }

  auto Gui::needs_picture() const -> bool
  {
    return m_state->wanted_picture_count > 0 || uses_text();
  }

  auto Gui::request_picture() -> void
  {
    m_state->wake();
  }
} // namespace iavis
