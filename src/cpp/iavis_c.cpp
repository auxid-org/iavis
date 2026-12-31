// IAVis: IA Real-Time Visualization Library
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

#include <iavis/iavis.h>

#include <auxid/macros.hpp>
#include <auxid/validator.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <utility>

import auxid;
import auxid.capi;
import iaghi;
import iamath;
import iavis;
import iavis.canvas2d;

AU_PROFILE(trusted, "the border to C: it checks every pointer for null, and believes what iavis.h asks of the caller, "
                    "such as that a list has as many elements as its count says");

namespace capi = au::capi;
using au::Status;

struct IavisError
{
  Status status;
  au::String message;
};

struct IavisContext
{
  iavis::Context value;
};

struct IavisScene
{
  iavis::Scene value;
};

struct IavisCanvas2D
{
  iavis::Canvas2D value;
};

struct IavisScene2D
{
  iavis::Scene2D value{};
  // The module leaves it to the caller that all indexes are right. Here that is checked, and only once everything is
  // in.
  bool is_finalized = false;
};

namespace
{
  static_assert(static_cast<au::i32>(Status::Ok) == IAVIS_STATUS_OK);
  static_assert(static_cast<au::i32>(Status::InvalidArgument) == IAVIS_STATUS_INVALID_ARGUMENT);
  static_assert(static_cast<au::i32>(Status::OutOfMemory) == IAVIS_STATUS_OUT_OF_MEMORY);
  static_assert(static_cast<au::i32>(Status::IoError) == IAVIS_STATUS_IO_ERROR);
  static_assert(static_cast<au::i32>(Status::Unsupported) == IAVIS_STATUS_UNSUPPORTED);
  static_assert(static_cast<au::i32>(Status::ParseError) == IAVIS_STATUS_PARSE_ERROR);
  static_assert(static_cast<au::i32>(Status::LimitExceeded) == IAVIS_STATUS_LIMIT_EXCEEDED);
  static_assert(static_cast<au::i32>(Status::ValidationFailed) == IAVIS_STATUS_VALIDATION_FAILED);
  static_assert(static_cast<au::i32>(Status::Cancelled) == IAVIS_STATUS_CANCELLED);
  static_assert(static_cast<au::i32>(Status::Internal) == IAVIS_STATUS_INTERNAL);
  static_assert(static_cast<au::i32>(Status::NotFound) == IAVIS_STATUS_NOT_FOUND);
  static_assert(static_cast<au::i32>(Status::Timeout) == IAVIS_STATUS_TIMEOUT);
  static_assert(static_cast<au::i32>(Status::Closed) == IAVIS_STATUS_CLOSED);
  static_assert(static_cast<au::i32>(Status::PermissionDenied) == IAVIS_STATUS_PERMISSION_DENIED);
  static_assert(static_cast<au::i32>(Status::AlreadyExists) == IAVIS_STATUS_ALREADY_EXISTS);
  static_assert(static_cast<au::i32>(Status::InvalidState) == IAVIS_STATUS_INVALID_STATE);
  static_assert(static_cast<au::i32>(Status::Failed) == IAVIS_STATUS_FAILED);

  auto report(const au::Error &error, IavisError **out_error) -> IavisStatus
  {
    const Status status = error.status();
    if (out_error != nullptr)
      *out_error = capi::make_handle<IavisError>(
          IavisError{status, error.message.has_value() ? error.message->clone() : error.describe()});
    return static_cast<IavisStatus>(status);
  }

  // Every function starts with this, so that nobody reads what was there before.
  template<typename T> auto clear(T *out) -> void
  {
    if (out != nullptr)
      *out = T{};
  }

  auto null_argument(au::StringView name, IavisError **out_error) -> IavisStatus
  {
    return report(au::Error::with_status(Status::InvalidArgument, au::String::format("{} is NULL", name)), out_error);
  }

  // Gives the value to the caller in a handle, or reports the error.
  template<typename Handle, typename Value>
  auto hand_over(au::Result<Value> &&result, Handle **out, IavisError **out_error) -> IavisStatus
  {
    if (result.is_err())
      return report(result.unwrap_err(), out_error);
    *out = capi::make_handle<Handle>(std::move(result).unwrap());
    return IAVIS_STATUS_OK;
  }

  [[maybe_unused]] auto text_of(const char *text) -> au::StringView
  {
    return text == nullptr ? au::StringView() : au::StringView(text);
  }

  // The library logs, and only threads that Auxid knows have a logger. The threads of a C program are set up here,
  // once.
  auto prepare_thread() -> void
  {
    thread_local bool is_ready = false;
    if (is_ready)
      return;
    is_ready = true;
    if (!au::auxid::is_thread_initialized())
      au::auxid::initialize_worker_thread();
  }

  static_assert(sizeof(IavisCard2D) == sizeof(iavis::Card2D) && std::is_trivially_copyable_v<iavis::Card2D>);
  static_assert(offsetof(IavisCard2D, h) == offsetof(iavis::Card2D, h) &&
                offsetof(IavisCard2D, header_rgba) == offsetof(iavis::Card2D, header_rgba) &&
                offsetof(IavisCard2D, flags) == offsetof(iavis::Card2D, flags) &&
                offsetof(IavisCard2D, marker_start) == offsetof(iavis::Card2D, marker_start) &&
                offsetof(IavisCard2D, marker_count) == offsetof(iavis::Card2D, marker_count));
  static_assert(sizeof(IavisMarker2D) == sizeof(iavis::Marker2D) && std::is_trivially_copyable_v<iavis::Marker2D>);
  static_assert(offsetof(IavisMarker2D, world_y) == offsetof(iavis::Marker2D, world_y) &&
                offsetof(IavisMarker2D, rgba) == offsetof(iavis::Marker2D, rgba) &&
                offsetof(IavisMarker2D, marker_flags) == offsetof(iavis::Marker2D, marker_flags));
  static_assert(sizeof(IavisBezier2D) == sizeof(iavis::Bezier2D) && std::is_trivially_copyable_v<iavis::Bezier2D>);
  static_assert(offsetof(IavisBezier2D, y1) == offsetof(iavis::Bezier2D, y1) &&
                offsetof(IavisBezier2D, rgba) == offsetof(iavis::Bezier2D, rgba) &&
                offsetof(IavisBezier2D, src_card) == offsetof(iavis::Bezier2D, src_card) &&
                offsetof(IavisBezier2D, dst_card) == offsetof(iavis::Bezier2D, dst_card) &&
                offsetof(IavisBezier2D, flags) == offsetof(iavis::Bezier2D, flags));
  static_assert(sizeof(IavisPrimitive2D) == sizeof(iavis::Primitive2D) &&
                std::is_trivially_copyable_v<iavis::Primitive2D>);
  static_assert(offsetof(IavisPrimitive2D, h) == offsetof(iavis::Primitive2D, h) &&
                offsetof(IavisPrimitive2D, fill_rgba) == offsetof(iavis::Primitive2D, fill_rgba) &&
                offsetof(IavisPrimitive2D, border_rgba) == offsetof(iavis::Primitive2D, border_rgba) &&
                offsetof(IavisPrimitive2D, params) == offsetof(iavis::Primitive2D, params) &&
                offsetof(IavisPrimitive2D, z_order) == offsetof(iavis::Primitive2D, z_order));
  static_assert(sizeof(IavisCluster2D) == sizeof(iavis::Cluster2D) && std::is_trivially_copyable_v<iavis::Cluster2D>);
  static_assert(offsetof(IavisCluster2D, max_y) == offsetof(iavis::Cluster2D, max_y) &&
                offsetof(IavisCluster2D, avg_rgba) == offsetof(iavis::Cluster2D, avg_rgba) &&
                offsetof(IavisCluster2D, item_count) == offsetof(iavis::Cluster2D, item_count) &&
                offsetof(IavisCluster2D, density) == offsetof(iavis::Cluster2D, density));
  static_assert(sizeof(IavisGlyphQuad) == sizeof(iavis::GlyphQuad) && std::is_trivially_copyable_v<iavis::GlyphQuad>);
  static_assert(offsetof(IavisGlyphQuad, h) == offsetof(iavis::GlyphQuad, h) &&
                offsetof(IavisGlyphQuad, uv_min) == offsetof(iavis::GlyphQuad, uv_min) &&
                offsetof(IavisGlyphQuad, uv_max) == offsetof(iavis::GlyphQuad, uv_max) &&
                offsetof(IavisGlyphQuad, rgba) == offsetof(iavis::GlyphQuad, rgba) &&
                offsetof(IavisGlyphQuad, owner_id) == offsetof(iavis::GlyphQuad, owner_id));
  static_assert(sizeof(IavisGeometryVertex) == sizeof(iavis::GeometryVertex) &&
                offsetof(IavisGeometryVertex, u) == offsetof(iavis::GeometryVertex, u) &&
                offsetof(IavisGeometryVertex, normal) == offsetof(iavis::GeometryVertex, normal) &&
                offsetof(IavisGeometryVertex, v) == offsetof(iavis::GeometryVertex, v));
  static_assert(alignof(IavisGeometryVertex) == alignof(iavis::GeometryVertex));
  static_assert(sizeof(IavisMat4) == sizeof(iamath::mat4) && std::is_trivially_copyable_v<iamath::mat4>);
  static_assert(IAVIS_INVALID_INDEX == iavis::INVALID_INDEX);
  static_assert(IAVIS_MAX_LIGHT_COUNT == iavis::Context::MAX_LIGHT_COUNT);
  static_assert(IAVIS_CARD_FLAG_RECESSED_SLOT == iavis::CARD_FLAG_RECESSED_SLOT);
  static_assert(IAVIS_CARD_FLAG_ERROR == iavis::CARD_FLAG_ERROR);
  static_assert(IAVIS_CARD_FLAG_SELECTED == iavis::CARD_FLAG_SELECTED);
  static_assert(IAVIS_CARD_FLAG_HIDDEN == iavis::CARD_FLAG_HIDDEN);
  static_assert(IAVIS_CARD_SHAPE_SHIFT == iavis::CARD_SHAPE_SHIFT && IAVIS_CARD_SHAPE_MASK == iavis::CARD_SHAPE_MASK);
  static_assert(IAVIS_MARKER_FLAG_RIGHT == iavis::MARKER_FLAG_RIGHT);
  static_assert(IAVIS_MARKER_FLAG_CHEVRON == iavis::MARKER_FLAG_CHEVRON);
  static_assert(IAVIS_MARKER_FLAG_CONNECTED == iavis::MARKER_FLAG_CONNECTED);
  static_assert(IAVIS_MARKER_OWNER_SHIFT == iavis::MARKER_OWNER_SHIFT);
  static_assert(IAVIS_BEZIER_FLAG_HIGHLIGHT == iavis::BEZIER_FLAG_HIGHLIGHT);
  static_assert(IAVIS_BEZIER_FLAG_HIDDEN == iavis::BEZIER_FLAG_HIDDEN);
  static_assert(IAVIS_BEZIER_FLAG_RAIL == iavis::BEZIER_FLAG_RAIL);

  static_assert(static_cast<int>(iavis::LodLevel::Full) == IAVIS_LOD_LEVEL_FULL);
  static_assert(static_cast<int>(iavis::LodLevel::Simple) == IAVIS_LOD_LEVEL_SIMPLE);
  static_assert(static_cast<int>(iavis::LodLevel::Clusters) == IAVIS_LOD_LEVEL_CLUSTERS);
  static_assert(static_cast<int>(iavis::TextAlign::Left) == IAVIS_TEXT_ALIGN_LEFT);
  static_assert(static_cast<int>(iavis::TextAlign::Right) == IAVIS_TEXT_ALIGN_RIGHT);
  static_assert(static_cast<int>(iavis::TextAlign::Center) == IAVIS_TEXT_ALIGN_CENTER);
  static_assert(static_cast<int>(iavis::CardShape2D::Panel) == IAVIS_CARD_SHAPE2D_PANEL);
  static_assert(static_cast<int>(iavis::CardShape2D::Soft) == IAVIS_CARD_SHAPE2D_SOFT);
  static_assert(static_cast<int>(iavis::CardShape2D::Chamfer) == IAVIS_CARD_SHAPE2D_CHAMFER);
  static_assert(static_cast<int>(iavis::CardShape2D::Tag) == IAVIS_CARD_SHAPE2D_TAG);
  static_assert(static_cast<int>(iavis::CardShape2D::Subroutine) == IAVIS_CARD_SHAPE2D_SUBROUTINE);
  static_assert(static_cast<int>(iavis::CardShape2D::RoundLeft) == IAVIS_CARD_SHAPE2D_ROUND_LEFT);
  static_assert(static_cast<int>(iavis::CardShape2D::RoundRight) == IAVIS_CARD_SHAPE2D_ROUND_RIGHT);
  static_assert(static_cast<int>(iavis::CardShape2D::Folder) == IAVIS_CARD_SHAPE2D_FOLDER);
  static_assert(static_cast<int>(iavis::CardShape2D::Note) == IAVIS_CARD_SHAPE2D_NOTE);
  static_assert(static_cast<int>(iavis::ShapeKind2D::RoundedRect) == IAVIS_SHAPE_KIND2D_ROUNDED_RECT);
  static_assert(static_cast<int>(iavis::ShapeKind2D::Circle) == IAVIS_SHAPE_KIND2D_CIRCLE);
  static_assert(static_cast<int>(iavis::ShapeKind2D::Ring) == IAVIS_SHAPE_KIND2D_RING);
  static_assert(static_cast<int>(iavis::ShapeKind2D::ChevronRight) == IAVIS_SHAPE_KIND2D_CHEVRON_RIGHT);
  static_assert(static_cast<int>(iavis::ShapeKind2D::ChevronLeft) == IAVIS_SHAPE_KIND2D_CHEVRON_LEFT);
  static_assert(static_cast<int>(iavis::ShapeKind2D::Line) == IAVIS_SHAPE_KIND2D_LINE);

  template<typename C, typename Cpp> auto give(au::Result<Cpp> &&result, C *out, IavisError **out_error) -> IavisStatus
  {
    if (result.is_err())
      return report(result.unwrap_err(), out_error);
    *out = C{result.unwrap().value};
    return IAVIS_STATUS_OK;
  }

  auto done(const au::Result<void> &result, IavisError **out_error) -> IavisStatus
  {
    return result.is_ok() ? IAVIS_STATUS_OK : report(result.unwrap_err(), out_error);
  }

  auto drawn(const au::Result<bool> &result, bool *out_is_drawn, IavisError **out_error) -> IavisStatus
  {
    if (result.is_err())
      return report(result.unwrap_err(), out_error);
    if (out_is_drawn != nullptr)
      *out_is_drawn = result.unwrap();
    return IAVIS_STATUS_OK;
  }

  auto bytes(const void *data, au::u64 size) -> au::Span<const au::u8>
  {
    return au::Span<const au::u8>(static_cast<const au::u8 *>(data), data == nullptr ? 0 : size);
  }

  auto writable_bytes(void *data, au::u64 size) -> au::Span<au::u8>
  {
    return au::Span<au::u8>(static_cast<au::u8 *>(data), data == nullptr ? 0 : size);
  }

  template<typename T> auto list(const T *data, au::u32 count) -> au::Span<const T>
  {
    return au::Span<const T>(data, data == nullptr ? 0 : count);
  }

  // Plain structs of the same layout.
  template<typename To, typename From> auto convert(const From &from) -> To
  {
    static_assert(sizeof(To) == sizeof(From) && std::is_trivially_copyable_v<To> && std::is_trivially_copyable_v<From>);
    To to;
    std::memcpy(static_cast<void *>(&to), &from, sizeof(To));
    return to;
  }

  // Shows a list of C as one of the module. The records of the module need an alignment that C99 cannot ask for, so
  // `copy` has them if the list lies somewhere else.
  template<typename To, typename From>
  auto records(const From *data, au::u32 count, au::Vec<To> &copy) -> au::Span<const To>
  {
    static_assert(sizeof(To) == sizeof(From) && std::is_trivially_copyable_v<To> && std::is_trivially_copyable_v<From>);
    if (data == nullptr || count == 0)
      return {};
    if (reinterpret_cast<std::uintptr_t>(data) % alignof(To) == 0)
      return au::Span<const To>(reinterpret_cast<const To *>(data), count);
    copy.resize(count);
    std::memcpy(static_cast<void *>(copy.data()), data, copy.size() * sizeof(To));
    return copy;
  }

  // C can pass any number for an enum. The numbers go from 0 to the last one.
  template<typename Enum> auto to_enum(au::i32 value, Enum last, au::StringView name) -> au::Result<Enum>
  {
    if (value < 0 || value > static_cast<au::i32>(last))
      return au::fail(Status::InvalidArgument, "{} has the unknown value {}", name, value);
    return static_cast<Enum>(value);
  }

  // What the caller's header knows, or the defaults for NULL.
  template<typename T> auto read_options(const T *in, const T &defaults) -> au::Result<T>
  {
    if (in == nullptr)
      return defaults;
    T out;
    if (!capi::read_struct(in, out))
      return au::fail(Status::InvalidArgument, "struct_size is not set: get the options from their _init function");
    return out;
  }

  auto to_vec3(IavisVec3 value) -> iamath::vec3
  {
    return {value.x, value.y, value.z};
  }

  auto to_mat4(const IavisMat4 *value) -> iamath::mat4
  {
    return value == nullptr ? iamath::mat4{} : convert<iamath::mat4>(*value);
  }

  auto to_color(IavisColor color) -> iavis::Color
  {
    return {.r = color.r, .g = color.g, .b = color.b};
  }

  auto to_area(const IavisAabb2D &area) -> iavis::Aabb2D
  {
    return {.min_x = area.min_x, .min_y = area.min_y, .max_x = area.max_x, .max_y = area.max_y};
  }

  auto create_context(const IavisContextOptions *in) -> au::Result<iavis::Context>
  {
    const auto options = AU_TRY(read_options(in, iavis_context_options_init()));
    return iavis::Context::create({
        .app_name = text_of(options.app_name),
        .has_validation = options.has_validation,
        .width = options.width,
        .height = options.height,
        .surface = {.create = options.create_surface, .user_data = options.user_data},
        .max_texture_count = options.max_texture_count,
        .max_material_count = options.max_material_count,
        .max_entity_count = options.max_entity_count,
    });
  }

  auto create_texture(iavis::Scene &scene, const IavisTextureOptions *in) -> au::Result<iavis::Texture>
  {
    const auto options = AU_TRY(read_options(in, iavis_texture_options_init()));
    return scene.create_texture({
        .width = options.width,
        .height = options.height,
        .texels = bytes(options.texels, options.size),
        .has_mip_maps = options.has_mip_maps,
    });
  }

  auto create_material(iavis::Scene &scene, const IavisMaterialOptions *in) -> au::Result<iavis::Material>
  {
    const auto options = AU_TRY(read_options(in, iavis_material_options_init()));
    return scene.create_material({.texture = {options.texture.value}, .color = to_color(options.color)});
  }

  auto vertices_of(const IavisGeometryVertex *vertices, au::u32 count) -> au::Span<const iavis::GeometryVertex>
  {
    return list(reinterpret_cast<const iavis::GeometryVertex *>(vertices), count);
  }

  auto to_camera(const IavisCamera2D &camera) -> iavis::Camera2D
  {
    return {.origin_x = camera.origin_x,
            .origin_y = camera.origin_y,
            .zoom = camera.zoom,
            .viewport_w = camera.viewport_w,
            .viewport_h = camera.viewport_h,
            .dpr = camera.dpr};
  }

  // Calls `change(iavis::Camera2D &)`.
  template<typename F> auto change_camera(IavisCamera2D *camera, F &&change) -> void
  {
    if (camera == nullptr)
      return;
    iavis::Camera2D value = to_camera(*camera);
    change(value);
    *camera = {value.origin_x, value.origin_y, value.zoom, value.viewport_w, value.viewport_h, value.dpr};
  }

  auto has_markers(const iavis::Scene2D &scene, const iavis::Card2D &card) -> bool
  {
    return card.marker_count == 0 ||
           (card.marker_start < scene.marker_count() && card.marker_count <= scene.marker_count() - card.marker_start);
  }

  // Null, or a scene that can be edited and searched.
  auto ready(IavisScene2D *scene) -> iavis::Scene2D *
  {
    return scene != nullptr && scene->is_finalized ? &scene->value : nullptr;
  }

  auto ready(const IavisScene2D *scene) -> const iavis::Scene2D *
  {
    return scene != nullptr && scene->is_finalized ? &scene->value : nullptr;
  }

  // Shows a list of a scene, which is of records with the same layout.
  template<typename C, typename T> auto show(const au::Vec<T> &items, au::u32 *out_count) -> const C *
  {
    static_assert(sizeof(C) == sizeof(T));
    if (out_count != nullptr)
      *out_count = static_cast<au::u32>(items.size());
    return items.empty() ? nullptr : reinterpret_cast<const C *>(items.data());
  }

  auto draw_canvas(iavis::Canvas2D &canvas, const IavisCanvas2DSceneData *data_in,
                   const IavisCanvas2DFrameParams *params_in) -> au::Result<bool>
  {
    const auto data = AU_TRY(read_options(data_in, iavis_canvas2d_scene_data_init()));
    const auto in = AU_TRY(read_options(params_in, iavis_canvas2d_frame_params_init()));
    const auto lod = AU_TRY(to_enum(in.lod, iavis::LodLevel::Clusters, "the level of detail"));

    au::Vec<iavis::Card2D> cards;
    au::Vec<iavis::Marker2D> markers;
    au::Vec<iavis::Bezier2D> beziers;
    au::Vec<iavis::Primitive2D> primitives;
    au::Vec<iavis::Cluster2D> clusters;
    au::Vec<iavis::GlyphQuad> glyphs;
    au::Vec<iavis::Primitive2D> overlays;

    iavis::Canvas2DFrameParams params{
        .camera = to_camera(in.camera),
        .lod = lod,
        .time_in_seconds = in.time_in_seconds,
        .background = {in.background[0], in.background[1], in.background[2], in.background[3]},
        .has_grid = in.has_grid,
        .selected_card = in.selected_card,
        .hovered_card = in.hovered_card,
        .dragged_card = in.dragged_card,
        .selected_bezier = in.selected_bezier,
        .hovered_marker = in.hovered_marker,
        .snap_marker = in.snap_marker,
        .clusters = records(in.clusters, in.cluster_count, clusters),
        .glyphs = records(in.glyphs, in.glyph_count, glyphs),
        .overlay_primitives = records(in.overlay_primitives, in.overlay_primitive_count, overlays),
    };
    if (in.overlay_wire != nullptr)
      params.overlay_wire = iavis::OverlayWire2D{.x0 = in.overlay_wire->x0,
                                                 .y0 = in.overlay_wire->y0,
                                                 .x1 = in.overlay_wire->x1,
                                                 .y1 = in.overlay_wire->y1,
                                                 .rgba = in.overlay_wire->rgba,
                                                 .is_snapped = in.overlay_wire->is_snapped};

    iavis::DirtyPatches2D own_changes;
    iavis::DirtyPatches2D &changes = data.scene != nullptr ? data.scene->value.dirty : own_changes;
    for (const au::u32 index : list(data.changed_primitives, data.changed_primitive_count))
      changes.primitives.push_back(index);
    const auto shown_primitives = records(data.primitives, data.primitive_count, primitives);
    if (data.scene != nullptr)
      return canvas.draw({.cards = data.scene->value.cards,
                          .markers = data.scene->value.markers,
                          .beziers = data.scene->value.beziers,
                          .primitives = shown_primitives,
                          .generation = data.generation},
                         changes, params);
    for (const au::u32 index : list(data.changed_cards, data.changed_card_count))
      changes.cards.push_back(index);
    for (const au::u32 index : list(data.changed_markers, data.changed_marker_count))
      changes.markers.push_back(index);
    for (const au::u32 index : list(data.changed_beziers, data.changed_bezier_count))
      changes.beziers.push_back(index);
    return canvas.draw({.cards = records(data.cards, data.card_count, cards),
                        .markers = records(data.markers, data.marker_count, markers),
                        .beziers = records(data.beziers, data.bezier_count, beziers),
                        .primitives = shown_primitives,
                        .generation = data.generation},
                       changes, params);
  }

  auto create_canvas(const IavisCanvas2DOptions *in) -> au::Result<iavis::Canvas2D>
  {
    const auto options = AU_TRY(read_options(in, iavis_canvas2d_options_init()));
    return iavis::Canvas2D::create({
        .app_name = text_of(options.app_name),
        .has_validation = options.has_validation,
        .width = options.width,
        .height = options.height,
        .surface = {.create = options.create_surface, .user_data = options.user_data},
    });
  }
} // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Version, status and errors

uint32_t iavis_version(void)
{
  return IAVIS_HEADER_VERSION;
}

IavisStatus iavis_check_version(uint32_t header_version)
{
  return capi::is_compatible(header_version, IAVIS_HEADER_VERSION) ? IAVIS_STATUS_OK : IAVIS_STATUS_UNSUPPORTED;
}

const char *iavis_status_name(IavisStatus status)
{
  return au::status_name(static_cast<Status>(status));
}

IavisStatus iavis_error_get_status(const IavisError *error)
{
  return error == nullptr ? IAVIS_STATUS_OK : static_cast<IavisStatus>(error->status);
}

IavisText iavis_error_get_message(const IavisError *error)
{
  return error == nullptr ? IavisText{"", 0} : capi::to_c_text<IavisText>(error->message);
}

AU_NEEDS_TRUSTED("the handle is null, or came from this library and is not used again")

void iavis_error_destroy(IavisError *error)
{
  capi::destroy_handle(error);
}

void iavis_set_panic_hook(IavisPanicHook hook)
{
  au::set_panic_hook(hook);
}

// ---------------------------------------------------------------------------------------------------------------------
// 3D: context

IavisStatus iavis_context_create(const IavisContextOptions *options, IavisContext **out_context, IavisError **out_error)
{
  prepare_thread();
  clear(out_context);
  clear(out_error);
  if (out_context == nullptr)
    return null_argument("out_context", out_error);
  return hand_over(create_context(options), out_context, out_error);
}

AU_NEEDS_TRUSTED("the handle is null, or came from this library and is not used again")

void iavis_context_destroy(IavisContext *context)
{
  prepare_thread();
  capi::destroy_handle(context);
}

IavisStatus iavis_context_resize(IavisContext *context, uint32_t width, uint32_t height, IavisError **out_error)
{
  prepare_thread();
  clear(out_error);
  if (context == nullptr)
    return null_argument("context", out_error);
  return done(context->value.resize(width, height), out_error);
}

IavisSize iavis_context_get_screen_size(const IavisContext *context)
{
  if (context == nullptr)
    return {};
  const auto size = context->value.screen_size();
  return {size.width, size.height};
}

IavisStatus iavis_context_read_screen(IavisContext *context, void *buffer, uint64_t size, IavisError **out_error)
{
  prepare_thread();
  clear(out_error);
  if (context == nullptr)
    return null_argument("context", out_error);
  if (buffer == nullptr)
    return null_argument("buffer", out_error);
  return done(context->value.read_screen_into(writable_bytes(buffer, size)), out_error);
}

void iavis_context_set_background_color(IavisContext *context, IavisColor color)
{
  prepare_thread();
  if (context != nullptr)
    context->value.set_background_color(to_color(color));
}

void iavis_context_set_view(IavisContext *context, const IavisMat4 *view)
{
  prepare_thread();
  if (context != nullptr)
    context->value.set_view(to_mat4(view));
}

void iavis_context_set_projection(IavisContext *context, const IavisMat4 *projection)
{
  prepare_thread();
  if (context != nullptr)
    context->value.set_projection(to_mat4(projection));
}

IavisStatus iavis_context_set_lights(IavisContext *context, const IavisLight *lights, uint32_t count,
                                     IavisError **out_error)
{
  prepare_thread();
  clear(out_error);
  if (context == nullptr)
    return null_argument("context", out_error);
  au::Vec<iavis::Light> values;
  for (const IavisLight &light : list(lights, count))
    values.push_back({.position = to_vec3(light.position),
                      .target = to_vec3(light.target),
                      .ambient = to_vec3(light.ambient),
                      .diffuse = to_vec3(light.diffuse),
                      .specular = to_vec3(light.specular)});
  return done(context->value.set_lights(values), out_error);
}

void iavis_context_set_has_shadows(IavisContext *context, bool has_shadows)
{
  prepare_thread();
  if (context != nullptr)
    context->value.set_has_shadows(has_shadows);
}

void iavis_context_set_shadow_bias(IavisContext *context, float bias)
{
  prepare_thread();
  if (context != nullptr)
    context->value.set_shadow_bias(bias);
}

// ---------------------------------------------------------------------------------------------------------------------
// 3D: scene

IavisStatus iavis_scene_create(IavisContext *context, IavisScene **out_scene, IavisError **out_error)
{
  prepare_thread();
  clear(out_scene);
  clear(out_error);
  if (context == nullptr)
    return null_argument("context", out_error);
  if (out_scene == nullptr)
    return null_argument("out_scene", out_error);
  return hand_over(context->value.create_scene(), out_scene, out_error);
}

AU_NEEDS_TRUSTED("the handle is null, or came from this library and is not used again")

void iavis_scene_destroy(IavisScene *scene)
{
  prepare_thread();
  capi::destroy_handle(scene);
}

IavisStatus iavis_scene_draw(IavisScene *scene, bool *out_is_drawn, IavisError **out_error)
{
  prepare_thread();
  clear(out_is_drawn);
  clear(out_error);
  if (scene == nullptr)
    return null_argument("scene", out_error);
  return drawn(scene->value.draw(), out_is_drawn, out_error);
}

IavisStatus iavis_scene_create_geometry(IavisScene *scene, const IavisGeometryVertex *vertices, uint32_t vertex_count,
                                        const uint32_t *indices, uint32_t index_count, IavisGeometry *out_geometry,
                                        IavisError **out_error)
{
  prepare_thread();
  clear(out_geometry);
  clear(out_error);
  if (scene == nullptr)
    return null_argument("scene", out_error);
  if (out_geometry == nullptr)
    return null_argument("out_geometry", out_error);
  return give(scene->value.create_geometry(vertices_of(vertices, vertex_count), list(indices, index_count)),
              out_geometry, out_error);
}

IavisStatus iavis_scene_update_geometry(IavisScene *scene, IavisGeometry geometry, const IavisGeometryVertex *vertices,
                                        uint32_t vertex_count, IavisError **out_error)
{
  prepare_thread();
  clear(out_error);
  if (scene == nullptr)
    return null_argument("scene", out_error);
  return done(scene->value.update_geometry({geometry.value}, vertices_of(vertices, vertex_count)), out_error);
}

bool iavis_scene_destroy_geometry(IavisScene *scene, IavisGeometry geometry)
{
  prepare_thread();
  return scene != nullptr && scene->value.destroy_geometry({geometry.value});
}

bool iavis_scene_destroy_texture(IavisScene *scene, IavisTexture texture)
{
  prepare_thread();
  return scene != nullptr && scene->value.destroy_texture({texture.value});
}

bool iavis_scene_destroy_material(IavisScene *scene, IavisMaterial material)
{
  prepare_thread();
  return scene != nullptr && scene->value.destroy_material({material.value});
}

bool iavis_scene_destroy_entity(IavisScene *scene, IavisEntity entity)
{
  prepare_thread();
  return scene != nullptr && scene->value.destroy_entity({entity.value});
}

IavisGeometry iavis_scene_get_quad_geometry(const IavisScene *scene)
{
  if (scene == nullptr)
    return {};
  return {scene->value.quad_geometry().value};
}

IavisGeometry iavis_scene_get_cube_geometry(const IavisScene *scene)
{
  if (scene == nullptr)
    return {};
  return {scene->value.cube_geometry().value};
}

IavisGeometry iavis_scene_get_sphere_geometry(const IavisScene *scene)
{
  if (scene == nullptr)
    return {};
  return {scene->value.sphere_geometry().value};
}

IavisGeometry iavis_scene_get_cylinder_geometry(const IavisScene *scene)
{
  if (scene == nullptr)
    return {};
  return {scene->value.cylinder_geometry().value};
}

IavisTexture iavis_scene_get_default_texture(const IavisScene *scene)
{
  if (scene == nullptr)
    return {};
  return {scene->value.default_texture().value};
}

IavisTexture iavis_scene_get_black_texture(const IavisScene *scene)
{
  if (scene == nullptr)
    return {};
  return {scene->value.black_texture().value};
}

IavisMaterial iavis_scene_get_default_material(const IavisScene *scene)
{
  if (scene == nullptr)
    return {};
  return {scene->value.default_material().value};
}

IavisMaterial iavis_scene_get_black_material(const IavisScene *scene)
{
  if (scene == nullptr)
    return {};
  return {scene->value.black_material().value};
}

IavisStatus iavis_scene_create_texture(IavisScene *scene, const IavisTextureOptions *options, IavisTexture *out_texture,
                                       IavisError **out_error)
{
  prepare_thread();
  clear(out_texture);
  clear(out_error);
  if (scene == nullptr)
    return null_argument("scene", out_error);
  if (out_texture == nullptr)
    return null_argument("out_texture", out_error);
  return give(create_texture(scene->value, options), out_texture, out_error);
}

IavisStatus iavis_scene_load_texture(IavisScene *scene, const char *path, bool has_mip_maps, IavisTexture *out_texture,
                                     IavisError **out_error)
{
  prepare_thread();
  clear(out_texture);
  clear(out_error);
  if (scene == nullptr)
    return null_argument("scene", out_error);
  if (out_texture == nullptr)
    return null_argument("out_texture", out_error);
  return give(scene->value.load_texture(text_of(path), has_mip_maps), out_texture, out_error);
}

IavisStatus iavis_scene_create_material(IavisScene *scene, const IavisMaterialOptions *options,
                                        IavisMaterial *out_material, IavisError **out_error)
{
  prepare_thread();
  clear(out_material);
  clear(out_error);
  if (scene == nullptr)
    return null_argument("scene", out_error);
  if (out_material == nullptr)
    return null_argument("out_material", out_error);
  return give(create_material(scene->value, options), out_material, out_error);
}

IavisStatus iavis_scene_create_entity(IavisScene *scene, IavisGeometry geometry, IavisMaterial material,
                                      const IavisMat4 *transform, IavisEntity *out_entity, IavisError **out_error)
{
  prepare_thread();
  clear(out_entity);
  clear(out_error);
  if (scene == nullptr)
    return null_argument("scene", out_error);
  if (out_entity == nullptr)
    return null_argument("out_entity", out_error);
  return give(scene->value.create_entity({geometry.value}, {material.value}, to_mat4(transform)), out_entity,
              out_error);
}

IavisStatus iavis_scene_set_entity_transform(IavisScene *scene, IavisEntity entity, const IavisMat4 *transform,
                                             IavisError **out_error)
{
  prepare_thread();
  clear(out_error);
  if (scene == nullptr)
    return null_argument("scene", out_error);
  return done(scene->value.set_entity_transform({entity.value}, to_mat4(transform)), out_error);
}

// ---------------------------------------------------------------------------------------------------------------------
// 2D: values, camera and text

uint32_t iavis_pack_primitive_params(IavisShapeKind2D kind, uint8_t radius, float border, bool is_hidden)
{
  // Any number can come from C, and only four bits of it are used.
  return iavis::pack_primitive_params(static_cast<iavis::ShapeKind2D>(kind & 0xF), radius, border, is_hidden);
}

bool iavis_parse_hex_color(const char *text, uint32_t *out_rgba)
{
  clear(out_rgba);
  const auto rgba = iavis::parse_hex_color(text_of(text));
  if (rgba.has_value() && out_rgba != nullptr)
    *out_rgba = *rgba;
  return rgba.has_value();
}

void iavis_camera2d_set_viewport(IavisCamera2D *camera, float width, float height, float device_pixel_ratio)
{
  change_camera(camera, [&](iavis::Camera2D &value) { value.set_viewport(width, height, device_pixel_ratio); });
}

void iavis_camera2d_pan(IavisCamera2D *camera, float dx, float dy)
{
  change_camera(camera, [&](iavis::Camera2D &value) { value.pan_screen_delta(dx, dy); });
}

void iavis_camera2d_zoom_at(IavisCamera2D *camera, float screen_x, float screen_y, float factor)
{
  change_camera(camera, [&](iavis::Camera2D &value) { value.zoom_at_screen(screen_x, screen_y, factor); });
}

void iavis_camera2d_fit(IavisCamera2D *camera, const IavisAabb2D *bounds, float padding)
{
  if (bounds != nullptr)
    change_camera(camera, [&](iavis::Camera2D &value) { value.fit_bounds(to_area(*bounds), padding); });
}

void iavis_camera2d_screen_to_world(const IavisCamera2D *camera, float *x, float *y)
{
  if (camera == nullptr || x == nullptr || y == nullptr)
    return;
  const auto value = to_camera(*camera);
  *x = value.screen_to_world_x(*x);
  *y = value.screen_to_world_y(*y);
}

void iavis_camera2d_world_to_screen(const IavisCamera2D *camera, float *x, float *y)
{
  if (camera == nullptr || x == nullptr || y == nullptr)
    return;
  const auto value = to_camera(*camera);
  *x = value.world_to_screen_x(*x);
  *y = value.world_to_screen_y(*y);
}

IavisAabb2D iavis_camera2d_get_visible_bounds(const IavisCamera2D *camera, float margin)
{
  if (camera == nullptr)
    return {};
  const auto area = to_camera(*camera).visible_bounds(margin);
  return {area.min_x, area.min_y, area.max_x, area.max_y};
}

IavisLodLevel iavis_camera2d_get_lod_level(const IavisCamera2D *camera)
{
  if (camera == nullptr)
    return IAVIS_LOD_LEVEL_FULL;
  return static_cast<IavisLodLevel>(to_camera(*camera).lod_level());
}

float iavis_measure_text(const char *text, float font_size)
{
  return iavis::measure_text(text_of(text), font_size);
}

AU_NEEDS_TRUSTED("the list has room for as many as the capacity says")

uint32_t iavis_layout_text(const char *text, float x, float center_y, const IavisTextOptions *options,
                           IavisGlyphQuad *out_glyphs, uint32_t capacity)
{
  prepare_thread();
  IavisTextOptions in = iavis_text_options_init();
  if (out_glyphs == nullptr || (options != nullptr && !capi::read_struct(options, in)))
    return 0;
  if (in.align < 0 || in.align > IAVIS_TEXT_ALIGN_CENTER)
    in.align = IAVIS_TEXT_ALIGN_LEFT;
  au::Vec<iavis::GlyphQuad> glyphs;
  iavis::append_text(text_of(text), x, center_y,
                     {.font_size = in.font_size,
                      .max_width = in.max_width,
                      .rgba = in.rgba,
                      .align = static_cast<iavis::TextAlign>(in.align),
                      .owner_id = in.owner_id,
                      .max_glyph_count = capacity},
                     glyphs);
  for (const iavis::GlyphQuad &glyph : glyphs)
    *out_glyphs++ = convert<IavisGlyphQuad>(glyph);
  return static_cast<uint32_t>(glyphs.size());
}

// ---------------------------------------------------------------------------------------------------------------------
// 2D: scene

IavisStatus iavis_scene2d_create(IavisScene2D **out_scene, IavisError **out_error)
{
  prepare_thread();
  clear(out_scene);
  clear(out_error);
  if (out_scene == nullptr)
    return null_argument("out_scene", out_error);
  *out_scene = capi::make_handle<IavisScene2D>(IavisScene2D{});
  return IAVIS_STATUS_OK;
}

AU_NEEDS_TRUSTED("the handle is null, or came from this library and is not used again")

void iavis_scene2d_destroy(IavisScene2D *scene)
{
  prepare_thread();
  capi::destroy_handle(scene);
}

void iavis_scene2d_clear(IavisScene2D *scene)
{
  prepare_thread();
  if (scene == nullptr)
    return;
  scene->value.clear();
  scene->is_finalized = false;
}

uint32_t iavis_scene2d_add_card(IavisScene2D *scene, const IavisCard2D *card)
{
  prepare_thread();
  if (scene == nullptr || card == nullptr)
    return IAVIS_INVALID_INDEX;
  const auto value = convert<iavis::Card2D>(*card);
  if (scene->is_finalized && !has_markers(scene->value, value))
    return IAVIS_INVALID_INDEX;
  return scene->value.add_card(value);
}

uint32_t iavis_scene2d_add_marker(IavisScene2D *scene, const IavisMarker2D *marker)
{
  prepare_thread();
  if (scene == nullptr || marker == nullptr)
    return IAVIS_INVALID_INDEX;
  return scene->value.add_marker(convert<iavis::Marker2D>(*marker));
}

uint32_t iavis_scene2d_add_connector(IavisScene2D *scene, uint32_t src_marker, uint32_t dst_marker, uint32_t rgba,
                                     uint32_t flags)
{
  prepare_thread();
  if (scene == nullptr || src_marker >= scene->value.marker_count() || dst_marker >= scene->value.marker_count())
    return IAVIS_INVALID_INDEX;
  return scene->value.add_connector(src_marker, dst_marker, rgba, flags);
}

IavisStatus iavis_scene2d_finalize(IavisScene2D *scene, IavisError **out_error)
{
  prepare_thread();
  clear(out_error);
  if (scene == nullptr)
    return null_argument("scene", out_error);
  for (au::u32 card = 0; card < scene->value.card_count(); ++card)
    if (!has_markers(scene->value, scene->value.cards[card]))
      return report(au::Error::with_status(Status::InvalidArgument,
                                           au::String::format("the card {} has markers that are not there", card)),
                    out_error);
  scene->value.finalize();
  scene->is_finalized = true;
  return IAVIS_STATUS_OK;
}

const IavisCard2D *iavis_scene2d_get_cards(const IavisScene2D *scene, uint32_t *out_count)
{
  clear(out_count);
  return scene == nullptr ? nullptr : show<IavisCard2D>(scene->value.cards, out_count);
}

const IavisMarker2D *iavis_scene2d_get_markers(const IavisScene2D *scene, uint32_t *out_count)
{
  clear(out_count);
  return scene == nullptr ? nullptr : show<IavisMarker2D>(scene->value.markers, out_count);
}

const IavisBezier2D *iavis_scene2d_get_connectors(const IavisScene2D *scene, uint32_t *out_count)
{
  clear(out_count);
  return scene == nullptr ? nullptr : show<IavisBezier2D>(scene->value.beziers, out_count);
}

const uint32_t *iavis_scene2d_get_selection(const IavisScene2D *scene, uint32_t *out_count)
{
  clear(out_count);
  return scene == nullptr ? nullptr : show<uint32_t>(scene->value.selection, out_count);
}

uint32_t iavis_scene2d_get_primary(const IavisScene2D *scene)
{
  return scene == nullptr ? IAVIS_INVALID_INDEX : scene->value.primary;
}

AU_NEEDS_TRUSTED("the list has room for as many as the capacity says")

uint32_t iavis_scene2d_get_connectors_of(const IavisScene2D *scene, uint32_t card, uint32_t *out_connectors,
                                         uint32_t capacity)
{
  const auto *graph = ready(scene);
  if (graph == nullptr)
    return 0;
  const auto found = graph->connectors_of(card);
  if (out_connectors != nullptr)
    std::copy_n(found.begin(), std::min<au::usize>(found.size(), capacity), out_connectors);
  return static_cast<uint32_t>(found.size());
}

bool iavis_scene2d_move_card(IavisScene2D *scene, uint32_t card, float x, float y, uint64_t now_ns)
{
  prepare_thread();
  auto *graph = ready(scene);
  return graph != nullptr && graph->move_card(card, x, y, now_ns);
}

bool iavis_scene2d_resize_card(IavisScene2D *scene, uint32_t card, float w, float h, uint64_t now_ns)
{
  prepare_thread();
  auto *graph = ready(scene);
  if (graph == nullptr || !graph->is_card_live(card))
    return false;
  iavis::Card2D &value = graph->cards[card];
  if (value.w == w && value.h == h)
    return false;
  value.w = w;
  value.h = h;
  graph->dirty.cards.push_back(card);
  graph->index.update_item(card, iavis::card_items(graph->cards), false, now_ns);
  return true;
}

bool iavis_scene2d_set_card_look(IavisScene2D *scene, uint32_t card, uint32_t header_rgba, uint32_t flags)
{
  prepare_thread();
  auto *graph = ready(scene);
  if (graph == nullptr || card >= graph->card_count())
    return false;
  constexpr au::u32 KEPT = iavis::CARD_FLAG_HIDDEN | iavis::CARD_FLAG_SELECTED;
  iavis::Card2D &value = graph->cards[card];
  const au::u32 next = (flags & ~KEPT) | (value.flags & KEPT);
  if (value.header_rgba == header_rgba && value.flags == next)
    return false;
  value.header_rgba = header_rgba;
  value.flags = next;
  graph->dirty.cards.push_back(card);
  return true;
}

bool iavis_scene2d_hide_card(IavisScene2D *scene, uint32_t card, uint64_t now_ns)
{
  prepare_thread();
  auto *graph = ready(scene);
  return graph != nullptr && graph->hide_card(card, now_ns).has_value();
}

bool iavis_scene2d_restore_card(IavisScene2D *scene, uint32_t card, uint64_t now_ns)
{
  prepare_thread();
  auto *graph = ready(scene);
  return graph != nullptr && graph->restore_card(card, now_ns);
}

bool iavis_scene2d_hide_connector(IavisScene2D *scene, uint32_t connector)
{
  prepare_thread();
  auto *graph = ready(scene);
  return graph != nullptr && graph->hide_connector(connector);
}

bool iavis_scene2d_restore_connector(IavisScene2D *scene, uint32_t connector)
{
  prepare_thread();
  auto *graph = ready(scene);
  return graph != nullptr && graph->restore_connector(connector);
}

void iavis_scene2d_select_only(IavisScene2D *scene, uint32_t card)
{
  prepare_thread();
  if (auto *graph = ready(scene); graph != nullptr)
    graph->select_only(card);
}

void iavis_scene2d_toggle_selected(IavisScene2D *scene, uint32_t card)
{
  prepare_thread();
  if (auto *graph = ready(scene); graph != nullptr)
    graph->toggle_selected(card);
}

uint32_t iavis_scene2d_pick_card(const IavisScene2D *scene, float x, float y)
{
  prepare_thread();
  const auto *graph = ready(scene);
  return graph == nullptr ? IAVIS_INVALID_INDEX : graph->pick_card(x, y);
}

uint32_t iavis_scene2d_pick_marker(const IavisScene2D *scene, float x, float y, float radius)
{
  prepare_thread();
  const auto *graph = ready(scene);
  return graph == nullptr ? IAVIS_INVALID_INDEX : graph->pick_marker(x, y, radius);
}

uint32_t iavis_scene2d_pick_connector(const IavisScene2D *scene, float x, float y, float radius)
{
  prepare_thread();
  const auto *graph = ready(scene);
  return graph == nullptr ? IAVIS_INVALID_INDEX
                          : graph->pick_connector(x, y, radius, {x - radius, y - radius, x + radius, y + radius});
}

AU_NEEDS_TRUSTED("the list has room for as many as the capacity says")

uint32_t iavis_scene2d_get_cards_in(const IavisScene2D *scene, const IavisAabb2D *area, uint32_t *out_cards,
                                    uint32_t capacity)
{
  const auto *graph = ready(scene);
  if (graph == nullptr || area == nullptr || out_cards == nullptr)
    return 0;
  au::Vec<au::u32> found;
  graph->index.query_into(to_area(*area), capacity, iavis::card_items(graph->cards), found);
  const auto count = std::min<au::usize>(found.size(), capacity);
  std::copy_n(found.begin(), count, out_cards);
  return static_cast<uint32_t>(count);
}

AU_NEEDS_TRUSTED("the list has room for as many as the capacity says")

uint32_t iavis_scene2d_get_clusters_in(const IavisScene2D *scene, const IavisAabb2D *area, float zoom, float max_pixels,
                                       IavisCluster2D *out_clusters, uint32_t capacity)
{
  const auto *graph = ready(scene);
  if (graph == nullptr || area == nullptr || out_clusters == nullptr)
    return 0;
  au::Vec<iavis::Cluster2D> found;
  graph->index.clusters_into(to_area(*area), zoom, max_pixels, capacity, iavis::card_items(graph->cards), found);
  const auto count = std::min<au::usize>(found.size(), capacity);
  for (au::usize i = 0; i < count; ++i)
    out_clusters[i] = convert<IavisCluster2D>(found[i]);
  return static_cast<uint32_t>(count);
}

bool iavis_scene2d_rebuild_if_due(IavisScene2D *scene, bool is_interacting, uint64_t now_ns)
{
  prepare_thread();
  auto *graph = ready(scene);
  if (graph == nullptr)
    return false;
  // Hidden cards count too, which only makes a rebuild of a big scene a bit rarer.
  return graph->index.rebuild_if_due(iavis::card_items(graph->cards), graph->card_count(), is_interacting, now_ns);
}

// ---------------------------------------------------------------------------------------------------------------------
// 2D: canvas

IavisStatus iavis_canvas2d_create(const IavisCanvas2DOptions *options, IavisCanvas2D **out_canvas,
                                  IavisError **out_error)
{
  prepare_thread();
  clear(out_canvas);
  clear(out_error);
  if (out_canvas == nullptr)
    return null_argument("out_canvas", out_error);
  return hand_over(create_canvas(options), out_canvas, out_error);
}

AU_NEEDS_TRUSTED("the handle is null, or came from this library and is not used again")

void iavis_canvas2d_destroy(IavisCanvas2D *canvas)
{
  prepare_thread();
  capi::destroy_handle(canvas);
}

IavisStatus iavis_canvas2d_draw(IavisCanvas2D *canvas, const IavisCanvas2DSceneData *data,
                                const IavisCanvas2DFrameParams *params, bool *out_is_drawn, IavisError **out_error)
{
  prepare_thread();
  clear(out_is_drawn);
  clear(out_error);
  if (canvas == nullptr)
    return null_argument("canvas", out_error);
  return drawn(draw_canvas(canvas->value, data, params), out_is_drawn, out_error);
}

IavisStatus iavis_canvas2d_resize(IavisCanvas2D *canvas, uint32_t width, uint32_t height, IavisError **out_error)
{
  prepare_thread();
  clear(out_error);
  if (canvas == nullptr)
    return null_argument("canvas", out_error);
  return done(canvas->value.resize(width, height), out_error);
}

IavisSize iavis_canvas2d_get_screen_size(const IavisCanvas2D *canvas)
{
  if (canvas == nullptr)
    return {};
  const auto size = canvas->value.screen_size();
  return {size.width, size.height};
}

bool iavis_canvas2d_is_screen_bgr(const IavisCanvas2D *canvas)
{
  if (canvas == nullptr)
    return false;
  const auto format = canvas->value.screen_format();
  return format == iaghi::Format::B8G8R8A8Srgb || format == iaghi::Format::B8G8R8A8Unorm;
}

IavisStatus iavis_canvas2d_read_screen(IavisCanvas2D *canvas, void *buffer, uint64_t size, IavisError **out_error)
{
  prepare_thread();
  clear(out_error);
  if (canvas == nullptr)
    return null_argument("canvas", out_error);
  if (buffer == nullptr)
    return null_argument("buffer", out_error);
  return done(canvas->value.read_screen_into(writable_bytes(buffer, size)), out_error);
}
