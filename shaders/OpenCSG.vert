#version 120

// OpenCSG links this into its own programs. Must transform exactly like ViewEdges.vert, since
// OpenCSG's depth pass is followed by a GL_EQUAL color pass.

#ifdef OPENSCAD_CORE_PROFILE
// Core profile / OpenGL ES: OpenCSG binds "position" to attribute 0, and we set "mvp" through
// OpenCSG::setProgramSetup().
uniform mat4 mvp;
attribute vec4 position;

void main() {
  gl_Position = mvp * position;
}
#else
// Compatibility profile: OpenCSG renders its depth pass with the fixed-function pipeline. GLView
// loads projection * modelview into the legacy projection matrix (with an identity modelview), so
// gl_ModelViewProjectionMatrix equals the "mvp" uniform, and attribute 0 aliases gl_Vertex.
void main() {
  gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;
}
#endif
