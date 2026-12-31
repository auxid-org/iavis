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
 * @file iavis.h
 * @brief The IAVis C API (C99).
 *
 * Conventions, the same in all C libraries of auxid-org:
 * - Functions that can fail return an IavisStatus. 0 (IAVIS_STATUS_OK) is success. The numbers mean the same in every
 *   library, and new ones may come: accept those that you do not know.
 * - Their last parameter is an optional `IavisError **out_error`. After a failure it has the text, and you free it with
 *   iavis_error_destroy(). After a success it is NULL. Pass NULL if you do not need it.
 * - After a failure, every other out_ parameter is NULL or 0.
 * - What you get as an `out_` pointer to a handle is yours. Free it with its _destroy function, which takes NULL too.
 *   Contexts and scenes can be destroyed in any order.
 * - Geometries, textures and the like are numbers in a struct, which can be copied. The scene ends everything that is
 *   left when it goes. A number from before that is an error wherever it is used, and never means something newer. 0 is
 *   none.
 * - Get a struct of options from its _init function, which sets the defaults. NULL instead of options means all
 * defaults.
 * - Text is UTF-8 and ends in NUL. NULL is an empty text.
 * - A context and its scenes are for one thread at a time, and so is a canvas. Different ones can be used at the same
 *   time.
 * - A handle of this library must not be given to another copy of it, nor to IAGHI: the device stays inside.
 *
 * There are two parts: iavis_context_ and iavis_scene_ draw in 3D, and iavis_canvas2d_ and iavis_scene2d_ draw graphs
 * of cards in 2D. Only the module has the GUI, because the functions of Dear ImGui are C++.
 */

#ifndef IAVIS_IAVIS_H
#define IAVIS_IAVIS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(IAVIS_SHARED_BUILD)
#  if defined(_WIN32) || defined(__CYGWIN__)
#    if defined(IAVIS_BUILDING_LIBRARY)
#      define IAVIS_API __declspec(dllexport)
#    else
#      define IAVIS_API __declspec(dllimport)
#    endif
#  elif defined(IAVIS_BUILDING_LIBRARY)
#    define IAVIS_API __attribute__((visibility("default")))
#  else
#    define IAVIS_API
#  endif
#else
#  define IAVIS_API
#endif

#ifdef __cplusplus
extern "C"
{
#endif

  /* ---- Version ---- */

#define IAVIS_VERSION_MAJOR 0
#define IAVIS_VERSION_MINOR 1
#define IAVIS_VERSION_PATCH 0

/** @brief Packs a version as (major << 22) | (minor << 12) | patch. */
#define IAVIS_MAKE_VERSION(major, minor, patch)                                                                        \
  ((((uint32_t) (major)) << 22) | (((uint32_t) (minor)) << 12) | ((uint32_t) (patch)))

/** @brief The version of this header. */
#define IAVIS_HEADER_VERSION IAVIS_MAKE_VERSION(IAVIS_VERSION_MAJOR, IAVIS_VERSION_MINOR, IAVIS_VERSION_PATCH)

  /** @brief The version of the linked library, packed like IAVIS_MAKE_VERSION. */
  IAVIS_API uint32_t iavis_version(void);

  /* ---- Status and errors ---- */

  typedef int32_t IavisStatus;
#define IAVIS_STATUS_OK 0                 /**< No error. */
#define IAVIS_STATUS_INVALID_ARGUMENT 1   /**< The caller passed something wrong. */
#define IAVIS_STATUS_OUT_OF_MEMORY 2      /**< There is not enough memory. */
#define IAVIS_STATUS_IO_ERROR 3           /**< A file or a device failed. */
#define IAVIS_STATUS_UNSUPPORTED 4        /**< The system cannot do this. */
#define IAVIS_STATUS_PARSE_ERROR 5        /**< The input is malformed. */
#define IAVIS_STATUS_LIMIT_EXCEEDED 6     /**< More than a limit allows. */
#define IAVIS_STATUS_VALIDATION_FAILED 7  /**< It could be read, but breaks a rule. */
#define IAVIS_STATUS_CANCELLED 8          /**< The caller asked to stop. */
#define IAVIS_STATUS_INTERNAL 9           /**< A bug in the library. */
#define IAVIS_STATUS_NOT_FOUND 10         /**< There is no such thing. */
#define IAVIS_STATUS_TIMEOUT 11           /**< The time was over. */
#define IAVIS_STATUS_CLOSED 12            /**< The other side is gone. */
#define IAVIS_STATUS_PERMISSION_DENIED 13 /**< The system does not allow it. */
#define IAVIS_STATUS_ALREADY_EXISTS 14    /**< It is there already. */
#define IAVIS_STATUS_INVALID_STATE 15     /**< Not now, or not in this order. */
#define IAVIS_STATUS_FAILED 16            /**< Something else. The text says what. */

  /** @brief A stable name for a status, such as "not_found". "unknown" for other numbers. */
  IAVIS_API const char *iavis_status_name(IavisStatus status);

  /** @brief IAVIS_STATUS_OK if the linked library fits this header: pass IAVIS_HEADER_VERSION. */
  IAVIS_API IavisStatus iavis_check_version(uint32_t header_version);

  /** @brief Text with its size in bytes. It also ends in NUL. */
  typedef struct IavisText
  {
    const char *data;
    uint32_t size;
  } IavisText;

  /** @brief What went wrong in one call. */
  typedef struct IavisError IavisError;
  IAVIS_API IavisStatus iavis_error_get_status(const IavisError *error);
  IAVIS_API IavisText iavis_error_get_message(const IavisError *error);
  IAVIS_API void iavis_error_destroy(IavisError *error);

  /** @brief Gets the message of a bug in IAVis, and where it was found. */
  typedef void (*IavisPanicHook)(const char *message, const char *file, uint32_t line);

  /**
   * @brief Sets what is called before a bug that IAVis finds in itself ends the program, for example to log it.
   *
   * The program ends in any case. NULL removes the hook. Mistakes in the calls never lead here: they give a status.
   */
  IAVIS_API void iavis_set_panic_hook(IavisPanicHook hook);

  /* ---- 3D: values ---- */

  typedef struct IavisSize
  {
    uint32_t width;
    uint32_t height;
  } IavisSize;

  /** @brief The same layout as IamathVec3. */
  typedef struct IavisVec3
  {
    float x, y, z;
  } IavisVec3;

  /** @brief Column by column, the same layout as IamathMat4. The last column has the translation. */
  typedef struct IavisMat4
  {
    float values[16];
  } IavisMat4;

  static inline IavisMat4 iavis_mat4_identity(void)
  {
    IavisMat4 value;
    memset(&value, 0, sizeof(value));
    value.values[0] = value.values[5] = value.values[10] = value.values[15] = 1.0f;
    return value;
  }

  /** @brief Red, green and blue from 0 to 1, in linear light. */
  typedef struct IavisColor
  {
    float r, g, b;
  } IavisColor;

  typedef struct IavisGeometry
  {
    uint64_t value;
  } IavisGeometry;

  typedef struct IavisTexture
  {
    uint64_t value;
  } IavisTexture;

  typedef struct IavisMaterial
  {
    uint64_t value;
  } IavisMaterial;

  typedef struct IavisEntity
  {
    uint64_t value;
  } IavisEntity;

  /**
   * @brief Makes what a window is drawn on.
   *
   * instance is a VkInstance, and the result a VkSurfaceKHR, or NULL if it failed. The context owns it afterwards.
   */
  typedef void *(*IavisCreateSurface)(void *instance, void *user_data);

  /** @brief What iavis_context_create() makes. */
  typedef struct IavisContextOptions
  {
    uint32_t struct_size; /**< Set by the _init function. */
    const char *app_name;
    bool has_validation; /**< Turns on the checks of the driver, which are slow. What they find is logged. */
    uint32_t width;      /**< Of the window, or of the picture if there is none. */
    uint32_t height;
    IavisCreateSurface create_surface; /**< Without one it draws off-screen, and the picture can be read. */
    void *user_data;                   /**< create_surface gets it. */
    uint32_t max_texture_count;        /**< For each scene. Two textures and two materials are always there. */
    uint32_t max_material_count;
    uint32_t max_entity_count; /**< What one picture can show. The rest is left out. */
  } IavisContextOptions;

  static inline IavisContextOptions iavis_context_options_init(void)
  {
    IavisContextOptions value;
    memset(&value, 0, sizeof(value));
    value.struct_size = (uint32_t) sizeof(value);
    value.app_name = "IAVis";
    value.width = 1280;
    value.height = 720;
    value.max_texture_count = 1000;
    value.max_material_count = 1000;
    value.max_entity_count = 100000;
    return value;
  }

  typedef struct IavisLight
  {
    IavisVec3 position;
    IavisVec3 target;  /**< Where it shines, which only matters for the shadows. */
    IavisVec3 ambient; /**< Added everywhere, also where the light does not come. */
    IavisVec3 diffuse;
    IavisVec3 specular;
  } IavisLight;

  /** @brief A white light at 0, 0, 0. */
  static inline IavisLight iavis_light_init(void)
  {
    IavisLight value;
    memset(&value, 0, sizeof(value));
    value.diffuse.x = value.diffuse.y = value.diffuse.z = 1.0f;
    value.specular = value.diffuse;
    return value;
  }

  typedef struct IavisGeometryVertex
  {
    IavisVec3 position;
    float u;
    IavisVec3 normal;
    float v;
  } IavisGeometryVertex;

  /** @brief What iavis_scene_create_texture() makes. */
  typedef struct IavisTextureOptions
  {
    uint32_t struct_size; /**< Set by the _init function. */
    uint32_t width;
    uint32_t height;
    const void *texels; /**< Red, green, blue and alpha of each texel in sRGB, one byte each, row by row. */
    uint64_t size;      /**< Of the texels: width * height * 4 bytes. */
    bool has_mip_maps;  /**< Smaller copies, for a better picture of what is far away. */
  } IavisTextureOptions;

  static inline IavisTextureOptions iavis_texture_options_init(void)
  {
    IavisTextureOptions value;
    memset(&value, 0, sizeof(value));
    value.struct_size = (uint32_t) sizeof(value);
    value.has_mip_maps = true;
    return value;
  }

  /** @brief What iavis_scene_create_material() makes. */
  typedef struct IavisMaterialOptions
  {
    uint32_t struct_size; /**< Set by the _init function. */
    IavisTexture texture; /**< None is the default texture. */
    IavisColor color;     /**< The texture is multiplied with it. */
  } IavisMaterialOptions;

  static inline IavisMaterialOptions iavis_material_options_init(void)
  {
    IavisMaterialOptions value;
    memset(&value, 0, sizeof(value));
    value.struct_size = (uint32_t) sizeof(value);
    value.color.r = value.color.g = value.color.b = 1.0f;
    return value;
  }

  typedef struct IavisContext IavisContext; /**< A GPU, what it draws on, the camera and the lights. */
  typedef struct IavisScene IavisScene;     /**< Entities, and what they are made of. */

/** @brief More lights are an error. */
#define IAVIS_MAX_LIGHT_COUNT 4

  /* ---- 3D: context ---- */

  IAVIS_API IavisStatus iavis_context_create(const IavisContextOptions *options, IavisContext **out_context,
                                             IavisError **out_error);
  IAVIS_API void iavis_context_destroy(IavisContext *context);
  /** @brief After the size of the window has changed. */
  IAVIS_API IavisStatus iavis_context_resize(IavisContext *context, uint32_t width, uint32_t height,
                                             IavisError **out_error);
  IAVIS_API IavisSize iavis_context_get_screen_size(const IavisContext *context);
  /**
   * @brief Gives the last picture, row by row, with 4 bytes for each point.
   *
   * Off-screen, these are red, green, blue and alpha in sRGB.
   *
   * @param size width * height * 4 bytes.
   */
  IAVIS_API IavisStatus iavis_context_read_screen(IavisContext *context, void *buffer, uint64_t size,
                                                  IavisError **out_error);
  IAVIS_API void iavis_context_set_background_color(IavisContext *context, IavisColor color);
  /** @brief From the world to the camera, for example of iamath_mat4_look_at(). */
  IAVIS_API void iavis_context_set_view(IavisContext *context, const IavisMat4 *view);
  /** @brief With depths from 0 to 1. */
  IAVIS_API void iavis_context_set_projection(IavisContext *context, const IavisMat4 *projection);
  /** @brief Replaces all lights. Without any, everything has just its color. */
  IAVIS_API IavisStatus iavis_context_set_lights(IavisContext *context, const IavisLight *lights, uint32_t count,
                                                 IavisError **out_error);
  /** @brief Whether the first light casts shadows, up to 100 units away, and in the 90 degrees around where it shines.
   */
  IAVIS_API void iavis_context_set_has_shadows(IavisContext *context, bool has_shadows);
  /** @brief How much closer to the light something must be to cast one, in the units of the world. Starts at 0.05. */
  IAVIS_API void iavis_context_set_shadow_bias(IavisContext *context, float bias);

  /* ---- 3D: scene ---- */

  /** @brief Keeps what it needs of its context. */
  IAVIS_API IavisStatus iavis_scene_create(IavisContext *context, IavisScene **out_scene, IavisError **out_error);
  /** @brief Waits for the GPU. */
  IAVIS_API void iavis_scene_destroy(IavisScene *scene);
  /**
   * @brief Draws and shows a picture, with the camera and the lights of the context.
   *
   * @param out_is_drawn Can be NULL. False after a success if the window cannot be drawn on just now, for example
   * because its size has changed. Then try again later.
   */
  IAVIS_API IavisStatus iavis_scene_draw(IavisScene *scene, bool *out_is_drawn, IavisError **out_error);
  /** @brief indices has three numbers for each triangle, which goes counterclockwise if you look at its front. */
  IAVIS_API IavisStatus iavis_scene_create_geometry(IavisScene *scene, const IavisGeometryVertex *vertices,
                                                    uint32_t vertex_count, const uint32_t *indices,
                                                    uint32_t index_count, IavisGeometry *out_geometry,
                                                    IavisError **out_error);
  /** @brief Replaces the vertices, for example of something that bends. There must be as many as before. */
  IAVIS_API IavisStatus iavis_scene_update_geometry(IavisScene *scene, IavisGeometry geometry,
                                                    const IavisGeometryVertex *vertices, uint32_t vertex_count,
                                                    IavisError **out_error);
  /** @brief Entities with it are not drawn any more. False if it was gone already. */
  IAVIS_API bool iavis_scene_destroy_geometry(IavisScene *scene, IavisGeometry geometry);
  /** @brief It belongs to the scene. */
  IAVIS_API IavisGeometry iavis_scene_get_quad_geometry(const IavisScene *scene);
  IAVIS_API IavisGeometry iavis_scene_get_cube_geometry(const IavisScene *scene);
  IAVIS_API IavisGeometry iavis_scene_get_sphere_geometry(const IavisScene *scene);
  IAVIS_API IavisGeometry iavis_scene_get_cylinder_geometry(const IavisScene *scene);
  IAVIS_API IavisStatus iavis_scene_create_texture(IavisScene *scene, const IavisTextureOptions *options,
                                                   IavisTexture *out_texture, IavisError **out_error);
  /** @brief Reads PNG, JPEG and the other formats of stb_image. */
  IAVIS_API IavisStatus iavis_scene_load_texture(IavisScene *scene, const char *path, bool has_mip_maps,
                                                 IavisTexture *out_texture, IavisError **out_error);
  /** @brief Waits for the GPU. Materials with it get the default texture. */
  IAVIS_API bool iavis_scene_destroy_texture(IavisScene *scene, IavisTexture texture);
  /** @brief A checkerboard. */
  IAVIS_API IavisTexture iavis_scene_get_default_texture(const IavisScene *scene);
  IAVIS_API IavisTexture iavis_scene_get_black_texture(const IavisScene *scene);
  IAVIS_API IavisStatus iavis_scene_create_material(IavisScene *scene, const IavisMaterialOptions *options,
                                                    IavisMaterial *out_material, IavisError **out_error);
  /** @brief Entities with it get the default material. */
  IAVIS_API bool iavis_scene_destroy_material(IavisScene *scene, IavisMaterial material);
  IAVIS_API IavisMaterial iavis_scene_get_default_material(const IavisScene *scene);
  IAVIS_API IavisMaterial iavis_scene_get_black_material(const IavisScene *scene);
  /** @brief material can be none, for the default one, and transform NULL, for none. */
  IAVIS_API IavisStatus iavis_scene_create_entity(IavisScene *scene, IavisGeometry geometry, IavisMaterial material,
                                                  const IavisMat4 *transform, IavisEntity *out_entity,
                                                  IavisError **out_error);
  IAVIS_API bool iavis_scene_destroy_entity(IavisScene *scene, IavisEntity entity);
  /** @brief From the space of the geometry to the world. */
  IAVIS_API IavisStatus iavis_scene_set_entity_transform(IavisScene *scene, IavisEntity entity,
                                                         const IavisMat4 *transform, IavisError **out_error);

  /* ---- 2D: values ---- */

/** @brief For no card, marker or connector. */
#define IAVIS_INVALID_INDEX UINT32_MAX

  /** @brief How much of a scene is drawn. The shaders know the numbers. */
  typedef int32_t IavisLodLevel;
#define IAVIS_LOD_LEVEL_FULL 0     /**< Cards with markers and text. */
#define IAVIS_LOD_LEVEL_SIMPLE 1   /**< Flat rectangles, and connectors of few pieces. */
#define IAVIS_LOD_LEVEL_CLUSTERS 2 /**< Only the clusters of a FlatBvh. */

  typedef int32_t IavisTextAlign;
#define IAVIS_TEXT_ALIGN_LEFT 0
#define IAVIS_TEXT_ALIGN_RIGHT 1
#define IAVIS_TEXT_ALIGN_CENTER 2

  /** @brief A card's outline and how it shows its colour (header_rgba is the accent). Every shape stays inside the
   * card's rectangle, so picking and culling do not depend on it. The title row is the top 30 world units. */
  typedef int32_t IavisCardShape2D;
#define IAVIS_CARD_SHAPE2D_PANEL 0       /**< rounded corners, accent spine down the left edge */
#define IAVIS_CARD_SHAPE2D_SOFT 1        /**< large radius, body tinted with the accent */
#define IAVIS_CARD_SHAPE2D_CHAMFER 2     /**< cut corners, accent rule along the top */
#define IAVIS_CARD_SHAPE2D_TAG 3         /**< right end comes to a point, tinted body */
#define IAVIS_CARD_SHAPE2D_SUBROUTINE 4  /**< accent rules just inside both side edges */
#define IAVIS_CARD_SHAPE2D_ROUND_LEFT 5  /**< left end fully rounded, accent outline */
#define IAVIS_CARD_SHAPE2D_ROUND_RIGHT 6 /**< right end fully rounded, accent outline */
#define IAVIS_CARD_SHAPE2D_FOLDER 7      /**< tab on the top left, in the accent */
#define IAVIS_CARD_SHAPE2D_NOTE 8        /**< folded top right corner */

  /** @brief Shape types supported by generic layered SDF Primitive2D. */
  typedef int32_t IavisShapeKind2D;
#define IAVIS_SHAPE_KIND2D_ROUNDED_RECT 0
#define IAVIS_SHAPE_KIND2D_CIRCLE 1
#define IAVIS_SHAPE_KIND2D_RING 2
#define IAVIS_SHAPE_KIND2D_CHEVRON_RIGHT 3
#define IAVIS_SHAPE_KIND2D_CHEVRON_LEFT 4
#define IAVIS_SHAPE_KIND2D_LINE 5 /**< interprets (x, y, w, h) as (x0, y0, x1, y1) */

/* Of IavisCard2D.flags. The bits from IAVIS_CARD_SHAPE_SHIFT on have the shape. */
#define IAVIS_CARD_FLAG_RECESSED_SLOT 0x1u
#define IAVIS_CARD_FLAG_ERROR 0x2u
#define IAVIS_CARD_FLAG_SELECTED 0x4u
#define IAVIS_CARD_FLAG_HIDDEN 0x10u
#define IAVIS_CARD_SHAPE_SHIFT 8
#define IAVIS_CARD_SHAPE_MASK 0xF00u

/* Of IavisMarker2D.marker_flags. The bits from IAVIS_MARKER_OWNER_SHIFT on have the card that owns it. */
#define IAVIS_MARKER_FLAG_RIGHT 0x1u
#define IAVIS_MARKER_FLAG_CHEVRON 0x2u
#define IAVIS_MARKER_FLAG_CONNECTED 0x4u
#define IAVIS_MARKER_OWNER_SHIFT 3

/* Of IavisBezier2D.flags. */
#define IAVIS_BEZIER_FLAG_HIGHLIGHT 0x1u
#define IAVIS_BEZIER_FLAG_HIDDEN 0x2u
#define IAVIS_BEZIER_FLAG_RAIL 0x4u /**< Two thin rails instead of one line. */

  /* The GPU reads these as they are. A list of them is used in place if it starts at a multiple of 16, as what malloc()
   * gives does. Any other is copied for each picture. */

  typedef struct IavisCard2D
  {
    float x, y, w, h;
    uint32_t header_rgba; /**< Its accent. See iavis_pack_rgba8(). */
    uint32_t flags;
    uint32_t marker_start; /**< Its markers follow each other from here. */
    uint32_t marker_count;
  } IavisCard2D;

  /** @brief A pin of a card. */
  typedef struct IavisMarker2D
  {
    float world_x, world_y;
    uint32_t rgba;
    uint32_t marker_flags; /**< See iavis_pack_marker_flags(). */
  } IavisMarker2D;

  /** @brief A connector between two markers. */
  typedef struct IavisBezier2D
  {
    float x0, y0, x1, y1;
    uint32_t rgba;
    uint32_t src_card;
    uint32_t dst_card;
    uint32_t flags;
  } IavisBezier2D;

  typedef struct IavisPrimitive2D
  {
    float x, y, w, h;
    uint32_t fill_rgba;
    uint32_t border_rgba;
    uint32_t params;  /**< See iavis_pack_primitive_params(). */
    uint32_t z_order; /**< As the index of a card, or IAVIS_INVALID_INDEX for on top of everything. */
  } IavisPrimitive2D;

  /** @brief What a part of the scene looks like from far away. */
  typedef struct IavisCluster2D
  {
    float min_x, min_y, max_x, max_y;
    uint32_t avg_rgba;
    uint32_t item_count;
    float density; /**< From 0.08 to 1. */
    uint32_t pad;
  } IavisCluster2D;

  /** @brief One letter. iavis_layout_text() makes them. */
  typedef struct IavisGlyphQuad
  {
    float x, y, w, h;
    uint32_t uv_min;
    uint32_t uv_max;
    uint32_t rgba;
    uint32_t owner_id;
  } IavisGlyphQuad;

  /** @brief A connector that is being dragged. */
  typedef struct IavisOverlayWire2D
  {
    float x0, y0, x1, y1;
    uint32_t rgba;
    bool is_snapped; /**< Whether its end is at a marker. */
  } IavisOverlayWire2D;

  typedef struct IavisAabb2D
  {
    float min_x, min_y, max_x, max_y;
  } IavisAabb2D;

  static inline uint32_t iavis_pack_rgba8(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
  {
    return (uint32_t) r | ((uint32_t) g << 8) | ((uint32_t) b << 16) | ((uint32_t) a << 24);
  }

  /** @param is_chevron A pin for the flow, and not for data. */
  static inline uint32_t iavis_pack_marker_flags(uint32_t owner_card, bool is_right, bool is_chevron)
  {
    return (owner_card << IAVIS_MARKER_OWNER_SHIFT) | (is_chevron ? IAVIS_MARKER_FLAG_CHEVRON : 0u) |
           (is_right ? IAVIS_MARKER_FLAG_RIGHT : 0u);
  }

  static inline uint32_t iavis_with_card_shape(uint32_t flags, IavisCardShape2D shape)
  {
    return (flags & ~IAVIS_CARD_SHAPE_MASK) | (((uint32_t) shape << IAVIS_CARD_SHAPE_SHIFT) & IAVIS_CARD_SHAPE_MASK);
  }

  /** @brief The radius of the corners is in units of the world, and the border in pixels, up to 63.75. */
  IAVIS_API uint32_t iavis_pack_primitive_params(IavisShapeKind2D kind, uint8_t radius, float border, bool is_hidden);
  /** @brief "#RRGGBB", "#RRGGBBAA" or "#RGB", also without the "#". False if it is none of them. */
  IAVIS_API bool iavis_parse_hex_color(const char *text, uint32_t *out_rgba);

  /* ---- 2D: camera ---- */

  /** @brief Precise also far away from 0. Change it with the functions, or directly. */
  typedef struct IavisCamera2D
  {
    double origin_x, origin_y; /**< What is in the top left corner. */
    float zoom;                /**< Pixels of one unit, from 0.0005 to 6. */
    float viewport_w, viewport_h;
    float dpr; /**< Pixels of the screen for each of the viewport. */
  } IavisCamera2D;

  static inline IavisCamera2D iavis_camera2d_init(void)
  {
    IavisCamera2D value;
    memset(&value, 0, sizeof(value));
    value.zoom = value.dpr = 1.0f;
    value.viewport_w = 1280.0f;
    value.viewport_h = 720.0f;
    return value;
  }

  IAVIS_API void iavis_camera2d_set_viewport(IavisCamera2D *camera, float width, float height,
                                             float device_pixel_ratio);
  /** @brief What was under the pointer stays under it. In pixels. */
  IAVIS_API void iavis_camera2d_pan(IavisCamera2D *camera, float dx, float dy);
  /** @brief What is at the point of the screen stays there. */
  IAVIS_API void iavis_camera2d_zoom_at(IavisCamera2D *camera, float screen_x, float screen_y, float factor);
  /** @brief Shows all of an area, with a padding in pixels. */
  IAVIS_API void iavis_camera2d_fit(IavisCamera2D *camera, const IavisAabb2D *bounds, float padding);
  /** @brief Changes both numbers. */
  IAVIS_API void iavis_camera2d_screen_to_world(const IavisCamera2D *camera, float *x, float *y);
  /** @brief Changes both numbers. */
  IAVIS_API void iavis_camera2d_world_to_screen(const IavisCamera2D *camera, float *x, float *y);
  IAVIS_API IavisAabb2D iavis_camera2d_get_visible_bounds(const IavisCamera2D *camera, float margin);
  /** @brief How much there is to draw with this zoom. */
  IAVIS_API IavisLodLevel iavis_camera2d_get_lod_level(const IavisCamera2D *camera);

  /* ---- 2D: text ---- */

  /** @brief How iavis_layout_text() writes. */
  typedef struct IavisTextOptions
  {
    uint32_t struct_size; /**< Set by the _init function. */
    float font_size;
    float max_width; /**< What does not fit is left out. */
    uint32_t rgba;
    IavisTextAlign align;
    uint32_t owner_id; /**< The card or primitive that it lies on, or IAVIS_INVALID_INDEX for on top of everything. */
  } IavisTextOptions;

  static inline IavisTextOptions iavis_text_options_init(void)
  {
    IavisTextOptions value;
    memset(&value, 0, sizeof(value));
    value.struct_size = (uint32_t) sizeof(value);
    value.font_size = 14.0f;
    value.max_width = 1.0e30f;
    value.rgba = UINT32_MAX;
    value.owner_id = IAVIS_INVALID_INDEX;
    return value;
  }

  /** @brief How wide a line of ASCII text is. */
  IAVIS_API float iavis_measure_text(const char *text, float font_size);
  /**
   * @brief Writes the letters of one line of ASCII text to out_glyphs, and returns how many.
   *
   * There are never more than bytes in the text, and no more than capacity. x is the left end, the right end or the
   * middle, depending on the alignment.
   */
  IAVIS_API uint32_t iavis_layout_text(const char *text, float x, float center_y, const IavisTextOptions *options,
                                       IavisGlyphQuad *out_glyphs, uint32_t capacity);

  /* ---- 2D: scene ----
   *
   * A graph that can be edited: cards with markers, and connectors between two markers. It finds what is under the
   * pointer, and remembers what has changed for the next picture.
   *
   * Add cards, markers and connectors in any order, and then call iavis_scene2d_finalize(), also for an empty scene.
   * Before that, nothing can be edited or picked. What is added later is there at once, but the markers of a card must
   * come before it. Nothing is ever removed, only hidden, so an index always means the same.
   *
   * now_ns is any clock in nanoseconds, which only goes forward. See iavis_scene2d_rebuild_if_due(). */

  typedef struct IavisScene2D IavisScene2D;

  IAVIS_API IavisStatus iavis_scene2d_create(IavisScene2D **out_scene, IavisError **out_error);
  IAVIS_API void iavis_scene2d_destroy(IavisScene2D *scene);
  /** @brief Makes it as new. */
  IAVIS_API void iavis_scene2d_clear(IavisScene2D *scene);
  /** @brief The index of the card, or IAVIS_INVALID_INDEX if its markers are missing in a finalized scene. */
  IAVIS_API uint32_t iavis_scene2d_add_card(IavisScene2D *scene, const IavisCard2D *card);
  /** @brief The index of the marker. */
  IAVIS_API uint32_t iavis_scene2d_add_marker(IavisScene2D *scene, const IavisMarker2D *marker);
  /** @brief The index of the connector, or IAVIS_INVALID_INDEX if there is no such marker. */
  IAVIS_API uint32_t iavis_scene2d_add_connector(IavisScene2D *scene, uint32_t src_marker, uint32_t dst_marker,
                                                 uint32_t rgba, uint32_t flags);
  /** @brief Fails if a card has markers that are not there. */
  IAVIS_API IavisStatus iavis_scene2d_finalize(IavisScene2D *scene, IavisError **out_error);

  /* What is in it. A list stays valid until something is added or cleared. */

  IAVIS_API const IavisCard2D *iavis_scene2d_get_cards(const IavisScene2D *scene, uint32_t *out_count);
  IAVIS_API const IavisMarker2D *iavis_scene2d_get_markers(const IavisScene2D *scene, uint32_t *out_count);
  IAVIS_API const IavisBezier2D *iavis_scene2d_get_connectors(const IavisScene2D *scene, uint32_t *out_count);
  /** @brief The selected cards, in the order of their selection. */
  IAVIS_API const uint32_t *iavis_scene2d_get_selection(const IavisScene2D *scene, uint32_t *out_count);
  /** @brief The card that was selected last, or IAVIS_INVALID_INDEX. */
  IAVIS_API uint32_t iavis_scene2d_get_primary(const IavisScene2D *scene);
  /** @brief Every connector that touches a card and is not hidden. Writes up to capacity of them, and returns how many
   * there are. */
  IAVIS_API uint32_t iavis_scene2d_get_connectors_of(const IavisScene2D *scene, uint32_t card, uint32_t *out_connectors,
                                                     uint32_t capacity);

  /* Editing. The result is false if nothing has changed. */

  /** @brief Its markers, and the ends of its connectors, follow. */
  IAVIS_API bool iavis_scene2d_move_card(IavisScene2D *scene, uint32_t card, float x, float y, uint64_t now_ns);
  IAVIS_API bool iavis_scene2d_resize_card(IavisScene2D *scene, uint32_t card, float w, float h, uint64_t now_ns);
  /** @brief Whether it is hidden or selected stays as it is. */
  IAVIS_API bool iavis_scene2d_set_card_look(IavisScene2D *scene, uint32_t card, uint32_t header_rgba, uint32_t flags);
  /** @brief Also hides its connectors. To restore them after the card, ask iavis_scene2d_get_connectors_of() before. */
  IAVIS_API bool iavis_scene2d_hide_card(IavisScene2D *scene, uint32_t card, uint64_t now_ns);
  IAVIS_API bool iavis_scene2d_restore_card(IavisScene2D *scene, uint32_t card, uint64_t now_ns);
  IAVIS_API bool iavis_scene2d_hide_connector(IavisScene2D *scene, uint32_t connector);
  /** @brief Only if both of its cards are there. */
  IAVIS_API bool iavis_scene2d_restore_connector(IavisScene2D *scene, uint32_t connector);
  /** @brief IAVIS_INVALID_INDEX selects nothing. */
  IAVIS_API void iavis_scene2d_select_only(IavisScene2D *scene, uint32_t card);
  IAVIS_API void iavis_scene2d_toggle_selected(IavisScene2D *scene, uint32_t card);

  /* What is where, in the units of the world. IAVIS_INVALID_INDEX if there is nothing. */

  /** @brief The topmost one. */
  IAVIS_API uint32_t iavis_scene2d_pick_card(const IavisScene2D *scene, float x, float y);
  IAVIS_API uint32_t iavis_scene2d_pick_marker(const IavisScene2D *scene, float x, float y, float radius);
  IAVIS_API uint32_t iavis_scene2d_pick_connector(const IavisScene2D *scene, float x, float y, float radius);
  /** @brief Writes up to capacity cards in an area, or just outside of it, and returns how many it wrote. */
  IAVIS_API uint32_t iavis_scene2d_get_cards_in(const IavisScene2D *scene, const IavisAabb2D *area, uint32_t *out_cards,
                                                uint32_t capacity);
  /** @brief For IAVIS_LOD_LEVEL_CLUSTERS: parts of the scene that are not bigger than max_pixels on the screen. Returns
   * how many it wrote. */
  IAVIS_API uint32_t iavis_scene2d_get_clusters_in(const IavisScene2D *scene, const IavisAabb2D *area, float zoom,
                                                   float max_pixels, IavisCluster2D *out_clusters, uint32_t capacity);
  /** @brief Call it once for each picture. Makes finding things fast again after many changes, when nobody is dragging
   * something. */
  IAVIS_API bool iavis_scene2d_rebuild_if_due(IavisScene2D *scene, bool is_interacting, uint64_t now_ns);

  /* ---- 2D: canvas ---- */

  typedef struct IavisCanvas2D IavisCanvas2D; /**< Draws cards, connectors and text. Needs compute shaders. */

  /** @brief What iavis_canvas2d_create() makes. */
  typedef struct IavisCanvas2DOptions
  {
    uint32_t struct_size; /**< Set by the _init function. */
    const char *app_name;
    bool has_validation; /**< Turns on the checks of the driver, which are slow. What they find is logged. */
    uint32_t width;      /**< Of the window, or of the picture if there is none. */
    uint32_t height;
    IavisCreateSurface create_surface; /**< Without one it draws off-screen, and the picture can be read. */
    void *user_data;                   /**< create_surface gets it. */
  } IavisCanvas2DOptions;

  static inline IavisCanvas2DOptions iavis_canvas2d_options_init(void)
  {
    IavisCanvas2DOptions value;
    memset(&value, 0, sizeof(value));
    value.struct_size = (uint32_t) sizeof(value);
    value.app_name = "IAVis";
    value.width = 1280;
    value.height = 720;
    return value;
  }

  /** @brief What is on the canvas. It stays on the GPU, so only what changes is sent again. */
  typedef struct IavisCanvas2DSceneData
  {
    uint32_t struct_size; /**< Set by the _init function. */
    IavisScene2D *scene;  /**< If there is one, its cards, markers, connectors and changes are used instead of these. */
    const IavisCard2D *cards;
    uint32_t card_count;
    const IavisMarker2D *markers;
    uint32_t marker_count;
    const IavisBezier2D *beziers;
    uint32_t bezier_count;
    const IavisPrimitive2D *primitives;
    uint32_t primitive_count;
    const uint32_t *changed_cards; /**< Indexes of what has changed since the last picture. */
    uint32_t changed_card_count;
    const uint32_t *changed_markers;
    uint32_t changed_marker_count;
    const uint32_t *changed_beziers;
    uint32_t changed_bezier_count;
    const uint32_t *changed_primitives;
    uint32_t changed_primitive_count;
    uint64_t generation; /**< Another number sends everything again. */
  } IavisCanvas2DSceneData;

  static inline IavisCanvas2DSceneData iavis_canvas2d_scene_data_init(void)
  {
    IavisCanvas2DSceneData value;
    memset(&value, 0, sizeof(value));
    value.struct_size = (uint32_t) sizeof(value);
    return value;
  }

  /** @brief What is only for one picture. */
  typedef struct IavisCanvas2DFrameParams
  {
    uint32_t struct_size; /**< Set by the _init function. */
    IavisCamera2D camera;
    IavisLodLevel lod;
    float time_in_seconds;
    float background[4]; /**< As in CSS, from 0 to 1. */
    bool has_grid;
    uint32_t selected_card; /**< These are IAVIS_INVALID_INDEX for none. */
    uint32_t hovered_card;
    uint32_t dragged_card;
    uint32_t selected_bezier;
    uint32_t hovered_marker;
    uint32_t snap_marker;
    const IavisCluster2D *clusters; /**< Only for IAVIS_LOD_LEVEL_CLUSTERS. */
    uint32_t cluster_count;
    const IavisGlyphQuad *glyphs; /**< Only for IAVIS_LOD_LEVEL_FULL. */
    uint32_t glyph_count;
    const IavisPrimitive2D *overlay_primitives; /**< On top of everything else. */
    uint32_t overlay_primitive_count;
    const IavisOverlayWire2D *overlay_wire; /**< NULL for none. */
  } IavisCanvas2DFrameParams;

  static inline IavisCanvas2DFrameParams iavis_canvas2d_frame_params_init(void)
  {
    IavisCanvas2DFrameParams value;
    memset(&value, 0, sizeof(value));
    value.struct_size = (uint32_t) sizeof(value);
    value.camera = iavis_camera2d_init();
    value.background[0] = 0.039f;
    value.background[1] = 0.043f;
    value.background[2] = 0.055f;
    value.background[3] = 1.0f;
    value.has_grid = true;
    value.selected_card = IAVIS_INVALID_INDEX;
    value.hovered_card = IAVIS_INVALID_INDEX;
    value.dragged_card = IAVIS_INVALID_INDEX;
    value.selected_bezier = IAVIS_INVALID_INDEX;
    value.hovered_marker = IAVIS_INVALID_INDEX;
    value.snap_marker = IAVIS_INVALID_INDEX;
    return value;
  }

  IAVIS_API IavisStatus iavis_canvas2d_create(const IavisCanvas2DOptions *options, IavisCanvas2D **out_canvas,
                                              IavisError **out_error);
  /** @brief Waits for the GPU. */
  IAVIS_API void iavis_canvas2d_destroy(IavisCanvas2D *canvas);
  /**
   * @brief Draws one picture. NULL for data is an empty canvas, and NULL for params are the defaults.
   *
   * @param out_is_drawn Can be NULL. False after a success if the window cannot be drawn on just now. Then the changes
   *   are still needed: a scene keeps its own, and lists of changed things must be passed again.
   */
  IAVIS_API IavisStatus iavis_canvas2d_draw(IavisCanvas2D *canvas, const IavisCanvas2DSceneData *data,
                                            const IavisCanvas2DFrameParams *params, bool *out_is_drawn,
                                            IavisError **out_error);
  /** @brief After the size of the window has changed. */
  IAVIS_API IavisStatus iavis_canvas2d_resize(IavisCanvas2D *canvas, uint32_t width, uint32_t height,
                                              IavisError **out_error);
  IAVIS_API IavisSize iavis_canvas2d_get_screen_size(const IavisCanvas2D *canvas);
  /** @brief Whether blue comes first in what iavis_canvas2d_read_screen() gives, and not red. */
  IAVIS_API bool iavis_canvas2d_is_screen_bgr(const IavisCanvas2D *canvas);
  /** @brief Gives the last picture, row by row, with 4 bytes for each point. size must be width * height * 4. */
  IAVIS_API IavisStatus iavis_canvas2d_read_screen(IavisCanvas2D *canvas, void *buffer, uint64_t size,
                                                   IavisError **out_error);

#ifdef __cplusplus
}
#endif

#endif
