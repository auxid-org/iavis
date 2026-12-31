// IAVis: IA Real-Time Visualization Library
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

// The C++17 wrapper: draws in 3D and in 2D off-screen, so it needs a Vulkan driver but no window.

#include <iavis/iavis.hpp>

#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace iavis;

namespace
{
  constexpr std::uint32_t SIZE = 128;

  int failures = 0;

  auto expect(bool ok, const char *what) -> void
  {
    if (ok)
      return;
    std::printf("FAILED: %s\n", what);
    ++failures;
  }

  // The value, or the end of the test with the text of the error.
  template<typename T> auto must(Result<T> result, const char *what)
  {
    if (result.is_err())
    {
      std::printf("FAILED: %s: %s\n", what, result.unwrap_err().describe().c_str());
      std::exit(1);
    }
    return std::move(result).unwrap();
  }

  struct Picture
  {
    std::vector<std::uint8_t> pixels = std::vector<std::uint8_t>(SIZE * SIZE * 4);

    [[nodiscard]] auto at(std::uint32_t x, std::uint32_t y, std::uint32_t channel) const -> int
    {
      return pixels[(y * SIZE + x) * 4 + channel];
    }
  };

  // As another library may have them.
  struct OtherMatrix
  {
    float columns[4][4];
  };

  struct OtherVector
  {
    float x, y, z;
  };

  auto test_3d() -> void
  {
    ContextOptions options;
    options.app_name = "IAVis C++ wrapper";
    options.has_validation = true;
    options.width = options.height = SIZE;
    Context context = must(Context::create(options), "create a context");
    Scene scene = must(context.create_scene(), "create a scene");
    context.set_background_color(Color::black());
    context.set_view(Mat4{});
    context.set_projection(OtherMatrix{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}});

    std::vector<GeometryVertex> vertices(3);
    vertices[0].position = {-1.0f, -1.0f, 0.5f};
    vertices[1].position = {3.0f, -1.0f, 0.5f};
    vertices[2].position = OtherVector{-1.0f, 3.0f, 0.5f};
    const std::uint32_t indices[] = {0, 1, 2};
    const Geometry geometry = must(scene.create_geometry(vertices, indices), "a geometry");
    const std::vector<std::uint8_t> white(4, 255);
    TextureOptions texture_options;
    texture_options.width = texture_options.height = 1;
    texture_options.texels = white;
    MaterialOptions material_options;
    material_options.texture = must(scene.create_texture(texture_options), "a texture");
    material_options.color = Color::green();
    const Material material = must(scene.create_material(material_options), "a material");
    const Entity entity = must(scene.create_entity(geometry, material), "an entity");

    Picture picture;
    expect(must(scene.draw(), "draw"), "it was drawn");
    must(context.read_screen_into(picture.pixels), "read the picture");
    expect(picture.at(64, 64, 1) > 200 && picture.at(64, 64, 0) < 30, "all is green");
    must(scene.update_geometry(geometry, vertices), "the same vertices");
    must(scene.set_entity_transform(entity, Mat4{}), "the same place");
    expect(scene.destroy_entity(entity) && !scene.destroy_entity(entity), "destroy an entity once");

    must(context.set_lights(std::vector<Light>(2)), "two lights");
    context.set_has_shadows(true);
    context.set_shadow_bias(0.1f);
    must(scene.create_entity(scene.cube_geometry()), "a cube");
    must(scene.draw(), "draw with a shadow");
    const auto too_many = context.set_lights(std::vector<Light>(Context::MAX_LIGHT_COUNT + 1));
    expect(too_many.is_err() && too_many.unwrap_err().status() == Status::LimitExceeded, "too many lights");
    expect(scene.load_texture("there-is-no-such-file.png").is_err(), "no such file");
    must(context.resize(SIZE, SIZE / 2), "resize");
    expect(context.screen_size() == Size{SIZE, SIZE / 2}, "the new size");
    expect(Entity{}.is_none() && scene.default_material() != scene.black_material(), "ids");
  }

  auto test_2d() -> void
  {
    constexpr std::uint32_t GREEN = pack_rgba8(0, 255, 0);
    expect(parse_hex_color("#00ff00") == GREEN && !parse_hex_color("green"), "colors");

    Canvas2DOptions options;
    options.has_validation = true;
    options.width = options.height = SIZE;
    Canvas2D canvas = must(Canvas2D::create(options), "create a canvas");
    Canvas2DFrameParams params;
    params.camera.set_viewport(SIZE, SIZE, 1.0f);
    params.has_grid = false;
    params.background[0] = params.background[1] = params.background[2] = 0.0f;
    expect(params.camera.lod_level() == LodLevel::Full && params.camera.visible_bounds().contains(100, 100), "camera");

    Scene2D scene;
    Card2D card;
    card.x = card.y = 10;
    card.w = card.h = 40;
    card.header_rgba = GREEN;
    card.marker_count = 1;
    scene.add_card(card);
    card.x = 80;
    card.marker_start = 1;
    scene.add_card(card);
    Marker2D marker;
    marker.world_x = 50;
    marker.world_y = 30;
    marker.marker_flags = pack_marker_flags(0, true, false);
    scene.add_marker(marker);
    marker.world_x = 80;
    marker.marker_flags = pack_marker_flags(1, false, false);
    expect(marker_owner(marker) == 1, "the owner of a marker");
    scene.add_marker(marker);
    scene.add_connector(0, 1, GREEN);
    must(scene.finalize(), "finalize");

    Picture picture;
    expect(must(canvas.draw(scene, params), "draw a scene"), "it was drawn");
    must(canvas.read_screen_into(picture.pixels), "read the canvas");
    expect(picture.at(30, 30, 1) > 30 && picture.at(65, 30, 1) > 60 && picture.at(30, 100, 1) < 30, "a graph");
    expect(scene.cards().size() == 2 && scene.beziers().size() == 1 && scene.markers().size() == 2, "what is in it");
    expect(scene.pick_card(20, 20) == 0 && scene.pick_marker(80, 30, 3) == 1 && scene.pick_connector(65, 30, 3) == 0,
           "picking");
    expect(scene.cards_in({0, 0, 60, 60}, 100).size() >= 1, "cards in an area");
    expect(!scene.clusters_in({0, 0, 128, 128}, 0.1f, 18.0f, 100).empty(), "clusters");
    scene.select_only(1);
    expect(scene.primary() == 1 && scene.selection().size() == 1, "selection");
    const auto hidden = scene.hide_card(0);
    expect(hidden && hidden->size() == 1 && !scene.hide_card(0), "hide a card once");
    expect(scene.restore_card(0) && scene.restore_connector(hidden->front()), "restore it");
    expect(scene.move_card(0, 10, 80) && scene.beziers().data()[0].y0 == 100.0f, "the connector follows");

    std::vector<Primitive2D> primitives(1);
    primitives[0].w = primitives[0].h = SIZE;
    primitives[0].fill_rgba = GREEN;
    primitives[0].params = pack_primitive_params(ShapeKind2D::RoundedRect);
    DirtyPatches2D dirty;
    dirty.primitives.push_back(0);
    Canvas2DSceneData data;
    data.primitives = primitives;
    std::vector<GlyphQuad> glyphs;
    append_text("Text", 5, 5, {}, glyphs);
    expect(glyphs.size() == 4 && measure_text("Text", 14) > 10, "letters");
    params.glyphs = glyphs;
    params.overlay_wire = OverlayWire2D{};
    expect(must(canvas.draw(data, dirty, params), "draw lists") && dirty.primitives.empty(), "nothing is dirty");
    must(canvas.read_screen_into(picture.pixels), "read the canvas");
    expect(picture.at(64, 64, 1) > 200, "a green box");
    must(canvas.resize(SIZE / 2, SIZE), "resize");
    expect(canvas.screen_size() == Size{SIZE / 2, SIZE}, "the new size");
    Canvas2D moved = std::move(canvas);
    must(moved.draw(scene, params), "a canvas can move");
  }
} // namespace

auto main() -> int
{
  if (const auto context = Context::create(); context.is_err())
  {
    std::printf("skipped, there is no Vulkan driver: %s\n", context.unwrap_err().describe().c_str());
    return 77;
  }
  test_3d();
  test_2d();
  if (failures == 0)
    std::printf("All tests of the C++ wrapper passed\n");
  return failures == 0 ? 0 : 1;
}
