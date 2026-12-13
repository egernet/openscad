#version 120

uniform vec3 frag_idcolor;
uniform int wide_mode;
varying vec2 vCorner;

void main() {
  if (wide_mode == 2 && dot(vCorner, vCorner) > 1.0) discard;  // round points
  gl_FragColor = vec4(frag_idcolor, 1.0);
}
