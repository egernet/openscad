#version 120

// Shader for all model geometry. Replaces the fixed-function pipeline.

uniform mat4 mvp;        // projection * modelview
uniform mat4 modelview;
uniform bool lighting;   // replaces glEnable/glDisable(GL_LIGHTING)

attribute vec4 position;
attribute vec3 normal;
attribute vec4 color;
attribute vec3 barycentric; // barycentric form of vertex coord
                            // either [1,0,0], [0,1,0] or [0,0,1] under normal circumstances (no edges disabled)

varying vec3 vBC;           // varying barycentric coords
varying float shading;      // Will be multiplied by color in fragment shader
varying vec4 vColor;        // per-vertex colors

#include "WideLines.glsl"

void main(void) {
  // Must match OpenCSG.vert exactly, since OpenCSG's depth pass is followed by a GL_EQUAL color pass.
  gl_Position = mvp * position;
  if (wide_mode != 0) gl_Position = wideVertex(mvp, position);
  vBC = barycentric;
  if (lighting) {
    // Two opposing directional lights at (-1, 1, 1) and (1, -1, -1) in eye space,
    // plus 0.2 ambient, as previously set up for the fixed-function pipeline.
    vec3 n = normalize(mat3(modelview) * normal);
    vec3 lightDir = normalize(vec3(-1.0, 1.0, 1.0));
    shading = 0.2 + abs(dot(n, lightDir));
  } else {
    shading = 1.0;
  }
  vColor = color;
}
