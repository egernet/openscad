#version 120

// Shader for view decorations (axes, scale markers, crosshairs, selections, background).
// Replaces the fixed-function pipeline: no gl_ModelViewProjectionMatrix, gl_Vertex etc.

uniform mat4 projection;
uniform mat4 modelview;
uniform bool lighting;

attribute vec4 position;
attribute vec4 color;
attribute vec3 normal;
attribute vec4 line_start;  // first vertex of the line segment, used for stippling

varying vec4 vColor;
varying vec4 vLineStart;  // clip space, constant across a line segment

#include "WideLines.glsl"

void main(void) {
  gl_Position = projection * modelview * position;
  if (wide_mode != 0) gl_Position = wideVertex(projection * modelview, position);
  vLineStart = projection * modelview * line_start;
  vec4 c = color;
  if (lighting) {
    // Matches the two opposing directional lights GLView sets up for the fixed-function pipeline:
    // ambient 0.2 + |N.L|
    vec3 n = normalize(mat3(modelview) * normal);
    vec3 l = normalize(vec3(-1.0, 1.0, 1.0));
    c.rgb = clamp(c.rgb * (0.2 + abs(dot(n, l))), 0.0, 1.0);
  }
  vColor = c;
}
