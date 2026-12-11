#version 120

// OpenCSG links this into its own program, so we cannot set uniforms on it.
// GLView loads projection * modelview into the legacy projection matrix (with an identity
// modelview), so gl_ModelViewProjectionMatrix equals the "mvp" uniform of our other shaders,
// and generic attribute 0 ("position") aliases gl_Vertex.
// TODO(modern-gl): Remove once OpenCSG supports core profiles.

void main() {
  gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;
}
