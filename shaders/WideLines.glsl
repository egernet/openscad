// Vertex shader code for drawing wide lines and large points as triangles (see LineMesh),
// as core profiles and OpenGL ES only support 1 pixel wide lines.
// Include it in a vertex shader with: #include "WideLines.glsl"

uniform int wide_mode;       // 0: regular geometry, 1: lines, 2: points
uniform float wide_size;     // line width or point diameter, in pixels
uniform vec2 viewport_size;  // in pixels

attribute vec4 other;   // lines: the other end of the line segment
attribute vec2 corner;  // lines: (0, side of the segment); points: (+-1, +-1)

varying vec2 vCorner;   // points: position relative to the point's radius, for making it round

// Moves a towards b until it is in front of the near plane and has a positive w,
// so that it can be projected to the screen.
vec4 clipEndpoint(vec4 a, vec4 b) {
  float da = a.z + a.w;
  float db = b.z + b.w;
  if (da < 0.0 && db > 0.0) a = mix(a, b, da / (da - db));
  const float min_w = 1e-5;
  da = a.w - min_w;
  db = b.w - min_w;
  if (da < 0.0 && db > 0.0) a = mix(a, b, da / (da - db));
  return a;
}

// Returns the clip space position of a vertex of a wide line or point (wide_mode != 0).
vec4 wideVertex(mat4 mvp, vec4 position) {
  vec4 p = mvp * position;
  vCorner = corner;
  vec2 offset;  // in pixels
  if (wide_mode == 2) {
    // One pixel larger than the point, to make room for an antialiased edge
    float radius = 0.5 * wide_size;
    offset = corner * (radius + 1.0);
    vCorner = corner * (radius + 1.0) / radius;
  } else {
    vec4 q = mvp * other;
    vec4 qc = clipEndpoint(q, p);
    p = clipEndpoint(p, q);
    vec2 d = (qc.xy / qc.w - p.xy / p.w) * viewport_size;
    // Like aliased glLineWidth(): x-major lines are widened vertically, y-major lines horizontally.
    // This also makes the offset independent of the direction of the segment.
    vec2 axis = abs(d.x) >= abs(d.y) ? vec2(0.0, 1.0) : vec2(1.0, 0.0);
    offset = axis * (corner.y * 0.5 * wide_size);
  }
  // pixels -> normalized device coordinates -> clip space
  return p + vec4(offset * 2.0 / viewport_size * p.w, 0.0, 0.0);
}
