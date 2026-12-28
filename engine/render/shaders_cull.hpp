#pragma once
#include <string>

namespace mm::shaders {

inline const std::string FARTHEST_DEPTH_CS = R"(#version 450 core
layout(local_size_x = 8, local_size_y = 8) in;
layout(binding = 0) uniform sampler2D u_src;
layout(r32f, binding = 0) writeonly uniform image2D u_out;
uniform int u_srcMip;
void main() {
  ivec2 p = ivec2(gl_GlobalInvocationID.xy);
  if (any(greaterThanEqual(p, imageSize(u_out)))) return;
  ivec2 srcSize = textureSize(u_src, u_srcMip);
  float farthest = 1.0;
  for (int k = 0; k < 4; k++) {
    ivec2 at = p * 2 + ivec2(k & 1, k >> 1);
    if (all(lessThan(at, srcSize))) farthest = min(farthest, texelFetch(u_src, at, u_srcMip).r);
  }
  imageStore(u_out, p, vec4(farthest, 0.0, 0.0, 0.0));
}
)";

inline const std::string OCCLUSION_CULL_CS = R"(#version 450 core
layout(local_size_x = 64) in;
struct PbrInstance { vec4 row0, row1, row2; ivec4 meta; };
struct Cmd { uint count, instanceCount, firstIndex; int baseVertex; uint baseInstance; };
struct Bounds { vec4 center, extent; };
layout(std430, binding = 0) readonly buffer CommandOfInstance { uint u_commandOf[]; };
layout(std430, binding = 1) readonly buffer CommandBounds { Bounds u_bounds[]; };
layout(std430, binding = 2) buffer Commands { Cmd u_commands[]; };
layout(std430, binding = 3) buffer Visible { uint u_visible[]; };
layout(std430, binding = 12) readonly buffer PbrInstances { PbrInstance u_pbrInst[]; };
layout(binding = 0) uniform sampler2D u_farthestDepth;
uniform mat4 u_occluderViewProj;
uniform vec2 u_depthSize;
uniform float u_near;
uniform int u_instances;
uniform int u_commandsPerPass;
uniform int u_secondPass;
uniform int u_occludersKnown;
const float LARGEST_SPAN = 4.0;

bool hidden(PbrInstance inst, Bounds b) {
  if (b.extent.w < 0.5 || inst.meta.x >= 0) return false;
  vec2 lo = vec2(1.0), hi = vec2(-1.0);
  float nearest = 0.0;
  for (int k = 0; k < 8; k++) {
    vec4 corner = vec4(b.center.xyz + b.extent.xyz * (vec3(k & 1, k >> 1 & 1, k >> 2) * 2.0 - 1.0), 1.0);
    vec4 clip = u_occluderViewProj * vec4(dot(inst.row0, corner), dot(inst.row1, corner), dot(inst.row2, corner), 1.0);
    if (clip.w <= u_near) return false;
    lo = min(lo, clip.xy / clip.w);
    hi = max(hi, clip.xy / clip.w);
    nearest = max(nearest, u_near / clip.w);
  }
  if (any(greaterThan(lo, vec2(1.0))) || any(lessThan(hi, vec2(-1.0)))) return false;
  vec2 first = clamp((lo * 0.5 + 0.5) * u_depthSize - 1.5, vec2(0.0), u_depthSize - 1.0);
  vec2 last = clamp((hi * 0.5 + 0.5) * u_depthSize + 1.5, vec2(0.0), u_depthSize - 1.0);
  vec2 span = (last - first) * 0.5;
  int level = clamp(int(ceil(log2(max(max(span.x, span.y), 1.0) / LARGEST_SPAN))), 0, textureQueryLevels(u_farthestDepth) - 1);
  ivec2 a = ivec2(first) >> (level + 1), z = ivec2(last) >> (level + 1);
  for (int y = a.y; y <= z.y; y++)
    for (int x = a.x; x <= z.x; x++)
      if (texelFetch(u_farthestDepth, ivec2(x, y), level).r <= nearest) return false;
  return true;
}

void main() {
  uint i = gl_GlobalInvocationID.x;
  if (i >= uint(u_instances)) return;
  uint deferred = uint(u_instances) * 2u + i;
  if (u_secondPass != 0 && u_visible[deferred] == 0u) return;
  uint c = u_commandOf[i];
  bool isHidden = u_occludersKnown != 0 && hidden(u_pbrInst[i], u_bounds[c]);
  if (u_secondPass == 0) u_visible[deferred] = isHidden ? 1u : 0u;
  if (isHidden) return;
  uint cmd = c + uint(u_secondPass * u_commandsPerPass);
  uint slot = atomicAdd(u_commands[cmd].instanceCount, 1u);
  u_visible[u_commands[cmd].baseInstance + slot] = i;
}
)";

}  // namespace mm::shaders
