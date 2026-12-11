#version 120

uniform mat4 mvp;  // projection * modelview

attribute vec4 position;

void main() {
  // Must match OpenCSG.vert exactly, since OpenCSG's depth pass is followed by a GL_EQUAL pass.
  gl_Position = mvp * position;
}
