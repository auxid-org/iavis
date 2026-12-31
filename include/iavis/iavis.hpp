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

/**
 * @file iavis.hpp
 * @brief IAVis for C++17 programs of any compiler, header-only on top of iavis.h.
 *
 * It has the names and the shape of the modules `iavis` and `iavis.canvas2d`. The comments of iavis.h say what each
 * function does. Lists are passed as a Span, which a std::vector, an array, or a pointer and a size turn into. A Vec3
 * and a Mat4 can be made of the types of iamath.hpp, and of any other library that stores them as plain floats. One
 * file must use either this header or the modules.
 */

#pragma once

#include <iavis/iavis.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace iavis
{
  /** @brief Numbers that mean the same in all libraries of auxid-org. New ones may come. */
  enum class Status : std::int32_t
  {
    Ok = IAVIS_STATUS_OK,
    InvalidArgument = IAVIS_STATUS_INVALID_ARGUMENT,
    OutOfMemory = IAVIS_STATUS_OUT_OF_MEMORY,
    IoError = IAVIS_STATUS_IO_ERROR,
    Unsupported = IAVIS_STATUS_UNSUPPORTED,
    ParseError = IAVIS_STATUS_PARSE_ERROR,
    LimitExceeded = IAVIS_STATUS_LIMIT_EXCEEDED,
    ValidationFailed = IAVIS_STATUS_VALIDATION_FAILED,
    Cancelled = IAVIS_STATUS_CANCELLED,
    Internal = IAVIS_STATUS_INTERNAL,
    NotFound = IAVIS_STATUS_NOT_FOUND,
    Timeout = IAVIS_STATUS_TIMEOUT,
    Closed = IAVIS_STATUS_CLOSED,
    PermissionDenied = IAVIS_STATUS_PERMISSION_DENIED,
    AlreadyExists = IAVIS_STATUS_ALREADY_EXISTS,
    InvalidState = IAVIS_STATUS_INVALID_STATE,
    Failed = IAVIS_STATUS_FAILED,
  };

  /** @brief What went wrong. */
  class Error
  {
public:
    Error(Status status, std::string message) : m_status(status), m_message(std::move(message))
    {
    }

    [[nodiscard]] auto status() const noexcept -> Status
    {
      return m_status;
    }

    /** @brief The name of the status and the text, such as "not_found: ...". */
    [[nodiscard]] auto describe() const -> std::string
    {
      return std::string(iavis_status_name(static_cast<IavisStatus>(m_status))) + ": " + m_message;
    }

private:
    Status m_status;
    std::string m_message;
  };

  /** @brief A value or an error, with the names of au::Result. Taking what is not there ends the program. */
  template<typename T> class [[nodiscard]] Result
  {
    using Value = std::conditional_t<std::is_void_v<T>, std::monostate, T>;

public:
    Result(Value value) : m_state(std::in_place_index<0>, std::move(value))
    {
    }

    Result(Error error) : m_state(std::in_place_index<1>, std::move(error))
    {
    }

    [[nodiscard]] auto is_ok() const noexcept -> bool
    {
      return m_state.index() == 0;
    }

    [[nodiscard]] auto is_err() const noexcept -> bool
    {
      return m_state.index() != 0;
    }

    explicit operator bool() const noexcept
    {
      return is_ok();
    }

    /** @brief Moves the value out. */
    auto unwrap() && -> Value
    {
      if (is_err())
        stop("unwrap() of an error");
      return std::move(*std::get_if<0>(&m_state));
    }

    [[nodiscard]] auto unwrap_err() const & -> const Error &
    {
      if (is_ok())
        stop("unwrap_err() of a value");
      return *std::get_if<1>(&m_state);
    }

private:
    [[noreturn]] static auto stop(const char *why) -> void
    {
      std::fprintf(stderr, "iavis: %s\n", why);
      std::abort();
    }

    std::variant<Value, Error> m_state;
  };

  namespace detail
  {
    template<auto Free> struct Destroy
    {
      template<typename T> auto operator()(T *handle) const noexcept -> void
      {
        Free(handle);
      }
    };

    template<typename T, auto Free> using Handle = std::unique_ptr<T, Destroy<Free>>;

    inline auto to_string(IavisText text) -> std::string
    {
      return std::string(text.data, static_cast<std::size_t>(text.size));
    }

    inline auto take(IavisStatus status, IavisError *error) -> Error
    {
      const Handle<IavisError, iavis_error_destroy> owner(error);
      return Error(static_cast<Status>(status), to_string(iavis_error_get_message(error)));
    }
  } // namespace detail

  /** @brief Shows a list without a copy, such as a std::vector, an array, or a pointer and a size. */
  template<typename T> class Span
  {
public:
    constexpr Span() = default;

    constexpr Span(T *data, std::size_t size) : m_data(data), m_size(size)
    {
    }

    template<std::size_t N> constexpr Span(T (&array)[N]) : m_data(array), m_size(N)
    {
    }

    template<typename List,
             typename = std::enable_if_t<std::is_convertible_v<decltype(std::declval<List &>().data()), T *> &&
                                         std::is_convertible_v<decltype(std::declval<List &>().size()), std::size_t>>>
    constexpr Span(List &&list) : m_data(list.data()), m_size(list.size())
    {
    }

    [[nodiscard]] constexpr auto data() const noexcept -> T *
    {
      return m_data;
    }

    [[nodiscard]] constexpr auto size() const noexcept -> std::size_t
    {
      return m_size;
    }

    [[nodiscard]] constexpr auto empty() const noexcept -> bool
    {
      return m_size == 0;
    }

    [[nodiscard]] constexpr auto begin() const noexcept -> T *
    {
      return m_data;
    }

    [[nodiscard]] constexpr auto end() const noexcept -> T *
    {
      return m_data + m_size;
    }

private:
    T *m_data = nullptr;
    std::size_t m_size = 0;
  };

  // -----------------------------------------------------------------------------
  // Values
  // -----------------------------------------------------------------------------

  template<typename Kind> struct Id
  {
    std::uint64_t value = 0;

    [[nodiscard]] constexpr auto is_none() const -> bool
    {
      return value == 0;
    }

    [[nodiscard]] constexpr auto operator==(const Id &other) const -> bool
    {
      return value == other.value;
    }

    [[nodiscard]] constexpr auto operator!=(const Id &other) const -> bool
    {
      return value != other.value;
    }
  };

  using Geometry = Id<struct GeometryKind>;
  using Texture = Id<struct TextureKind>;
  using Material = Id<struct MaterialKind>;
  using Entity = Id<struct EntityKind>;

  struct Size
  {
    std::uint32_t width = 0;
    std::uint32_t height = 0;

    [[nodiscard]] constexpr auto operator==(const Size &other) const -> bool
    {
      return width == other.width && height == other.height;
    }

    [[nodiscard]] constexpr auto operator!=(const Size &other) const -> bool
    {
      return !(*this == other);
    }
  };

  namespace detail
  {
    // Another type for COUNT floats, such as iamath::vec3.
    template<typename T, typename Self, std::size_t COUNT>
    using IfFloats = std::enable_if_t<!std::is_same_v<T, Self> && std::is_class_v<T> &&
                                      std::is_trivially_copyable_v<T> && sizeof(T) == COUNT * sizeof(float)>;
  } // namespace detail

  struct Vec3
  {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    constexpr Vec3() = default;

    constexpr Vec3(float x_value, float y_value, float z_value) : x(x_value), y(y_value), z(z_value)
    {
    }

    template<typename T, typename = detail::IfFloats<T, Vec3, 3>> Vec3(const T &other)
    {
      std::memcpy(static_cast<void *>(this), &other, sizeof(Vec3));
    }
  };

  /** @brief Column by column. The last column has the translation. Starts as the identity. */
  struct Mat4
  {
    float values[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

    constexpr Mat4() = default;

    template<typename T, typename = detail::IfFloats<T, Mat4, 16>> Mat4(const T &other)
    {
      std::memcpy(static_cast<void *>(this), &other, sizeof(Mat4));
    }
  };

  /** @brief Red, green and blue from 0 to 1, in linear light. */
  struct Color
  {
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;

    [[nodiscard]] static constexpr auto white() -> Color
    {
      return {1.0f, 1.0f, 1.0f};
    }

    [[nodiscard]] static constexpr auto black() -> Color
    {
      return {0.0f, 0.0f, 0.0f};
    }

    [[nodiscard]] static constexpr auto red() -> Color
    {
      return {1.0f, 0.0f, 0.0f};
    }

    [[nodiscard]] static constexpr auto green() -> Color
    {
      return {0.0f, 1.0f, 0.0f};
    }

    [[nodiscard]] static constexpr auto blue() -> Color
    {
      return {0.0f, 0.0f, 1.0f};
    }

    [[nodiscard]] static constexpr auto yellow() -> Color
    {
      return {1.0f, 1.0f, 0.0f};
    }

    [[nodiscard]] static constexpr auto cyan() -> Color
    {
      return {0.0f, 1.0f, 1.0f};
    }

    [[nodiscard]] static constexpr auto magenta() -> Color
    {
      return {1.0f, 0.0f, 1.0f};
    }

    [[nodiscard]] static constexpr auto gray() -> Color
    {
      return {0.5f, 0.5f, 0.5f};
    }

    [[nodiscard]] static constexpr auto light_gray() -> Color
    {
      return {0.75f, 0.75f, 0.75f};
    }

    [[nodiscard]] static constexpr auto dark_gray() -> Color
    {
      return {0.25f, 0.25f, 0.25f};
    }
  };

  using CreateSurface = IavisCreateSurface;

  struct ContextOptions
  {
    std::string app_name = "IAVis";
    bool has_validation = false;
    std::uint32_t width = 1280;
    std::uint32_t height = 720;
    /** @brief Without one it draws off-screen, and read_screen_into() gives the picture. */
    CreateSurface create_surface = nullptr;
    /** @brief create_surface gets it. */
    void *user_data = nullptr;
    std::uint32_t max_texture_count = 1000;
    std::uint32_t max_material_count = 1000;
    std::uint32_t max_entity_count = 100000;
  };

  struct Light
  {
    Vec3 position{};
    /** @brief Where it shines, which only matters for the shadows. */
    Vec3 target{};
    Vec3 ambient{};
    Vec3 diffuse{1.0f, 1.0f, 1.0f};
    Vec3 specular{1.0f, 1.0f, 1.0f};
  };

  struct GeometryVertex
  {
    Vec3 position{};
    float u = 0.0f;
    Vec3 normal{};
    float v = 0.0f;
  };

  struct TextureOptions
  {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    /** @brief Red, green, blue and alpha of each texel in sRGB, one byte each, row by row. */
    Span<const std::uint8_t> texels{};
    bool has_mip_maps = true;
  };

  struct MaterialOptions
  {
    /** @brief None is default_texture(). */
    Texture texture{};
    Color color{};
  };

  static_assert(sizeof(Light) == sizeof(IavisLight) && sizeof(GeometryVertex) == sizeof(IavisGeometryVertex));
  static_assert(sizeof(Mat4) == sizeof(IavisMat4) && sizeof(Color) == sizeof(IavisColor));

  namespace detail
  {
    inline auto done(IavisStatus status, IavisError *error) -> Result<void>
    {
      if (status != IAVIS_STATUS_OK)
        return take(status, error);
      return std::monostate{};
    }

    template<typename T, typename C> auto made(IavisStatus status, IavisError *error, C value) -> Result<T>
    {
      if (status != IAVIS_STATUS_OK)
        return take(status, error);
      return T{value.value};
    }

    inline auto drawn(IavisStatus status, IavisError *error, bool is_drawn) -> Result<bool>
    {
      if (status != IAVIS_STATUS_OK)
        return take(status, error);
      return is_drawn;
    }

    // Lists of more than 4294967295 things do not fit, and are cut.
    template<typename T> auto count(Span<T> list) -> std::uint32_t
    {
      return list.size() > UINT32_MAX ? UINT32_MAX : static_cast<std::uint32_t>(list.size());
    }

    // The struct of the C API with the same members.
    template<typename C, typename T> auto same(const T *value) -> const C *
    {
      static_assert(sizeof(C) == sizeof(T) && std::is_trivially_copyable_v<T> && std::is_standard_layout_v<T>);
      return reinterpret_cast<const C *>(value);
    }
  } // namespace detail

  // -----------------------------------------------------------------------------
  // 3D
  // -----------------------------------------------------------------------------

  /** @brief Entities, and what they are made of. Goes on when its context is gone. */
  class Scene
  {
public:
    /** @brief False if the window cannot be drawn on just now. */
    [[nodiscard]] auto draw() -> Result<bool>
    {
      bool is_drawn = false;
      IavisError *error = nullptr;
      const IavisStatus status = iavis_scene_draw(m_handle.get(), &is_drawn, &error);
      return detail::drawn(status, error, is_drawn);
    }

    [[nodiscard]] auto create_geometry(Span<const GeometryVertex> vertices, Span<const std::uint32_t> indices)
        -> Result<Geometry>
    {
      IavisGeometry made{};
      IavisError *error = nullptr;
      const IavisStatus status =
          iavis_scene_create_geometry(m_handle.get(), detail::same<IavisGeometryVertex>(vertices.data()),
                                      detail::count(vertices), indices.data(), detail::count(indices), &made, &error);
      return detail::made<Geometry>(status, error, made);
    }

    [[nodiscard]] auto update_geometry(Geometry geometry, Span<const GeometryVertex> vertices) -> Result<void>
    {
      IavisError *error = nullptr;
      const IavisStatus status = iavis_scene_update_geometry(m_handle.get(), {geometry.value},
                                                             detail::same<IavisGeometryVertex>(vertices.data()),
                                                             detail::count(vertices), &error);
      return detail::done(status, error);
    }

    auto destroy_geometry(Geometry geometry) -> bool
    {
      return iavis_scene_destroy_geometry(m_handle.get(), {geometry.value});
    }

    [[nodiscard]] auto quad_geometry() const -> Geometry
    {
      return {iavis_scene_get_quad_geometry(m_handle.get()).value};
    }

    [[nodiscard]] auto cube_geometry() const -> Geometry
    {
      return {iavis_scene_get_cube_geometry(m_handle.get()).value};
    }

    [[nodiscard]] auto sphere_geometry() const -> Geometry
    {
      return {iavis_scene_get_sphere_geometry(m_handle.get()).value};
    }

    [[nodiscard]] auto cylinder_geometry() const -> Geometry
    {
      return {iavis_scene_get_cylinder_geometry(m_handle.get()).value};
    }

    [[nodiscard]] auto create_texture(const TextureOptions &options) -> Result<Texture>
    {
      IavisTextureOptions wanted = iavis_texture_options_init();
      wanted.width = options.width;
      wanted.height = options.height;
      wanted.has_mip_maps = options.has_mip_maps;
      wanted.texels = options.texels.data();
      wanted.size = options.texels.size();
      IavisTexture made{};
      IavisError *error = nullptr;
      const IavisStatus status = iavis_scene_create_texture(m_handle.get(), &wanted, &made, &error);
      return detail::made<Texture>(status, error, made);
    }

    [[nodiscard]] auto load_texture(const std::string &path, bool has_mip_maps = true) -> Result<Texture>
    {
      IavisTexture made{};
      IavisError *error = nullptr;
      const IavisStatus status = iavis_scene_load_texture(m_handle.get(), path.c_str(), has_mip_maps, &made, &error);
      return detail::made<Texture>(status, error, made);
    }

    auto destroy_texture(Texture texture) -> bool
    {
      return iavis_scene_destroy_texture(m_handle.get(), {texture.value});
    }

    [[nodiscard]] auto default_texture() const -> Texture
    {
      return {iavis_scene_get_default_texture(m_handle.get()).value};
    }

    [[nodiscard]] auto black_texture() const -> Texture
    {
      return {iavis_scene_get_black_texture(m_handle.get()).value};
    }

    [[nodiscard]] auto create_material(const MaterialOptions &options = {}) -> Result<Material>
    {
      IavisMaterialOptions wanted = iavis_material_options_init();
      wanted.texture = {options.texture.value};
      wanted.color = {options.color.r, options.color.g, options.color.b};
      IavisMaterial made{};
      IavisError *error = nullptr;
      const IavisStatus status = iavis_scene_create_material(m_handle.get(), &wanted, &made, &error);
      return detail::made<Material>(status, error, made);
    }

    auto destroy_material(Material material) -> bool
    {
      return iavis_scene_destroy_material(m_handle.get(), {material.value});
    }

    [[nodiscard]] auto default_material() const -> Material
    {
      return {iavis_scene_get_default_material(m_handle.get()).value};
    }

    [[nodiscard]] auto black_material() const -> Material
    {
      return {iavis_scene_get_black_material(m_handle.get()).value};
    }

    [[nodiscard]] auto create_entity(Geometry geometry, Material material = {}, const Mat4 &transform = {})
        -> Result<Entity>
    {
      IavisEntity made{};
      IavisError *error = nullptr;
      const IavisStatus status = iavis_scene_create_entity(m_handle.get(), {geometry.value}, {material.value},
                                                           detail::same<IavisMat4>(&transform), &made, &error);
      return detail::made<Entity>(status, error, made);
    }

    auto destroy_entity(Entity entity) -> bool
    {
      return iavis_scene_destroy_entity(m_handle.get(), {entity.value});
    }

    [[nodiscard]] auto set_entity_transform(Entity entity, const Mat4 &transform) -> Result<void>
    {
      IavisError *error = nullptr;
      const IavisStatus status =
          iavis_scene_set_entity_transform(m_handle.get(), {entity.value}, detail::same<IavisMat4>(&transform), &error);
      return detail::done(status, error);
    }

private:
    friend class Context;

    explicit Scene(IavisScene *handle) : m_handle(handle)
    {
    }

    detail::Handle<IavisScene, iavis_scene_destroy> m_handle;
  };

  /** @brief A GPU, what it draws on, the camera and the lights. For one thread at a time. */
  class Context
  {
public:
    static constexpr std::uint32_t MAX_LIGHT_COUNT = IAVIS_MAX_LIGHT_COUNT;

    [[nodiscard]] static auto create(const ContextOptions &options = {}) -> Result<Context>
    {
      IavisContextOptions wanted = iavis_context_options_init();
      wanted.app_name = options.app_name.c_str();
      wanted.has_validation = options.has_validation;
      wanted.width = options.width;
      wanted.height = options.height;
      wanted.create_surface = options.create_surface;
      wanted.user_data = options.user_data;
      wanted.max_texture_count = options.max_texture_count;
      wanted.max_material_count = options.max_material_count;
      wanted.max_entity_count = options.max_entity_count;
      IavisContext *made = nullptr;
      IavisError *error = nullptr;
      if (const IavisStatus status = iavis_context_create(&wanted, &made, &error); status != IAVIS_STATUS_OK)
        return detail::take(status, error);
      return Context(made);
    }

    [[nodiscard]] auto create_scene() -> Result<Scene>
    {
      IavisScene *made = nullptr;
      IavisError *error = nullptr;
      if (const IavisStatus status = iavis_scene_create(m_handle.get(), &made, &error); status != IAVIS_STATUS_OK)
        return detail::take(status, error);
      return Scene(made);
    }

    [[nodiscard]] auto resize(std::uint32_t width, std::uint32_t height) -> Result<void>
    {
      IavisError *error = nullptr;
      const IavisStatus status = iavis_context_resize(m_handle.get(), width, height, &error);
      return detail::done(status, error);
    }

    [[nodiscard]] auto screen_size() const -> Size
    {
      const IavisSize size = iavis_context_get_screen_size(m_handle.get());
      return {size.width, size.height};
    }

    /** @brief Needs width * height * 4 bytes. */
    [[nodiscard]] auto read_screen_into(Span<std::uint8_t> out) -> Result<void>
    {
      IavisError *error = nullptr;
      const IavisStatus status = iavis_context_read_screen(m_handle.get(), out.data(), out.size(), &error);
      return detail::done(status, error);
    }

    auto set_background_color(const Color &color) -> void
    {
      iavis_context_set_background_color(m_handle.get(), {color.r, color.g, color.b});
    }

    auto set_view(const Mat4 &view) -> void
    {
      iavis_context_set_view(m_handle.get(), detail::same<IavisMat4>(&view));
    }

    auto set_projection(const Mat4 &projection) -> void
    {
      iavis_context_set_projection(m_handle.get(), detail::same<IavisMat4>(&projection));
    }

    [[nodiscard]] auto set_lights(Span<const Light> lights) -> Result<void>
    {
      IavisError *error = nullptr;
      const IavisStatus status = iavis_context_set_lights(m_handle.get(), detail::same<IavisLight>(lights.data()),
                                                          detail::count(lights), &error);
      return detail::done(status, error);
    }

    auto set_has_shadows(bool has_shadows) -> void
    {
      iavis_context_set_has_shadows(m_handle.get(), has_shadows);
    }

    auto set_shadow_bias(float bias) -> void
    {
      iavis_context_set_shadow_bias(m_handle.get(), bias);
    }

private:
    explicit Context(IavisContext *handle) : m_handle(handle)
    {
    }

    detail::Handle<IavisContext, iavis_context_destroy> m_handle;
  };

  // -----------------------------------------------------------------------------
  // 2D: values, camera and text
  // -----------------------------------------------------------------------------

  inline constexpr std::uint32_t INVALID_INDEX = IAVIS_INVALID_INDEX;

  /** @brief How much of a scene is drawn. The shaders know the numbers. */
  enum class LodLevel : std::int32_t
  {
    Full = IAVIS_LOD_LEVEL_FULL,         ///< Cards with markers and text.
    Simple = IAVIS_LOD_LEVEL_SIMPLE,     ///< Flat rectangles, and connectors of few pieces.
    Clusters = IAVIS_LOD_LEVEL_CLUSTERS, ///< Only the clusters of a FlatBvh.
  };

  enum class TextAlign : std::int32_t
  {
    Left = IAVIS_TEXT_ALIGN_LEFT,
    Right = IAVIS_TEXT_ALIGN_RIGHT,
    Center = IAVIS_TEXT_ALIGN_CENTER,
  };

  /** @brief A card's outline and how it shows its colour (header_rgba is the accent). Every shape stays inside the
   * card's rectangle, so picking and culling do not depend on it. The title row is the top 30 world units. */
  enum class CardShape2D : std::int32_t
  {
    Panel = IAVIS_CARD_SHAPE2D_PANEL,            ///< rounded corners, accent spine down the left edge
    Soft = IAVIS_CARD_SHAPE2D_SOFT,              ///< large radius, body tinted with the accent
    Chamfer = IAVIS_CARD_SHAPE2D_CHAMFER,        ///< cut corners, accent rule along the top
    Tag = IAVIS_CARD_SHAPE2D_TAG,                ///< right end comes to a point, tinted body
    Subroutine = IAVIS_CARD_SHAPE2D_SUBROUTINE,  ///< accent rules just inside both side edges
    RoundLeft = IAVIS_CARD_SHAPE2D_ROUND_LEFT,   ///< left end fully rounded, accent outline
    RoundRight = IAVIS_CARD_SHAPE2D_ROUND_RIGHT, ///< right end fully rounded, accent outline
    Folder = IAVIS_CARD_SHAPE2D_FOLDER,          ///< tab on the top left, in the accent
    Note = IAVIS_CARD_SHAPE2D_NOTE,              ///< folded top right corner
  };

  /** @brief Shape types supported by generic layered SDF Primitive2D. */
  enum class ShapeKind2D : std::int32_t
  {
    RoundedRect = IAVIS_SHAPE_KIND2D_ROUNDED_RECT,
    Circle = IAVIS_SHAPE_KIND2D_CIRCLE,
    Ring = IAVIS_SHAPE_KIND2D_RING,
    ChevronRight = IAVIS_SHAPE_KIND2D_CHEVRON_RIGHT,
    ChevronLeft = IAVIS_SHAPE_KIND2D_CHEVRON_LEFT,
    Line = IAVIS_SHAPE_KIND2D_LINE, ///< interprets (x, y, w, h) as (x0, y0, x1, y1)
  };

  inline constexpr std::uint32_t CARD_FLAG_RECESSED_SLOT = IAVIS_CARD_FLAG_RECESSED_SLOT;
  inline constexpr std::uint32_t CARD_FLAG_ERROR = IAVIS_CARD_FLAG_ERROR;
  inline constexpr std::uint32_t CARD_FLAG_SELECTED = IAVIS_CARD_FLAG_SELECTED;
  inline constexpr std::uint32_t CARD_FLAG_HIDDEN = IAVIS_CARD_FLAG_HIDDEN;
  inline constexpr std::uint32_t CARD_SHAPE_SHIFT = IAVIS_CARD_SHAPE_SHIFT;
  inline constexpr std::uint32_t CARD_SHAPE_MASK = IAVIS_CARD_SHAPE_MASK;
  inline constexpr std::uint32_t MARKER_FLAG_RIGHT = IAVIS_MARKER_FLAG_RIGHT;
  inline constexpr std::uint32_t MARKER_FLAG_CHEVRON = IAVIS_MARKER_FLAG_CHEVRON;
  inline constexpr std::uint32_t MARKER_FLAG_CONNECTED = IAVIS_MARKER_FLAG_CONNECTED;
  inline constexpr std::uint32_t MARKER_OWNER_SHIFT = IAVIS_MARKER_OWNER_SHIFT;
  inline constexpr std::uint32_t BEZIER_FLAG_HIGHLIGHT = IAVIS_BEZIER_FLAG_HIGHLIGHT;
  inline constexpr std::uint32_t BEZIER_FLAG_HIDDEN = IAVIS_BEZIER_FLAG_HIDDEN;
  inline constexpr std::uint32_t BEZIER_FLAG_RAIL = IAVIS_BEZIER_FLAG_RAIL;

  struct alignas(16) Card2D
  {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    std::uint32_t header_rgba = 0;
    std::uint32_t flags = 0;
    std::uint32_t marker_start = 0;
    std::uint32_t marker_count = 0;
  };

  struct alignas(16) Marker2D
  {
    float world_x = 0.0f;
    float world_y = 0.0f;
    std::uint32_t rgba = 0;
    std::uint32_t marker_flags = 0;
  };

  struct alignas(16) Bezier2D
  {
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
    std::uint32_t rgba = 0;
    std::uint32_t src_card = 0;
    std::uint32_t dst_card = 0;
    std::uint32_t flags = 0;
  };

  struct alignas(16) Primitive2D
  {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    std::uint32_t fill_rgba = 0;
    std::uint32_t border_rgba = 0;
    std::uint32_t params = 0;
    std::uint32_t z_order = 0;
  };

  struct alignas(16) Cluster2D
  {
    float min_x = 0.0f;
    float min_y = 0.0f;
    float max_x = 0.0f;
    float max_y = 0.0f;
    std::uint32_t avg_rgba = 0;
    std::uint32_t item_count = 0;
    float density = 0.0f;
    std::uint32_t pad = 0;
  };

  struct alignas(16) GlyphQuad
  {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    std::uint32_t uv_min = 0;
    std::uint32_t uv_max = 0;
    std::uint32_t rgba = 0;
    std::uint32_t owner_id = INVALID_INDEX;
  };

  static_assert(sizeof(Card2D) == sizeof(IavisCard2D));
  static_assert(sizeof(Marker2D) == sizeof(IavisMarker2D));
  static_assert(sizeof(Bezier2D) == sizeof(IavisBezier2D));
  static_assert(sizeof(Primitive2D) == sizeof(IavisPrimitive2D));
  static_assert(sizeof(Cluster2D) == sizeof(IavisCluster2D));
  static_assert(sizeof(GlyphQuad) == sizeof(IavisGlyphQuad));

  /** @brief A connector that is being dragged. */
  struct OverlayWire2D
  {
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
    std::uint32_t rgba = 0xFFFFFFFF;
    /** @brief Whether its end is at a marker. */
    bool is_snapped = false;
  };

  struct Aabb2D
  {
    float min_x = 1e30f;
    float min_y = 1e30f;
    float max_x = -1e30f;
    float max_y = -1e30f;

    [[nodiscard]] constexpr auto is_valid() const -> bool
    {
      return min_x <= max_x && min_y <= max_y;
    }

    constexpr auto expand(float x0, float y0, float x1, float y1) -> void
    {
      min_x = x0 < min_x ? x0 : min_x;
      min_y = y0 < min_y ? y0 : min_y;
      max_x = x1 > max_x ? x1 : max_x;
      max_y = y1 > max_y ? y1 : max_y;
    }

    [[nodiscard]] constexpr auto contains(float x, float y) const -> bool
    {
      return x >= min_x && x <= max_x && y >= min_y && y <= max_y;
    }
  };

  [[nodiscard]] constexpr auto pack_rgba8(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a = 255)
      -> std::uint32_t
  {
    return static_cast<std::uint32_t>(r) | (static_cast<std::uint32_t>(g) << 8) |
           (static_cast<std::uint32_t>(b) << 16) | (static_cast<std::uint32_t>(a) << 24);
  }

  [[nodiscard]] constexpr auto pack_marker_flags(std::uint32_t owner_card_id, bool is_right, bool is_chevron,
                                                 bool is_connected = false) -> std::uint32_t
  {
    return (owner_card_id << MARKER_OWNER_SHIFT) | (is_connected ? MARKER_FLAG_CONNECTED : 0) |
           (is_chevron ? MARKER_FLAG_CHEVRON : 0) | (is_right ? MARKER_FLAG_RIGHT : 0);
  }

  [[nodiscard]] constexpr auto marker_owner(const Marker2D &marker) -> std::uint32_t
  {
    return marker.marker_flags >> MARKER_OWNER_SHIFT;
  }

  [[nodiscard]] constexpr auto with_card_shape(std::uint32_t flags, CardShape2D shape) -> std::uint32_t
  {
    return (flags & ~CARD_SHAPE_MASK) | (static_cast<std::uint32_t>(shape) << CARD_SHAPE_SHIFT);
  }

  [[nodiscard]] inline auto pack_primitive_params(ShapeKind2D kind, std::uint8_t radius_world = 0,
                                                  float border_px = 0.0f, bool hidden = false) -> std::uint32_t
  {
    return iavis_pack_primitive_params(static_cast<IavisShapeKind2D>(kind), radius_world, border_px, hidden);
  }

  /** @brief "#RRGGBB", "#RRGGBBAA" or "#RGB", also without the "#". Nothing if it is none of them. */
  [[nodiscard]] inline auto parse_hex_color(const std::string &text) -> std::optional<std::uint32_t>
  {
    std::uint32_t rgba = 0;
    if (!iavis_parse_hex_color(text.c_str(), &rgba))
      return std::nullopt;
    return rgba;
  }

  /** @brief Precise also far away from 0. */
  struct Camera2D
  {
    double origin_x = 0.0;
    double origin_y = 0.0;
    float zoom = 1.0f;
    float viewport_w = 1280.0f;
    float viewport_h = 720.0f;
    float dpr = 1.0f;

    auto set_viewport(float css_w, float css_h, float device_pixel_ratio) -> void
    {
      change([&](IavisCamera2D *camera) { iavis_camera2d_set_viewport(camera, css_w, css_h, device_pixel_ratio); });
    }

    auto pan_screen_delta(float dx, float dy) -> void
    {
      change([&](IavisCamera2D *camera) { iavis_camera2d_pan(camera, dx, dy); });
    }

    auto zoom_at_screen(float screen_x, float screen_y, float zoom_factor) -> void
    {
      change([&](IavisCamera2D *camera) { iavis_camera2d_zoom_at(camera, screen_x, screen_y, zoom_factor); });
    }

    auto fit_bounds(const Aabb2D &bounds, float padding_px = 48.0f) -> void
    {
      const IavisAabb2D area{bounds.min_x, bounds.min_y, bounds.max_x, bounds.max_y};
      change([&](IavisCamera2D *camera) { iavis_camera2d_fit(camera, &area, padding_px); });
    }

    [[nodiscard]] auto screen_to_world_x(float x) const -> float
    {
      return static_cast<float>(origin_x + static_cast<double>(x) / static_cast<double>(zoom));
    }

    [[nodiscard]] auto screen_to_world_y(float y) const -> float
    {
      return static_cast<float>(origin_y + static_cast<double>(y) / static_cast<double>(zoom));
    }

    [[nodiscard]] auto world_to_screen_x(float x) const -> float
    {
      return static_cast<float>((static_cast<double>(x) - origin_x) * static_cast<double>(zoom));
    }

    [[nodiscard]] auto world_to_screen_y(float y) const -> float
    {
      return static_cast<float>((static_cast<double>(y) - origin_y) * static_cast<double>(zoom));
    }

    [[nodiscard]] auto visible_bounds(float margin_world = 0.0f) const -> Aabb2D
    {
      const IavisCamera2D camera = to_c();
      const IavisAabb2D area = iavis_camera2d_get_visible_bounds(&camera, margin_world);
      return {area.min_x, area.min_y, area.max_x, area.max_y};
    }

    [[nodiscard]] auto lod_level() const -> LodLevel
    {
      const IavisCamera2D camera = to_c();
      return static_cast<LodLevel>(iavis_camera2d_get_lod_level(&camera));
    }

    [[nodiscard]] auto to_c() const -> IavisCamera2D
    {
      return {origin_x, origin_y, zoom, viewport_w, viewport_h, dpr};
    }

private:
    template<typename F> auto change(F &&function) -> void
    {
      IavisCamera2D camera = to_c();
      function(&camera);
      origin_x = camera.origin_x;
      origin_y = camera.origin_y;
      zoom = camera.zoom;
      viewport_w = camera.viewport_w;
      viewport_h = camera.viewport_h;
      dpr = camera.dpr;
    }
  };

  struct TextOptions
  {
    float font_size = 14.0f;
    float max_width = 1.0e30f;
    std::uint32_t rgba = 0xFFFFFFFF;
    TextAlign align = TextAlign::Left;
    std::uint32_t owner_id = INVALID_INDEX;
    /** @brief The most that `out` may have in the end. */
    std::uint32_t max_glyph_count = 1u << 18;
  };

  [[nodiscard]] inline auto measure_text(const std::string &text, float font_size) -> float
  {
    return iavis_measure_text(text.c_str(), font_size);
  }

  /** @brief Adds one line of text to `out`. */
  inline auto append_text(const std::string &text, float x, float center_y, const TextOptions &options,
                          std::vector<GlyphQuad> &out) -> void
  {
    const std::size_t old_size = out.size();
    if (old_size >= options.max_glyph_count)
      return;
    const std::size_t room = options.max_glyph_count - old_size;
    const std::size_t wanted = text.size() < room ? text.size() : room;
    IavisTextOptions in = iavis_text_options_init();
    in.font_size = options.font_size;
    in.max_width = options.max_width;
    in.rgba = options.rgba;
    in.align = static_cast<IavisTextAlign>(options.align);
    in.owner_id = options.owner_id;
    out.resize(old_size + wanted);
    const std::uint32_t written =
        iavis_layout_text(text.c_str(), x, center_y, &in, reinterpret_cast<IavisGlyphQuad *>(out.data() + old_size),
                          static_cast<std::uint32_t>(wanted));
    out.resize(old_size + written);
  }

  // -----------------------------------------------------------------------------
  // 2D: scene and canvas
  // -----------------------------------------------------------------------------

  /** @brief A graph that can be edited. Its lists are shown by functions, and changed only by the others. */
  class Scene2D
  {
public:
    Scene2D()
    {
      IavisScene2D *made = nullptr;
      iavis_scene2d_create(&made, nullptr);
      m_handle.reset(made);
    }

    auto clear() -> void
    {
      iavis_scene2d_clear(m_handle.get());
    }

    auto add_card(const Card2D &card) -> std::uint32_t
    {
      return iavis_scene2d_add_card(m_handle.get(), detail::same<IavisCard2D>(&card));
    }

    auto add_marker(const Marker2D &marker) -> std::uint32_t
    {
      return iavis_scene2d_add_marker(m_handle.get(), detail::same<IavisMarker2D>(&marker));
    }

    auto add_connector(std::uint32_t src_marker, std::uint32_t dst_marker, std::uint32_t rgba, std::uint32_t flags = 0)
        -> std::uint32_t
    {
      return iavis_scene2d_add_connector(m_handle.get(), src_marker, dst_marker, rgba, flags);
    }

    [[nodiscard]] auto finalize() -> Result<void>
    {
      IavisError *error = nullptr;
      const IavisStatus status = iavis_scene2d_finalize(m_handle.get(), &error);
      return detail::done(status, error);
    }

    [[nodiscard]] auto cards() const -> Span<const Card2D>
    {
      std::uint32_t count = 0;
      const IavisCard2D *items = iavis_scene2d_get_cards(m_handle.get(), &count);
      return {reinterpret_cast<const Card2D *>(items), count};
    }

    [[nodiscard]] auto markers() const -> Span<const Marker2D>
    {
      std::uint32_t count = 0;
      const IavisMarker2D *items = iavis_scene2d_get_markers(m_handle.get(), &count);
      return {reinterpret_cast<const Marker2D *>(items), count};
    }

    [[nodiscard]] auto beziers() const -> Span<const Bezier2D>
    {
      std::uint32_t count = 0;
      const IavisBezier2D *items = iavis_scene2d_get_connectors(m_handle.get(), &count);
      return {reinterpret_cast<const Bezier2D *>(items), count};
    }

    [[nodiscard]] auto selection() const -> Span<const std::uint32_t>
    {
      std::uint32_t count = 0;
      const std::uint32_t *items = iavis_scene2d_get_selection(m_handle.get(), &count);
      return {items, count};
    }

    [[nodiscard]] auto primary() const -> std::uint32_t
    {
      return iavis_scene2d_get_primary(m_handle.get());
    }

    [[nodiscard]] auto connectors_of(std::uint32_t card) const -> std::vector<std::uint32_t>
    {
      std::vector<std::uint32_t> found(iavis_scene2d_get_connectors_of(m_handle.get(), card, nullptr, 0));
      iavis_scene2d_get_connectors_of(m_handle.get(), card, found.data(), detail::count(Span<std::uint32_t>(found)));
      return found;
    }

    auto move_card(std::uint32_t card, float x, float y, std::uint64_t now_ns = 0) -> bool
    {
      return iavis_scene2d_move_card(m_handle.get(), card, x, y, now_ns);
    }

    auto resize_card(std::uint32_t card, float w, float h, std::uint64_t now_ns = 0) -> bool
    {
      return iavis_scene2d_resize_card(m_handle.get(), card, w, h, now_ns);
    }

    auto set_card_look(std::uint32_t card, std::uint32_t header_rgba, std::uint32_t flags) -> bool
    {
      return iavis_scene2d_set_card_look(m_handle.get(), card, header_rgba, flags);
    }

    /** @brief Gives the connectors that were hidden with it, to restore them after the card. */
    auto hide_card(std::uint32_t card, std::uint64_t now_ns = 0) -> std::optional<std::vector<std::uint32_t>>
    {
      std::vector<std::uint32_t> attached = connectors_of(card);
      if (!iavis_scene2d_hide_card(m_handle.get(), card, now_ns))
        return std::nullopt;
      return attached;
    }

    auto restore_card(std::uint32_t card, std::uint64_t now_ns = 0) -> bool
    {
      return iavis_scene2d_restore_card(m_handle.get(), card, now_ns);
    }

    auto hide_connector(std::uint32_t connector) -> bool
    {
      return iavis_scene2d_hide_connector(m_handle.get(), connector);
    }

    auto restore_connector(std::uint32_t connector) -> bool
    {
      return iavis_scene2d_restore_connector(m_handle.get(), connector);
    }

    auto select_only(std::uint32_t card) -> void
    {
      iavis_scene2d_select_only(m_handle.get(), card);
    }

    auto toggle_selected(std::uint32_t card) -> void
    {
      iavis_scene2d_toggle_selected(m_handle.get(), card);
    }

    [[nodiscard]] auto pick_card(float x, float y) const -> std::uint32_t
    {
      return iavis_scene2d_pick_card(m_handle.get(), x, y);
    }

    [[nodiscard]] auto pick_marker(float x, float y, float radius) const -> std::uint32_t
    {
      return iavis_scene2d_pick_marker(m_handle.get(), x, y, radius);
    }

    [[nodiscard]] auto pick_connector(float x, float y, float radius) const -> std::uint32_t
    {
      return iavis_scene2d_pick_connector(m_handle.get(), x, y, radius);
    }

    [[nodiscard]] auto cards_in(const Aabb2D &area, std::uint32_t max_count) const -> std::vector<std::uint32_t>
    {
      const IavisAabb2D wanted{area.min_x, area.min_y, area.max_x, area.max_y};
      const std::uint32_t most = detail::count(cards());
      std::vector<std::uint32_t> found(max_count < most ? max_count : most);
      found.resize(
          iavis_scene2d_get_cards_in(m_handle.get(), &wanted, found.data(), detail::count(Span<std::uint32_t>(found))));
      return found;
    }

    [[nodiscard]] auto clusters_in(const Aabb2D &area, float zoom, float max_pixels, std::uint32_t max_count) const
        -> std::vector<Cluster2D>
    {
      const IavisAabb2D wanted{area.min_x, area.min_y, area.max_x, area.max_y};
      const std::uint32_t most = detail::count(cards());
      std::vector<Cluster2D> found(max_count < most ? max_count : most);
      found.resize(iavis_scene2d_get_clusters_in(m_handle.get(), &wanted, zoom, max_pixels,
                                                 reinterpret_cast<IavisCluster2D *>(found.data()),
                                                 detail::count(Span<Cluster2D>(found))));
      return found;
    }

    auto rebuild_if_due(bool is_interacting, std::uint64_t now_ns) -> bool
    {
      return iavis_scene2d_rebuild_if_due(m_handle.get(), is_interacting, now_ns);
    }

private:
    friend class Canvas2D;

    detail::Handle<IavisScene2D, iavis_scene2d_destroy> m_handle;
  };

  /** @brief What has changed in lists of your own since the last picture. */
  struct DirtyPatches2D
  {
    std::vector<std::uint32_t> cards;
    std::vector<std::uint32_t> markers;
    std::vector<std::uint32_t> beziers;
    std::vector<std::uint32_t> primitives;

    auto clear() -> void
    {
      cards.clear();
      markers.clear();
      beziers.clear();
      primitives.clear();
    }
  };

  struct Canvas2DSceneData
  {
    Span<const Card2D> cards{};
    Span<const Marker2D> markers{};
    Span<const Bezier2D> beziers{};
    Span<const Primitive2D> primitives{};
    /** @brief Another number sends everything again. */
    std::uint64_t generation = 0;
  };

  struct Canvas2DFrameParams
  {
    Camera2D camera{};
    LodLevel lod = LodLevel::Full;
    float time_in_seconds = 0.0f;
    float background[4] = {0.039f, 0.043f, 0.055f, 1.0f};
    bool has_grid = true;
    std::uint32_t selected_card = INVALID_INDEX;
    std::uint32_t hovered_card = INVALID_INDEX;
    std::uint32_t dragged_card = INVALID_INDEX;
    std::uint32_t selected_bezier = INVALID_INDEX;
    std::uint32_t hovered_marker = INVALID_INDEX;
    std::uint32_t snap_marker = INVALID_INDEX;
    /** @brief Only for LodLevel::Clusters. */
    Span<const Cluster2D> clusters{};
    /** @brief Only for LodLevel::Full. */
    Span<const GlyphQuad> glyphs{};
    /** @brief On top of everything else. */
    Span<const Primitive2D> overlay_primitives{};
    std::optional<OverlayWire2D> overlay_wire{};
  };

  struct Canvas2DOptions
  {
    std::string app_name = "IAVis";
    bool has_validation = false;
    std::uint32_t width = 1280;
    std::uint32_t height = 720;
    /** @brief Without one, the pictures are not shown, but can be read. */
    CreateSurface create_surface = nullptr;
    /** @brief create_surface gets it. */
    void *user_data = nullptr;
  };

  /** @brief Draws cards, connectors and text. For one thread at a time. */
  class Canvas2D
  {
public:
    [[nodiscard]] static auto create(const Canvas2DOptions &options = {}) -> Result<Canvas2D>
    {
      IavisCanvas2DOptions wanted = iavis_canvas2d_options_init();
      wanted.app_name = options.app_name.c_str();
      wanted.has_validation = options.has_validation;
      wanted.width = options.width;
      wanted.height = options.height;
      wanted.create_surface = options.create_surface;
      wanted.user_data = options.user_data;
      IavisCanvas2D *made = nullptr;
      IavisError *error = nullptr;
      if (const IavisStatus status = iavis_canvas2d_create(&wanted, &made, &error); status != IAVIS_STATUS_OK)
        return detail::take(status, error);
      return Canvas2D(made);
    }

    /**
     * @brief Draws one picture. False if the window cannot be drawn on just now.
     *
     * `dirty` is empty afterwards, unless nothing was drawn.
     */
    [[nodiscard]] auto draw(const Canvas2DSceneData &scene, DirtyPatches2D &dirty, const Canvas2DFrameParams &params)
        -> Result<bool>
    {
      IavisCanvas2DSceneData in = iavis_canvas2d_scene_data_init();
      in.cards = detail::same<IavisCard2D>(scene.cards.data());
      in.card_count = detail::count(scene.cards);
      in.markers = detail::same<IavisMarker2D>(scene.markers.data());
      in.marker_count = detail::count(scene.markers);
      in.beziers = detail::same<IavisBezier2D>(scene.beziers.data());
      in.bezier_count = detail::count(scene.beziers);
      in.primitives = detail::same<IavisPrimitive2D>(scene.primitives.data());
      in.primitive_count = detail::count(scene.primitives);
      in.changed_cards = dirty.cards.data();
      in.changed_card_count = detail::count(Span<const std::uint32_t>(dirty.cards));
      in.changed_markers = dirty.markers.data();
      in.changed_marker_count = detail::count(Span<const std::uint32_t>(dirty.markers));
      in.changed_beziers = dirty.beziers.data();
      in.changed_bezier_count = detail::count(Span<const std::uint32_t>(dirty.beziers));
      in.changed_primitives = dirty.primitives.data();
      in.changed_primitive_count = detail::count(Span<const std::uint32_t>(dirty.primitives));
      in.generation = scene.generation;
      Result<bool> result = draw_data(in, params);
      if (result.is_err())
        return result;
      const bool is_drawn = std::move(result).unwrap();
      if (is_drawn)
        dirty.clear();
      return is_drawn;
    }

    /** @brief The same for a scene, which knows what has changed. */
    [[nodiscard]] auto draw(Scene2D &scene, const Canvas2DFrameParams &params) -> Result<bool>
    {
      IavisCanvas2DSceneData in = iavis_canvas2d_scene_data_init();
      in.scene = scene.m_handle.get();
      return draw_data(in, params);
    }

    [[nodiscard]] auto resize(std::uint32_t width, std::uint32_t height) -> Result<void>
    {
      IavisError *error = nullptr;
      const IavisStatus status = iavis_canvas2d_resize(m_handle.get(), width, height, &error);
      return detail::done(status, error);
    }

    [[nodiscard]] auto screen_size() const -> Size
    {
      const IavisSize size = iavis_canvas2d_get_screen_size(m_handle.get());
      return {size.width, size.height};
    }

    /** @brief Needs width * height * 4 bytes. */
    [[nodiscard]] auto read_screen_into(Span<std::uint8_t> out) -> Result<void>
    {
      IavisError *error = nullptr;
      const IavisStatus status = iavis_canvas2d_read_screen(m_handle.get(), out.data(), out.size(), &error);
      return detail::done(status, error);
    }

    /** @brief Whether blue comes first in what read_screen_into() gives, and not red. */
    [[nodiscard]] auto is_screen_bgr() const -> bool
    {
      return iavis_canvas2d_is_screen_bgr(m_handle.get());
    }

private:
    [[nodiscard]] auto draw_data(const IavisCanvas2DSceneData &data, const Canvas2DFrameParams &params) -> Result<bool>
    {
      IavisCanvas2DFrameParams in = iavis_canvas2d_frame_params_init();
      in.camera = params.camera.to_c();
      in.lod = static_cast<IavisLodLevel>(params.lod);
      std::memcpy(in.background, params.background, sizeof(in.background));
      in.time_in_seconds = params.time_in_seconds;
      in.has_grid = params.has_grid;
      in.selected_card = params.selected_card;
      in.hovered_card = params.hovered_card;
      in.dragged_card = params.dragged_card;
      in.selected_bezier = params.selected_bezier;
      in.hovered_marker = params.hovered_marker;
      in.snap_marker = params.snap_marker;
      in.clusters = detail::same<IavisCluster2D>(params.clusters.data());
      in.cluster_count = detail::count(params.clusters);
      in.glyphs = detail::same<IavisGlyphQuad>(params.glyphs.data());
      in.glyph_count = detail::count(params.glyphs);
      in.overlay_primitives = detail::same<IavisPrimitive2D>(params.overlay_primitives.data());
      in.overlay_primitive_count = detail::count(params.overlay_primitives);
      IavisOverlayWire2D wire{};
      if (params.overlay_wire)
      {
        const OverlayWire2D &from = *params.overlay_wire;
        wire = {from.x0, from.y0, from.x1, from.y1, from.rgba, from.is_snapped};
        in.overlay_wire = &wire;
      }
      bool is_drawn = false;
      IavisError *error = nullptr;
      const IavisStatus status = iavis_canvas2d_draw(m_handle.get(), &data, &in, &is_drawn, &error);
      return detail::drawn(status, error, is_drawn);
    }

    explicit Canvas2D(IavisCanvas2D *handle) : m_handle(handle)
    {
    }

    detail::Handle<IavisCanvas2D, iavis_canvas2d_destroy> m_handle;
  };
} // namespace iavis
