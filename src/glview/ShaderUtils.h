#pragma once

#include <unordered_map>
#include <string>
#include <Eigen/Core>
#include "glview/system-gl.h"

namespace ShaderUtils {

// Fixed generic vertex attribute locations, bound by name in compileShaderProgram() before linking.
// Generic attribute 0 aliases the legacy gl_Vertex in compatibility contexts, which keeps the
// OpenCSG depth pass (which still uses the fixed-function vertex position) working.
enum AttributeLocation : GLuint {
  ATTRIB_POSITION = 0,
  ATTRIB_NORMAL = 1,
  ATTRIB_COLOR = 2,
  ATTRIB_BARYCENTRIC = 3,
  ATTRIB_OTHER = 4,   // WideLines.glsl
  ATTRIB_CORNER = 5,  // WideLines.glsl
};

// How WideLines.glsl expands the vertices of the current draw call
enum class WideMode : GLint {
  NONE = 0,
  LINES = 1,
  POINTS = 2,
};

enum class ShaderType {
  NONE,
  EDGE_RENDERING,
  SELECT_RENDERING,
};

struct ShaderResource {
  GLuint shader_program;
  GLuint vertex_shader;
  GLuint fragment_shader;
};

// Shader attribute identifiers
struct ShaderInfo {
  ShaderResource resource;
  ShaderType type;
  std::unordered_map<std::string, int> uniforms;
  std::unordered_map<std::string, int> attributes;
};

std::string loadShaderSource(const std::string& name);
ShaderResource compileShaderProgram(const std::string& vs_str, const std::string& fs_str);

// Converts a GLSL 1.20 shader into the GLSL version of the current context, if that is a core
// profile or OpenGL ES context (which then also defines OPENSCAD_CORE_PROFILE).
std::string adaptShaderSource(const std::string& source, GLenum stage);

// Sets the camera matrices on a program using the "mvp" and "modelview" uniforms (if present).
void setMatrices(GLuint program, const Eigen::Matrix4d& projection, const Eigen::Matrix4d& modelview);

// The camera matrices of the view currently being rendered, for programs we don't own (OpenCSG's).
void setCameraMatrices(const Eigen::Matrix4d& projection, const Eigen::Matrix4d& modelview);
void applyCameraMatrices(GLuint program);

// Replacement for glEnable/glDisable(GL_LIGHTING): Global state which is applied to the
// "lighting" uniform of the currently bound program, and of programs bound with useProgram().
void setLighting(bool enabled);
bool lightingEnabled();

// Sets the WideLines.glsl uniforms of the current program. size is the line width or point
// diameter in pixels.
void setWideMode(WideMode mode, float size = 1.0f);

// Binds the given program and applies the global render state (lighting) and show_edges to it.
void useProgram(const ShaderInfo& shaderinfo, bool showedges);

}  // namespace ShaderUtils
