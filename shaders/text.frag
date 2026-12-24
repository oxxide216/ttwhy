#version 450

layout(binding = 2) uniform sampler2D u_atlas_r;
layout(binding = 3) uniform sampler2D u_atlas_b;
layout(binding = 4) uniform sampler2D u_atlas_i;
layout(binding = 5) uniform sampler2D u_atlas_bi;

layout(location = 0) in vec2 i_uv;
layout(location = 1) in vec3 i_color;
layout(location = 2) flat in uint i_font;

layout(location = 0) out vec4 o_color;

void main() {
  float d = 0.0;
  switch (i_font) {
  case 0: {
    d = texture(u_atlas_r, i_uv).r;
  } break;

  case 1: {
    d = texture(u_atlas_b, i_uv).r;
  } break;

  case 2: {
    d = texture(u_atlas_i, i_uv).r;
  } break;

  case 3: {
    d = texture(u_atlas_bi, i_uv).r;
  } break;
  }
  float aaf = fwidth(d);
  float a = smoothstep(0.5 - aaf, 0.5 + aaf, d);
  o_color = vec4(i_color, a);
}
