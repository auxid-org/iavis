// IAVis: IA Real-Time Visualization Library
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

// A GUI on top of a scene, in the browser: a panel that changes the scene, and the demo window of Dear ImGui.

#include <cmath>
#include <utility>

#include <emscripten.h>
#include <imgui.h>
#if !defined(EXAMPLE_USES_WEBGL2)
#include <webgpu/webgpu.h>
#endif

#include <auxid/macros.hpp>

import auxid;
import iamath;
import iavis;
import iavis.gui;

using namespace au;
using namespace iamath;

namespace
{
  struct App
  {
    // The later ones go first.
    Option<iavis::Context> context{};
    Option<iavis::Scene> scene{};
    Option<iavis::Gui> gui{};
    iavis::Entity cube{};
    u32 width{1280};
    u32 height{720};
    f32 scale{1.0f};
    bool is_mac{false};

    f32 angle{30.0f};
    f32 distance{7.0f};
    f32 background[3]{0.03f, 0.04f, 0.07f};
    bool turns{true};
    bool has_shadows{true};
    bool shows_demo{true};
    char note[128]{"Type here"};
    f64 last_time{0.0};
  };

  App g_app;

#if defined(EXAMPLE_USES_WEBGL2)
  // With WebGL 2, the surface is the selector itself.
  auto create_canvas_surface(void *, void *user_data) -> void *
  {
    return user_data;
  }
#else
  auto create_canvas_surface(void *instance, void *user_data) -> void *
  {
    const auto *selector = static_cast<const char *>(user_data);
    WGPUEmscriptenSurfaceSourceCanvasHTMLSelector src = WGPU_EMSCRIPTEN_SURFACE_SOURCE_CANVAS_HTML_SELECTOR_INIT;
    src.selector = WGPUStringView{selector, WGPU_STRLEN};
    WGPUSurfaceDescriptor desc = WGPU_SURFACE_DESCRIPTOR_INIT;
    desc.nextInChain = &src.chain;
    return wgpuInstanceCreateSurface(static_cast<WGPUInstance>(instance), &desc);
  }
#endif

  auto set_status(const char *text) -> void
  {
    EM_ASM({ document.getElementById('status').textContent = UTF8ToString($0); }, text);
  }

  auto report(const Error &error) -> void
  {
    set_status(String::format("Failed: {}", error.describe()).c_str());
  }

  auto set_up(iavis::Context context) -> Result<void>
  {
    AU_TRY_DISCARD(context.resize(g_app.width, g_app.height));
    const iavis::Light lights[] = {{
        .position = vec3(3.0f, 6.0f, 3.0f),
        .ambient = filled(0.18f),
        .diffuse = vec3(0.9f, 0.88f, 0.82f),
        .specular = filled(0.6f),
    }};
    AU_TRY_DISCARD(context.set_lights(lights));
    auto scene = AU_TRY(context.create_scene());
    const u8 white[] = {255, 255, 255, 255};
    const auto plain = AU_TRY(scene.create_texture({.width = 1, .height = 1, .texels = white}));
    const auto blue = AU_TRY(scene.create_material({.texture = plain, .color = {0.1f, 0.45f, 0.9f}}));
    const auto gray = AU_TRY(scene.create_material({.texture = plain, .color = {0.4f, 0.43f, 0.5f}}));
    AU_TRY_DISCARD(scene.create_entity(scene.cube_geometry(), gray,
                                       compose(vec3(0.0f, -1.2f, 0.0f), quat(), vec3(8.0f, 0.2f, 8.0f))));
    g_app.cube = AU_TRY(scene.create_entity(scene.cube_geometry(), blue));
    g_app.gui = AU_TRY(iavis::Gui::create(context, {.scale = g_app.scale, .is_mac = g_app.is_mac}));
    g_app.gui->connect_to_page();
    g_app.context = std::move(context);
    g_app.scene = std::move(scene);
    return {};
  }

  auto show_panel() -> void
  {
    ImGui::SetNextWindowPos({16.0f, 16.0f}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({300.0f, 0.0f}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Scene"))
    {
      ImGui::Checkbox("Turn", &g_app.turns);
      ImGui::SliderFloat("Angle", &g_app.angle, 0.0f, 360.0f, "%.0f");
      ImGui::SliderFloat("Distance", &g_app.distance, 3.0f, 20.0f);
      ImGui::ColorEdit3("Background", g_app.background);
      ImGui::Checkbox("Shadows", &g_app.has_shadows);
      ImGui::InputText("Note", g_app.note, sizeof(g_app.note));
      ImGui::Checkbox("Demo window", &g_app.shows_demo);
    }
    ImGui::End();
    if (g_app.shows_demo)
    {
      ImGui::SetNextWindowPos({340.0f, 16.0f}, ImGuiCond_FirstUseEver);
      ImGui::ShowDemoWindow(&g_app.shows_demo);
    }
  }

  auto draw_frame() -> Result<void>
  {
    const f64 now = emscripten_get_now() * 0.001;
    const auto seconds = static_cast<f32>(now - std::exchange(g_app.last_time, now));
    g_app.gui->begin(seconds);
    show_panel();
    if (g_app.turns)
      g_app.angle = std::fmod(g_app.angle + seconds * 30.0f, 360.0f);

    iavis::Context &context = *g_app.context;
    const iavis::Size size = context.screen_size();
    const f32 aspect = static_cast<f32>(size.width) / static_cast<f32>(size.height);
    context.set_projection(
        perspective(Angle::from_degrees(45.0f), aspect, 0.1f, 100.0f, DepthRange::ZeroToOne).value_or(mat4{}));
    context.set_view(look_at(vec3(0.0f, g_app.distance * 0.45f, g_app.distance), vec3(), vec3(0.0f, 1.0f, 0.0f))
                         .value_or(mat4{}));
    context.set_background_color({g_app.background[0], g_app.background[1], g_app.background[2]});
    context.set_has_shadows(g_app.has_shadows);
    const quat rotation = rotation_around(vec3(0.0f, 1.0f, 0.0f), Angle::from_degrees(g_app.angle)).value_or(quat{});
    AU_TRY_DISCARD(g_app.scene->set_entity_transform(g_app.cube, compose(vec3(), rotation, filled(1.6f))));
    AU_TRY_DISCARD(g_app.gui->draw(*g_app.scene));
    return {};
  }
} // namespace

extern "C"
{
  EMSCRIPTEN_KEEPALIVE auto example_resize(u32 width, u32 height, f32 scale) -> void
  {
    g_app.width = width;
    g_app.height = height;
    g_app.scale = scale;
    if (g_app.context.has_value())
    {
      if (const auto resized = g_app.context->resize(width, height); resized.is_err())
        report(resized.unwrap_err());
      g_app.gui->set_scale(scale);
    }
  }

  // For tests/webgl2/gui_input.mjs.
  EMSCRIPTEN_KEEPALIVE auto example_note() -> const char *
  {
    return g_app.note;
  }

  EMSCRIPTEN_KEEPALIVE auto example_angle() -> f32
  {
    return g_app.angle;
  }

  EMSCRIPTEN_KEEPALIVE auto example_has_shadows() -> int
  {
    return g_app.has_shadows;
  }

  // After the first resize.
  EMSCRIPTEN_KEEPALIVE auto example_start(int is_mac, int turns) -> void
  {
    g_app.is_mac = is_mac != 0;
    g_app.turns = turns != 0;
    const iavis::ContextOptions options{
        .app_name = "IAVis GUI",
        .has_validation = true,
        .width = g_app.width,
        .height = g_app.height,
        .surface = {.create = create_canvas_surface, .user_data = const_cast<char *>("#canvas")},
    };
    iavis::Context::create_async(options, [](Result<iavis::Context> context) {
      if (context.is_err())
        return report(context.unwrap_err());
      if (const auto done = set_up(std::move(context.unwrap())); done.is_err())
        return report(done.unwrap_err());
      set_status("");
      g_app.last_time = emscripten_get_now() * 0.001;
      const auto draw = [] {
        if (const auto drawn = draw_frame(); drawn.is_err())
        {
          report(drawn.unwrap_err());
          emscripten_cancel_main_loop();
        }
      };
      emscripten_set_main_loop(draw, 0, false);
    });
  }
}

auto main() -> int
{
  auxid::initialize_main_thread();
  return 0;
}
