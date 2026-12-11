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

// Sets the camera matrices on a program using the "mvp" and "modelview" uniforms (if present).
void setMatrices(GLuint program, const Eigen::Matrix4d& projection, const Eigen::Matrix4d& modelview);

// Replacement for glEnable/glDisable(GL_LIGHTING): Global state which is applied to the
// "lighting" uniform of the currently bound program, and of programs bound with useProgram().
void setLighting(bool enabled);
bool lightingEnabled();

// Binds the given program and applies the global render state (lighting) and show_edges to it.
void useProgram(const ShaderInfo& shaderinfo, bool showedges);

}  // namespace ShaderUtils
