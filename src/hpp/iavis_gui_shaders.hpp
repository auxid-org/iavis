// IAVis: IA Real-Time Visualization Library
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

// The shaders of the GUI, for each of the three APIs. Set 0 is the same for a whole picture, and set 1 has a texture.

#pragma once

namespace iavis::gui_shaders
{
  using namespace au;

#if defined(IAVIS_BACKEND_WEBGL2)
  inline constexpr StringView VERTEX = R"glsl(
uniform u_0_0 { vec2 to_clip; float is_srgb; float pad; } screen;
layout(location = 0) in vec2 position;
layout(location = 1) in vec2 uv;
layout(location = 2) in vec4 color;
out vec2 frag_uv;
out vec4 frag_color;
void main() {
  frag_uv = uv;
  frag_color = color;
  gl_Position = vec4(position.x * screen.to_clip.x - 1.0, 1.0 - position.y * screen.to_clip.y, 0.0, 1.0);
}
)glsl";
  inline constexpr StringView FRAGMENT = R"glsl(
uniform u_0_0 { vec2 to_clip; float is_srgb; float pad; } screen;
uniform sampler2D t_1_0_s1;
in vec2 frag_uv;
in vec4 frag_color;
layout(location = 0) out vec4 out_color;
vec3 to_linear(vec3 c) {
  return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}
void main() {
  vec4 color = frag_color * texture(t_1_0_s1, frag_uv);
  out_color = vec4(screen.is_srgb > 0.5 ? to_linear(color.rgb) : color.rgb, color.a);
}
)glsl";
#elif defined(__EMSCRIPTEN__) || defined(IAVIS_BACKEND_WEBGPU)
  inline constexpr StringView CODE = R"wgsl(
struct Screen { to_clip: vec2<f32>, is_srgb: f32, pad: f32 };
@group(0) @binding(0) var<uniform> screen: Screen;
@group(1) @binding(0) var picture: texture_2d<f32>;
@group(1) @binding(1) var picture_sampler: sampler;
struct Point {
  @builtin(position) position: vec4<f32>,
  @location(0) uv: vec2<f32>,
  @location(1) color: vec4<f32>,
};
@vertex fn vs_main(@location(0) position: vec2<f32>, @location(1) uv: vec2<f32>, @location(2) color: vec4<f32>) -> Point {
  var out: Point;
  out.position = vec4<f32>(position.x * screen.to_clip.x - 1.0, 1.0 - position.y * screen.to_clip.y, 0.0, 1.0);
  out.uv = uv;
  out.color = color;
  return out;
}
fn to_linear(c: vec3<f32>) -> vec3<f32> {
  return select(pow((c + 0.055) / 1.055, vec3<f32>(2.4)), c / 12.92, c <= vec3<f32>(0.04045));
}
@fragment fn fs_main(in: Point) -> @location(0) vec4<f32> {
  let color = in.color * textureSample(picture, picture_sampler, in.uv);
  return vec4<f32>(select(color.rgb, to_linear(color.rgb), screen.is_srgb > 0.5), color.a);
}
)wgsl";
#else
  // Vulkan counts from the top.
  inline constexpr StringView VERTEX = R"glsl(#version 450
layout(set = 0, binding = 0) uniform Screen { vec2 to_clip; float is_srgb; float pad; } screen;
layout(location = 0) in vec2 position;
layout(location = 1) in vec2 uv;
layout(location = 2) in vec4 color;
layout(location = 0) out vec2 frag_uv;
layout(location = 1) out vec4 frag_color;
void main() {
  frag_uv = uv;
  frag_color = color;
  gl_Position = vec4(position * screen.to_clip - 1.0, 0.0, 1.0);
}
)glsl";
  inline constexpr StringView FRAGMENT = R"glsl(#version 450
layout(set = 0, binding = 0) uniform Screen { vec2 to_clip; float is_srgb; float pad; } screen;
layout(set = 1, binding = 0) uniform texture2D picture;
layout(set = 1, binding = 1) uniform sampler picture_sampler;
layout(location = 0) in vec2 frag_uv;
layout(location = 1) in vec4 frag_color;
layout(location = 0) out vec4 out_color;
vec3 to_linear(vec3 c) {
  return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}
void main() {
  vec4 color = frag_color * texture(sampler2D(picture, picture_sampler), frag_uv);
  out_color = vec4(screen.is_srgb > 0.5 ? to_linear(color.rgb) : color.rgb, color.a);
}
)glsl";
#endif
} // namespace iavis::gui_shaders
