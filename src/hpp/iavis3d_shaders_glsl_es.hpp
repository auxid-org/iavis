// IAVis: IA Real-Time Visualization Library
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

// The shaders of the 3D renderer for WebGL 2. They do the same as those in iavis3d_shaders_wgsl.hpp, which says what is
// different from Vulkan. IAGHI adds a few lines to each, and finds the resources by their names: u_1_0 is the uniform
// block of set 1 and binding 0, b_ is a storage buffer, and t_2_0_s1 is an image with the sampler of binding 1.

#pragma once

namespace iavis::glsl_es3d
{
  using namespace au;

  // The uniform block goes between these two, because its name has the number of its set.
  inline constexpr StringView LIGHT = R"glsl(
struct LightData {
  vec3 position;
  float pad0;
  vec3 ambient;
  float pad1;
  vec3 diffuse;
  float pad2;
  vec3 specular;
  float pad3;
};
)glsl";

  inline constexpr StringView PER_FRAME = R"glsl({
  mat4 view;
  mat4 projection;
  mat4 light_space_matrix;
  LightData lights[4];
  uint light_count;
  uint shadow_mapping_enabled;
  float shadow_bias;
  uint pad;
} frame;
)glsl";

  // An instance has 8 groups of 16 bytes: two matrices, and one more with the number of the material.
  inline constexpr StringView INSTANCE_FUNCTIONS = R"glsl(
mat4 load_model_matrix(usampler2D instances) {
  uint first = iaghi_instance_index * 8u;
  return mat4(uintBitsToFloat(iaghi_load(instances, first)), uintBitsToFloat(iaghi_load(instances, first + 1u)),
              uintBitsToFloat(iaghi_load(instances, first + 2u)), uintBitsToFloat(iaghi_load(instances, first + 3u)));
}
mat3 load_normal_matrix(usampler2D instances) {
  uint first = iaghi_instance_index * 8u + 4u;
  return mat3(uintBitsToFloat(iaghi_load(instances, first).xyz), uintBitsToFloat(iaghi_load(instances, first + 1u).xyz),
              uintBitsToFloat(iaghi_load(instances, first + 2u).xyz));
}
layout(location = 0) in vec4 position_u;
layout(location = 1) in vec4 normal_v;
)glsl";

  inline constexpr StringView SHADOW_PASS_VERTEX = R"glsl(
uniform usampler2D b_0_1;
void main() {
  gl_Position = frame.light_space_matrix * load_model_matrix(b_0_1) * vec4(position_u.xyz, 1.0);
  gl_Position.y = -gl_Position.y;
}
)glsl";

  // The pass has a throwaway color target next to the depth map, so write something to it.
  inline constexpr StringView SHADOW_PASS_FRAGMENT = R"glsl(
out vec4 result;
void main() { result = vec4(0.0); }
)glsl";

  inline constexpr StringView MAIN_PASS_VERTEX = R"glsl(
uniform usampler2D b_1_1;
out vec3 frag_pos;
out vec3 normal;
out vec2 uv;
flat out uint material_index;
out vec3 view_pos;
out vec4 light_space_pos;
void main() {
  vec4 world_pos = load_model_matrix(b_1_1) * vec4(position_u.xyz, 1.0);
  gl_Position = frame.projection * frame.view * world_pos;
  gl_Position.y = -gl_Position.y;
  frag_pos = world_pos.xyz;
  normal = load_normal_matrix(b_1_1) * normal_v.xyz;
  uv = vec2(position_u.w, normal_v.w);
  material_index = iaghi_load(b_1_1, iaghi_instance_index * 8u + 7u).x;
  // Camera position from a rigid view matrix: -R^T * t.
  view_pos = -(transpose(mat3(frame.view)) * frame.view[3].xyz);
  light_space_pos = frame.light_space_matrix * world_pos;
}
)glsl";

  inline constexpr StringView MAIN_PASS_FRAGMENT = R"glsl(
uniform usampler2D b_0_1;
uniform sampler2D t_0_2;
uniform sampler2D t_2_0_s1;
in vec3 frag_pos;
in vec3 normal;
in vec2 uv;
flat in uint material_index;
in vec3 view_pos;
in vec4 light_space_pos;
out vec4 result;

// A material has 6 numbers without a gap: the diffuse and specular texture, the ambient, diffuse and specular color, and
// the shininess.
uint load_material(uint field) {
  uint index = material_index * 6u + field;
  return iaghi_load(b_0_1, index >> 2u)[index & 3u];
}

vec3 unpack_color(uint packed_color) {
  return vec3(uvec3(packed_color >> 16u, packed_color >> 8u, packed_color) & 0xFFu) / 255.0;
}

float calculate_shadow() {
  vec3 p = light_space_pos.xyz / light_space_pos.w;
  vec2 place = p.xy * 0.5 + 0.5;
  if (p.z > 1.0 || place.x < 0.0 || place.x > 1.0 || place.y < 0.0 || place.y > 1.0) return 0.0;
  ivec2 size = textureSize(t_0_2, 0);
  float depth = texelFetch(t_0_2, clamp(ivec2(place * vec2(size)), ivec2(0), size - 1), 0).r;
  // The map has depths, which are not linear. The bias is a distance, so compare distances. The numbers are those of
  // LIGHT_NEAR and LIGHT_FAR.
  float closest_distance = 0.1 * 100.0 / (100.0 - depth * (100.0 - 0.1));
  return light_space_pos.w - frame.shadow_bias > closest_distance ? 1.0 : 0.0;
}

vec3 linear_to_srgb(vec3 c) {
  return mix(1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, c * 12.92, lessThanEqual(c, vec3(0.0031308)));
}

void main() {
  vec4 tex_color = texture(t_2_0_s1, uv);
  vec3 base_color = unpack_color(load_material(3u)) * tex_color.rgb;
  vec3 n = normalize(normal);
  vec3 view_dir = normalize(view_pos - frag_pos);
  float own_shininess = uintBitsToFloat(load_material(5u));
  float shininess = own_shininess > 0.0 ? own_shininess : 32.0;
  vec3 spec_color = unpack_color(load_material(4u));
  if (spec_color == vec3(0.0)) spec_color = vec3(1.0); // white specular when unset

  vec3 final_color = vec3(0.0);
  if (frame.light_count == 0u) {
    final_color = base_color;
  } else {
    float shadow = frame.shadow_mapping_enabled == 1u ? calculate_shadow() : 0.0;
    for (uint i = 0u; i < frame.light_count; ++i) {
      LightData light = frame.lights[i];
      vec3 ambient = light.ambient * base_color;
      vec3 light_dir = normalize(light.position - frag_pos);
      vec3 diffuse = light.diffuse * max(dot(n, light_dir), 0.0) * base_color;
      vec3 halfway = normalize(light_dir + view_dir);
      vec3 specular = light.specular * pow(max(dot(n, halfway), 0.0), shininess) * spec_color;
      // Only the first light casts the (directional) shadow.
      final_color += ambient + (1.0 - (i == 0u ? shadow : 0.0)) * (diffuse + specular);
    }
  }
  if (!OUTPUT_IS_SRGB) final_color = linear_to_srgb(clamp(final_color, vec3(0.0), vec3(1.0)));
  result = vec4(final_color, tex_color.a);
}
)glsl";
} // namespace iavis::glsl_es3d
