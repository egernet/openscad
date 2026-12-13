#version 120

uniform bool show_edges;
uniform int wide_mode;

varying vec4 vColor;
varying vec3 vBC;
varying float shading;
varying vec2 vCorner;

vec3 smoothstep3f(vec3 edge0, vec3 edge1, vec3 x) {
  vec3 t;
  t = clamp((x - edge0) / (edge1 - edge0), 0.0, 1.0);
  return t * t * (3.0 - 2.0 * t);
}

float edgeFactor() {
  const float th = 1.414; // total thickness of half-edge (per triangle) including fade, (must be >= fade)
  const float fade = 1.414; // thickness of fade (antialiasing) in screen pixels
  vec3 d = fwidth(vBC);
  vec3 a3 = smoothstep((th-fade)*d, th*d, vBC);
  return min(min(a3.x, a3.y), a3.z);
}

void main(void) {
  vec4 color_shaded = vec4(vColor.rgb * shading, vColor.a);
  if (wide_mode == 2) {
    // Round points with an antialiased edge (pixel coverage), like GL_POINT_SMOOTH
    float r = length(vCorner);
    float coverage = clamp(0.5 - (r - 1.0) / fwidth(r), 0.0, 1.0);
    if (coverage <= 0.0) discard;
    color_shaded.a *= coverage;
  }
  if (show_edges) {
    vec4 color_edge = vec4((vColor.rgb + vec3(1.0)) / 2.0, 1.0);
    gl_FragColor = mix(color_edge, color_shaded, edgeFactor());
  } else {
    gl_FragColor = color_shaded;
  }
}
