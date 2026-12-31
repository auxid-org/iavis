/*
 * IAVis: IA Real-Time Visualization Library
 *
 * Copyright (C) 2026 I-A-S (ias@iasoft.dev)
 * Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
 *
 * This source code is licensed under the Apache License, Version 2.0.
 * A copy of this license is included in the LICENSE file at the root of this project,
 * and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.
 */

/* Uses the functions of iavis.h, right and wrong. Draws off-screen, so it needs a Vulkan driver but no window. */

#include <iavis/iavis.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

#define SIZE 128

static int failures = 0;
static uint8_t picture[SIZE * SIZE * 4];

static void expect(bool ok, const char *what)
{
  if (!ok)
  {
    printf("FAILED: %s\n", what);
    ++failures;
  }
}

/* A call that must work. Prints the text of the error, and frees it. */
static bool works(IavisStatus status, IavisError **error, const char *what)
{
  if (status == IAVIS_STATUS_OK && *error == NULL)
    return true;
  printf("FAILED: %s: %s: %s\n", what, iavis_status_name(status), iavis_error_get_message(*error).data);
  iavis_error_destroy(*error);
  *error = NULL;
  ++failures;
  return false;
}

/* A call that must fail with a text. Takes the address of the error, because a compiler may read the arguments before
 * the call that sets it. */
static void fails(IavisStatus status, IavisError **error, const char *what)
{
  const IavisText text = iavis_error_get_message(*error);
  expect(status != IAVIS_STATUS_OK && iavis_error_get_status(*error) == status, what);
  expect(text.size > 0 && text.size == strlen(text.data), what);
  iavis_error_destroy(*error);
  *error = NULL;
}

static const uint8_t *pixel(int x, int y)
{
  return picture + (y * SIZE + x) * 4;
}

static bool is_dark(int x, int y)
{
  const uint8_t *p = pixel(x, y);
  return p[0] < 30 && p[1] < 30 && p[2] < 30;
}

static void draw_scene(IavisContext *context, IavisScene *scene)
{
  bool is_drawn = false;
  IavisError *error = NULL;
  works(iavis_scene_draw(scene, &is_drawn, &error), &error, "draw");
  expect(is_drawn, "something was drawn");
  works(iavis_context_read_screen(context, picture, sizeof(picture), &error), &error, "read the picture");
}

static void test_3d(void)
{
  static const float corners[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
  static const uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
  static const uint8_t blue[4] = {0, 0, 255, 255};
  IavisContextOptions options = iavis_context_options_init();
  IavisTextureOptions texture_options = iavis_texture_options_init();
  IavisMaterialOptions material_options = iavis_material_options_init();
  IavisMat4 matrix = iavis_mat4_identity();
  IavisLight lights[IAVIS_MAX_LIGHT_COUNT + 1];
  IavisGeometryVertex vertices[4];
  const IavisColor black = {0, 0, 0};
  IavisContext *context = NULL;
  IavisScene *scene = NULL;
  IavisGeometry geometry;
  IavisTexture texture;
  IavisMaterial material;
  IavisEntity entity;
  IavisError *error = NULL;
  int i;

  options.app_name = "IAVis C API";
  options.has_validation = true;
  options.width = options.height = SIZE;
  if (!works(iavis_context_create(&options, &context, &error), &error, "create a context") ||
      !works(iavis_scene_create(context, &scene, &error), &error, "create a scene"))
    return;
  iavis_context_set_background_color(context, black);

  /* A square in the middle, in the space of the screen. */
  for (i = 0; i < 4; ++i)
  {
    memset(&vertices[i], 0, sizeof(vertices[i]));
    vertices[i].position.x = corners[i][0] * 0.5f;
    vertices[i].position.y = corners[i][1] * 0.5f;
    vertices[i].position.z = 0.5f;
    vertices[i].normal.z = 1.0f;
  }
  works(iavis_scene_create_geometry(scene, vertices, 4, indices, 6, &geometry, &error), &error, "a geometry");
  texture_options.width = texture_options.height = 1;
  texture_options.texels = blue;
  texture_options.size = sizeof(blue);
  works(iavis_scene_create_texture(scene, &texture_options, &texture, &error), &error, "a texture");
  material_options.texture = texture;
  works(iavis_scene_create_material(scene, &material_options, &material, &error), &error, "a material");
  works(iavis_scene_create_entity(scene, geometry, material, NULL, &entity, &error), &error, "an entity");
  iavis_context_set_view(context, &matrix);
  iavis_context_set_projection(context, &matrix);
  draw_scene(context, scene);
  expect(pixel(SIZE / 2, SIZE / 2)[2] > 200 && pixel(SIZE / 2, SIZE / 2)[0] < 30, "a blue square");
  expect(is_dark(4, 4), "nothing around it");

  /* It moves, bends, and goes. */
  matrix.values[12] = 5.0f;
  works(iavis_scene_set_entity_transform(scene, entity, &matrix, &error), &error, "move");
  draw_scene(context, scene);
  expect(is_dark(SIZE / 2, SIZE / 2), "the square is not there any more");
  works(iavis_scene_set_entity_transform(scene, entity, NULL, &error), &error, "move back");
  for (i = 0; i < 4; ++i)
    vertices[i].position.x = corners[i][0];
  works(iavis_scene_update_geometry(scene, geometry, vertices, 4, &error), &error, "bend");
  draw_scene(context, scene);
  expect(!is_dark(4, SIZE / 2), "it is wider now");
  expect(iavis_scene_destroy_entity(scene, entity) && !iavis_scene_destroy_entity(scene, entity), "destroy once");
  draw_scene(context, scene);
  expect(is_dark(SIZE / 2, SIZE / 2), "nothing is left");

  expect(iavis_scene_get_cube_geometry(scene).value != 0 && iavis_scene_get_quad_geometry(scene).value != 0, "shapes");
  expect(iavis_scene_get_sphere_geometry(scene).value != iavis_scene_get_cylinder_geometry(scene).value, "shapes");
  expect(iavis_scene_get_default_texture(scene).value != iavis_scene_get_black_texture(scene).value, "textures");
  expect(iavis_scene_get_default_material(scene).value != iavis_scene_get_black_material(scene).value, "materials");
  for (i = 0; i < IAVIS_MAX_LIGHT_COUNT + 1; ++i)
    lights[i] = iavis_light_init();
  works(iavis_context_set_lights(context, lights, IAVIS_MAX_LIGHT_COUNT, &error), &error, "lights");
  iavis_context_set_has_shadows(context, true);
  iavis_context_set_shadow_bias(context, 0.1f);
  works(iavis_scene_create_entity(scene, iavis_scene_get_cube_geometry(scene), material, NULL, &entity, &error), &error,
        "a cube");
  draw_scene(context, scene);

  /* Mistakes. */
  fails(iavis_context_set_lights(context, lights, IAVIS_MAX_LIGHT_COUNT + 1, &error), &error, "too many lights");
  fails(iavis_scene_create_geometry(scene, vertices, 3, indices, 6, &geometry, &error), &error, "a wrong index");
  expect(geometry.value == 0, "no geometry after a failure");
  fails(iavis_scene_create_geometry(scene, NULL, 4, indices, 6, &geometry, &error), &error, "no vertices");
  fails(iavis_scene_load_texture(scene, "there-is-no-such-file.png", true, &texture, &error), &error, "no such file");
  texture_options.size = 3;
  fails(iavis_scene_create_texture(scene, &texture_options, &texture, &error), &error, "too few texels");
  texture_options.struct_size = 0;
  fails(iavis_scene_create_texture(scene, &texture_options, &texture, &error), &error, "options without their size");
  fails(iavis_scene_update_geometry(scene, iavis_scene_get_cube_geometry(scene), vertices, 4, &error), &error,
        "a shape of the scene");
  fails(iavis_context_read_screen(context, picture, 4, &error), &error, "too little room");
  fails(iavis_context_create(&options, NULL, &error), &error, "no place for the context");
  fails(iavis_scene_draw(NULL, NULL, &error), &error, "no scene");

  works(iavis_context_resize(context, SIZE / 2, SIZE, &error), &error, "resize");
  expect(iavis_context_get_screen_size(context).width == SIZE / 2, "the new size");
  /* The scene goes on without its context. */
  iavis_context_destroy(context);
  works(iavis_scene_draw(scene, NULL, &error), &error, "draw without the context");
  iavis_scene_destroy(scene);
}

static IavisCard2D card_at(float x, float y, uint32_t marker)
{
  IavisCard2D card;
  memset(&card, 0, sizeof(card));
  card.x = x;
  card.y = y;
  card.w = card.h = 40;
  card.header_rgba = iavis_pack_rgba8(255, 0, 0, 255);
  card.marker_start = marker;
  card.marker_count = 1;
  return card;
}

static IavisMarker2D marker_at(float x, float y, uint32_t card, bool is_right)
{
  IavisMarker2D marker;
  marker.world_x = x;
  marker.world_y = y;
  marker.rgba = iavis_pack_rgba8(0, 255, 0, 255);
  marker.marker_flags = iavis_pack_marker_flags(card, is_right, false);
  return marker;
}

static void draw_canvas(IavisCanvas2D *canvas, const IavisCanvas2DSceneData *data, IavisCanvas2DFrameParams *params)
{
  bool is_drawn = false;
  IavisError *error = NULL;
  works(iavis_canvas2d_draw(canvas, data, params, &is_drawn, &error), &error, "draw a canvas");
  expect(is_drawn, "the canvas was drawn");
  works(iavis_canvas2d_read_screen(canvas, picture, sizeof(picture), &error), &error, "read the canvas");
}

static void test_values(void)
{
  IavisCamera2D camera = iavis_camera2d_init();
  IavisTextOptions options = iavis_text_options_init();
  const IavisAabb2D area = {0, 0, 1000, 500};
  IavisGlyphQuad glyphs[8];
  uint32_t rgba = 1;
  float x = 10, y = 20;

  expect(iavis_parse_hex_color("#f80", &rgba) && rgba == iavis_pack_rgba8(255, 136, 0, 255), "a color");
  expect(!iavis_parse_hex_color("#ggg", &rgba) && rgba == 0 && !iavis_parse_hex_color(NULL, NULL), "not a color");
  expect((iavis_pack_primitive_params(IAVIS_SHAPE_KIND2D_RING, 3, 1.0f, false) & 0xF) == IAVIS_SHAPE_KIND2D_RING,
         "the parameters of a primitive");
  expect(iavis_with_card_shape(1, IAVIS_CARD_SHAPE2D_NOTE) == 0x801u, "the shape of a card");

  iavis_camera2d_set_viewport(&camera, 200, 100, 1);
  iavis_camera2d_zoom_at(&camera, 10, 20, 2);
  iavis_camera2d_screen_to_world(&camera, &x, &y);
  expect(fabsf(x - 10) < 0.01f && fabsf(y - 20) < 0.01f, "what is at the pointer stays there");
  iavis_camera2d_world_to_screen(&camera, &x, &y);
  expect(fabsf(x - 10) < 0.01f && fabsf(y - 20) < 0.01f, "and back");
  iavis_camera2d_pan(&camera, 5, 5);
  iavis_camera2d_fit(&camera, &area, 0);
  expect(iavis_camera2d_get_visible_bounds(&camera, 0).max_x >= 999, "everything is visible");
  expect(iavis_camera2d_get_lod_level(&camera) == IAVIS_LOD_LEVEL_SIMPLE, "less to draw from far away");

  expect(iavis_measure_text("wide", 20) > iavis_measure_text("i", 20), "the width of a text");
  options.align = 99;
  expect(iavis_layout_text("a b", 0, 0, &options, glyphs, 8) == 2, "a space is no letter");
  expect(iavis_layout_text("a long text", 0, 0, NULL, glyphs, 3) == 3, "no more than there is room for");
  expect(iavis_layout_text(NULL, 0, 0, NULL, glyphs, 8) == 0 && iavis_layout_text("a", 0, 0, NULL, NULL, 8) == 0,
         "no text");
}

static void test_2d(void)
{
  IavisCanvas2DOptions options = iavis_canvas2d_options_init();
  IavisCanvas2DSceneData data = iavis_canvas2d_scene_data_init();
  IavisCanvas2DFrameParams params = iavis_canvas2d_frame_params_init();
  IavisOverlayWire2D wire = {10, 110, 110, 110, 0xFF00FF00u, false};
  IavisAabb2D area = {0, 0, SIZE, SIZE};
  IavisCanvas2D *canvas = NULL;
  IavisScene2D *scene = NULL;
  IavisCluster2D clusters[4];
  IavisPrimitive2D primitives[3];
  IavisGlyphQuad glyphs[8];
  IavisCard2D card = card_at(10, 10, 0);
  IavisMarker2D marker = marker_at(50, 30, 0, true);
  IavisError *error = NULL;
  uint32_t found[4] = {9, 9, 9, 9};
  uint32_t count = 0;
  const uint32_t second = 1;

  options.has_validation = true;
  options.width = options.height = SIZE;
  if (!works(iavis_canvas2d_create(&options, &canvas, &error), &error, "create a canvas") ||
      !works(iavis_scene2d_create(&scene, &error), &error, "create a graph"))
    return;
  expect(iavis_scene2d_add_card(scene, &card) == 0, "the first card");
  fails(iavis_scene2d_finalize(scene, &error), &error, "its marker is missing");
  expect(iavis_scene2d_pick_card(scene, 20, 20) == IAVIS_INVALID_INDEX && !iavis_scene2d_move_card(scene, 0, 1, 1, 0),
         "not finalized");
  iavis_scene2d_add_marker(scene, &marker);
  marker = marker_at(80, 30, 1, false);
  iavis_scene2d_add_marker(scene, &marker);
  card = card_at(80, 10, 1);
  expect(iavis_scene2d_add_card(scene, &card) == 1, "the second card");
  expect(iavis_scene2d_add_connector(scene, 0, 1, 0xFF00FF00u, 0) == 0, "a connector");
  expect(iavis_scene2d_add_connector(scene, 0, 7, 0, 0) == IAVIS_INVALID_INDEX, "no such marker");
  works(iavis_scene2d_finalize(scene, &error), &error, "finalize");
  expect(iavis_scene2d_get_cards(scene, &count) != NULL && count == 2, "two cards");
  expect(iavis_scene2d_get_markers(scene, &count)[1].world_x == 80 && count == 2, "two markers");
  expect(iavis_scene2d_get_connectors(scene, &count)[0].x1 == 80 && count == 1, "one connector");

  params.camera.viewport_w = params.camera.viewport_h = SIZE;
  params.has_grid = false;
  params.background[0] = params.background[1] = params.background[2] = 0;
  data.scene = scene;
  draw_canvas(canvas, &data, &params);
  expect(!is_dark(30, 30) && !is_dark(100, 30) && pixel(65, 30)[1] > 60, "two cards and a connector");
  expect(is_dark(30, 100), "nothing below");

  expect(iavis_scene2d_pick_card(scene, 20, 20) == 0, "pick a card");
  expect(iavis_scene2d_pick_marker(scene, 79, 31, 5) == 1, "pick a marker");
  expect(iavis_scene2d_pick_connector(scene, 65, 31, 5) == 0, "pick a connector");
  expect(iavis_scene2d_get_cards_in(scene, &area, found, 4) == 2 && found[2] == 9, "cards in an area");
  expect(iavis_scene2d_get_cards_in(scene, &area, found, 1) == 1, "no more than there is room for");
  expect(iavis_scene2d_get_connectors_of(scene, 1, found, 4) == 1 && found[0] == 0, "connectors of a card");

  expect(iavis_scene2d_move_card(scene, 0, 10, 80, 5) && !iavis_scene2d_move_card(scene, 9, 0, 0, 5), "move a card");
  expect(iavis_scene2d_get_connectors(scene, NULL)[0].y0 == 100, "the connector follows");
  expect(iavis_scene2d_resize_card(scene, 0, 30, 30, 5) && !iavis_scene2d_resize_card(scene, 0, 30, 30, 5), "resize");
  iavis_scene2d_select_only(scene, 0);
  iavis_scene2d_toggle_selected(scene, 1);
  expect(iavis_scene2d_get_selection(scene, &count)[0] == 0 && count == 2, "two are selected");
  expect(iavis_scene2d_get_primary(scene) == 1, "the last one");
  expect(iavis_scene2d_set_card_look(scene, 0, 0xFFFF0000u, IAVIS_CARD_FLAG_HIDDEN), "another color");
  expect(iavis_scene2d_get_cards(scene, NULL)[0].flags == IAVIS_CARD_FLAG_SELECTED, "still selected, and not hidden");
  draw_canvas(canvas, &data, &params);
  expect(is_dark(30, 30) && !is_dark(25, 95), "the card has moved");

  expect(iavis_scene2d_hide_card(scene, 0, 6) && !iavis_scene2d_hide_card(scene, 0, 6), "hide a card once");
  draw_canvas(canvas, &data, &params);
  expect(is_dark(25, 95), "it is hidden");
  expect(!iavis_scene2d_restore_connector(scene, 0) && iavis_scene2d_restore_card(scene, 0, 7), "restore the card");
  expect(iavis_scene2d_restore_connector(scene, 0) && iavis_scene2d_hide_connector(scene, 0), "and its connector");
  expect(iavis_scene2d_rebuild_if_due(scene, false, 1000000000u), "a rebuild when nothing happens");
  card.marker_start = 5;
  expect(iavis_scene2d_add_card(scene, &card) == IAVIS_INVALID_INDEX, "a card without its marker");
  expect(iavis_scene2d_get_clusters_in(scene, &area, 0.1f, 18, clusters, 4) >= 1, "clusters");
  iavis_scene2d_clear(scene);
  expect(iavis_scene2d_get_cards(scene, &count) == NULL && count == 0, "empty again");

  /* Lists of its own. Only one of them says that it has changed. */
  data = iavis_canvas2d_scene_data_init();
  data.generation = 1000; /* everything is new */
  memset(primitives, 0, sizeof(primitives));
  primitives[0].x = 10;
  primitives[1].x = 70;
  primitives[0].y = primitives[1].y = 10;
  primitives[0].w = primitives[0].h = primitives[1].w = primitives[1].h = 40;
  primitives[0].fill_rgba = primitives[1].fill_rgba = 0xFF00FF00u;
  data.primitives = primitives;
  data.primitive_count = 2;
  draw_canvas(canvas, &data, &params);
  expect(pixel(30, 30)[1] > 150 && pixel(90, 30)[1] > 150, "two boxes");
  primitives[0].fill_rgba = primitives[1].fill_rgba = 0;
  data.changed_primitives = &second;
  data.changed_primitive_count = 1;
  draw_canvas(canvas, &data, &params);
  expect(pixel(30, 30)[1] > 150 && is_dark(90, 30), "only the second one has changed");

  /* A list that does not start at a multiple of 16. */
  memmove((char *) primitives + 4, primitives, 2 * sizeof(primitives[0]));
  data.primitives = (const IavisPrimitive2D *) (const void *) ((const char *) primitives + 4);
  data.changed_primitives = NULL;
  data.changed_primitive_count = 0;
  data.generation = 1;
  params.overlay_wire = &wire;
  params.glyphs = glyphs;
  params.glyph_count = iavis_layout_text("HHHH", 10, 90, NULL, glyphs, 8);
  draw_canvas(canvas, &data, &params);
  expect(is_dark(30, 30) && pixel(60, 110)[1] > 60, "everything is new, and there is a wire");
  iavis_canvas2d_is_screen_bgr(canvas);

  params.lod = 7;
  fails(iavis_canvas2d_draw(canvas, NULL, &params, NULL, &error), &error, "an unknown level of detail");
  works(iavis_canvas2d_draw(canvas, NULL, NULL, NULL, &error), &error, "an empty canvas");
  works(iavis_canvas2d_resize(canvas, SIZE, SIZE / 2, &error), &error, "resize the canvas");
  expect(iavis_canvas2d_get_screen_size(canvas).height == SIZE / 2, "the new size of the canvas");
  iavis_scene2d_destroy(scene);
  iavis_canvas2d_destroy(canvas);
}

static void test_null(void)
{
  const IavisGeometry geometry = {1};
  IavisCanvas2D *canvas = NULL;
  uint32_t count = 7;

  iavis_context_destroy(NULL);
  iavis_context_set_view(NULL, NULL);
  iavis_scene_destroy(NULL);
  iavis_scene2d_destroy(NULL);
  iavis_scene2d_clear(NULL);
  iavis_scene2d_select_only(NULL, 0);
  iavis_canvas2d_destroy(NULL);
  iavis_error_destroy(NULL);
  iavis_camera2d_pan(NULL, 1, 1);
  expect(!iavis_scene_destroy_geometry(NULL, geometry) && iavis_scene_get_cube_geometry(NULL).value == 0, "no scene");
  expect(iavis_scene2d_get_cards(NULL, &count) == NULL && count == 0, "no graph");
  expect(iavis_scene2d_get_primary(NULL) == IAVIS_INVALID_INDEX && !iavis_canvas2d_is_screen_bgr(NULL), "none");
  expect(iavis_canvas2d_draw(NULL, NULL, NULL, NULL, NULL) == IAVIS_STATUS_INVALID_ARGUMENT, "no canvas");
  expect(iavis_canvas2d_create(NULL, NULL, NULL) == IAVIS_STATUS_INVALID_ARGUMENT && canvas == NULL, "no place");
}

/* A machine without a Vulkan driver cannot draw, which is no mistake of this library. */
static bool has_driver(void)
{
  IavisContextOptions options = iavis_context_options_init();
  IavisContext *context = NULL;
  IavisError *error = NULL;
  const bool is_there = iavis_context_create(&options, &context, &error) == IAVIS_STATUS_OK;
  if (!is_there)
    printf("skipped what draws: %s\n", iavis_error_get_message(error).data);
  iavis_error_destroy(error);
  iavis_context_destroy(context);
  return is_there;
}

int main(void)
{
  expect(iavis_version() == IAVIS_HEADER_VERSION, "version");
  expect(iavis_check_version(IAVIS_HEADER_VERSION) == IAVIS_STATUS_OK, "the same version fits");
  expect(iavis_check_version(IAVIS_MAKE_VERSION(1023, 0, 0)) != IAVIS_STATUS_OK, "another one does not");
  iavis_set_panic_hook(NULL);
  test_values();
  test_null();
  if (!has_driver())
    return failures == 0 ? 77 : 1;
  test_3d();
  test_2d();
  if (failures == 0)
    printf("All tests of the C API passed\n");
  return failures == 0 ? 0 : 1;
}
