#version 120

uniform mat4 mvp;  // projection * modelview

attribute vec4 position;

#include "WideLines.glsl"

void main() {
  // Must match OpenCSG.vert exactly, since OpenCSG's depth pass is followed by a GL_EQUAL pass.
  gl_Position = mvp * position;
  if (wide_mode != 0) gl_Position = wideVertex(mvp, position);
}
