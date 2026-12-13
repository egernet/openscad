#include "glview/ShaderUtils.h"

#include <cstdio>
#include <sstream>
#include <string>
#include <fstream>

#include "utils/printutils.h"
#include "platform/PlatformUtils.h"

namespace ShaderUtils {

std::string loadShaderSource(const std::string& name)
{
  std::string shaderPath = (PlatformUtils::resourcePath("shaders") / name).string();
  std::ifstream f(shaderPath);
  if (!f.is_open()) {
    LOG(message_group::UI_Error, "Cannot open shader source file: '%1$s'", shaderPath);
    return {};
  }
  // Replace lines of the form: #include "file"
  const std::string directive = "#include \"";
  std::ostringstream buffer;
  std::string line;
  while (std::getline(f, line)) {
    if (line.compare(0, directive.size(), directive) == 0) {
      const auto end = line.find('"', directive.size());
      if (end != std::string::npos) {
        buffer << loadShaderSource(line.substr(directive.size(), end - directive.size()));
        continue;
      }
    }
    buffer << line << '\n';
  }
  return buffer.str();
}

// Our shaders are written in GLSL 1.20, which compatibility contexts (e.g. the OpenGL 2.1 context
// on macOS) accept, but core profile and OpenGL ES contexts don't. There, replace the version
// directive with GLSL 1.50 or GLSL ES 3.00, and map the removed keywords and built-ins to their
// replacements.
std::string adaptShaderSource(const std::string& source, GLenum stage)
{
  if (!gl_is_core_profile()) return source;
  const std::string directive = "#version 120";
  if (source.compare(0, directive.size(), directive) != 0) return source;

  std::string header =
    gl_is_gles() ? "#version 300 es\nprecision highp float;\nprecision highp int;\n" : "#version 150\n";
  header += "#define OPENSCAD_CORE_PROFILE 1\n";
  if (stage == GL_VERTEX_SHADER) {
    header +=
      "#define attribute in\n"
      "#define varying out\n";
  } else {
    header +=
      "#define varying in\n"
      "out vec4 openscad_FragColor;\n"
      "#define gl_FragColor openscad_FragColor\n";
  }
  // Keep the line numbers in compiler messages matching the source file.
  header += "#line 2\n";
  const auto eol = source.find('\n');
  return header + (eol == std::string::npos ? "" : source.substr(eol + 1));
}

ShaderResource compileShaderProgram(const std::string& vs_input, const std::string& fs_input)
{
  int shaderstatus;
  const std::string vs_str = adaptShaderSource(vs_input, GL_VERTEX_SHADER);
  const std::string fs_str = adaptShaderSource(fs_input, GL_FRAGMENT_SHADER);
  const char *vs_source = vs_str.c_str();
  const char *fs_source = fs_str.c_str();
  // Compile the shaders
  GL_CHECKD(auto vertex_shader = glCreateShader(GL_VERTEX_SHADER));
  glShaderSource(vertex_shader, 1, (const GLchar **)&vs_source, nullptr);
  glCompileShader(vertex_shader);
  glGetShaderiv(vertex_shader, GL_COMPILE_STATUS, &shaderstatus);
  if (shaderstatus != GL_TRUE) {
    int loglen;
    char logbuffer[1000];
    glGetShaderInfoLog(vertex_shader, sizeof(logbuffer), &loglen, logbuffer);
    // FIXME: Use OpenCAD log to error instead of stderr
    fprintf(stderr, __FILE__ ": OpenGL vertex shader Error:\n%.*s\n\n", loglen, logbuffer);
    return {};
  }

  GL_CHECKD(auto fragment_shader = glCreateShader(GL_FRAGMENT_SHADER));
  glShaderSource(fragment_shader, 1, (const GLchar **)&fs_source, nullptr);
  glCompileShader(fragment_shader);
  glGetShaderiv(fragment_shader, GL_COMPILE_STATUS, &shaderstatus);
  if (shaderstatus != GL_TRUE) {
    int loglen;
    char logbuffer[1000];
    glGetShaderInfoLog(fragment_shader, sizeof(logbuffer), &loglen, logbuffer);
    // FIXME: Use OpenCAD log to error instead of stderr
    fprintf(stderr, __FILE__ ": OpenGL fragment shader Error:\n%.*s\n\n", loglen, logbuffer);
    return {};
  }

  // Link
  auto shader_prog = glCreateProgram();
  glAttachShader(shader_prog, vertex_shader);
  glAttachShader(shader_prog, fragment_shader);
  glBindAttribLocation(shader_prog, ATTRIB_POSITION, "position");
  glBindAttribLocation(shader_prog, ATTRIB_NORMAL, "normal");
  glBindAttribLocation(shader_prog, ATTRIB_COLOR, "color");
  glBindAttribLocation(shader_prog, ATTRIB_BARYCENTRIC, "barycentric");
  glBindAttribLocation(shader_prog, ATTRIB_OTHER, "other");
  glBindAttribLocation(shader_prog, ATTRIB_CORNER, "corner");
  GL_CHECKD(glLinkProgram(shader_prog));

  GLint status;
  glGetProgramiv(shader_prog, GL_LINK_STATUS, &status);
  if (status == GL_FALSE) {
    int loglen;
    char logbuffer[1000];
    glGetProgramInfoLog(shader_prog, sizeof(logbuffer), &loglen, logbuffer);
    // FIXME: Use OpenCAD log to error instead of stderr
    fprintf(stderr, __FILE__ ": OpenGL Program Linker Error:\n%.*s\n\n", loglen, logbuffer);
    return {};
  } else {
    glValidateProgram(shader_prog);
    glGetProgramiv(shader_prog, GL_VALIDATE_STATUS, &status);
    if (!status) {
      int loglen;
      char logbuffer[1000];
      glGetProgramInfoLog(shader_prog, sizeof(logbuffer), &loglen, logbuffer);
      // FIXME: Use OpenCAD log to error instead of stderr
      fprintf(stderr, __FILE__ ": OpenGL Program Validation results:\n%.*s\n\n", loglen, logbuffer);
      return {};
    }
  }

  return {
    .shader_program = shader_prog,
    .vertex_shader = vertex_shader,
    .fragment_shader = fragment_shader,
  };
}

namespace {

bool lighting_enabled = true;
Eigen::Matrix4d camera_projection = Eigen::Matrix4d::Identity();
Eigen::Matrix4d camera_modelview = Eigen::Matrix4d::Identity();

void applyLighting(GLuint program)
{
  if (!program) return;
  const GLint location = glGetUniformLocation(program, "lighting");
  if (location >= 0) glUniform1i(location, lighting_enabled ? 1 : 0);
}

}  // namespace

void setMatrices(GLuint program, const Eigen::Matrix4d& projection, const Eigen::Matrix4d& modelview)
{
  if (!program) return;
  const Eigen::Matrix4f mvp = (projection * modelview).cast<float>();
  const Eigen::Matrix4f mv = modelview.cast<float>();
  GLint current = 0;
  glGetIntegerv(GL_CURRENT_PROGRAM, &current);
  glUseProgram(program);
  if (const GLint location = glGetUniformLocation(program, "mvp"); location >= 0) {
    glUniformMatrix4fv(location, 1, GL_FALSE, mvp.data());
  }
  if (const GLint location = glGetUniformLocation(program, "modelview"); location >= 0) {
    glUniformMatrix4fv(location, 1, GL_FALSE, mv.data());
  }
  glUseProgram(current);
}

void setCameraMatrices(const Eigen::Matrix4d& projection, const Eigen::Matrix4d& modelview)
{
  camera_projection = projection;
  camera_modelview = modelview;
}

void applyCameraMatrices(GLuint program) { setMatrices(program, camera_projection, camera_modelview); }

void setLighting(bool enabled)
{
  lighting_enabled = enabled;
  GLint current = 0;
  glGetIntegerv(GL_CURRENT_PROGRAM, &current);
  applyLighting(current);
}

bool lightingEnabled()
{
  return lighting_enabled;
}

void setWideMode(WideMode mode, float size)
{
  GLint program = 0;
  glGetIntegerv(GL_CURRENT_PROGRAM, &program);
  if (!program) return;
  if (const GLint location = glGetUniformLocation(program, "wide_mode"); location >= 0) {
    glUniform1i(location, static_cast<GLint>(mode));
  }
  if (mode == WideMode::NONE) return;
  if (const GLint location = glGetUniformLocation(program, "wide_size"); location >= 0) {
    glUniform1f(location, size);
  }
  if (const GLint location = glGetUniformLocation(program, "viewport_size"); location >= 0) {
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    glUniform2f(location, static_cast<GLfloat>(viewport[2]), static_cast<GLfloat>(viewport[3]));
  }
}

void useProgram(const ShaderInfo& shaderinfo, bool showedges)
{
  const GLuint program = shaderinfo.resource.shader_program;
  GL_CHECKD(glUseProgram(program));
  applyLighting(program);
  if (const auto it = shaderinfo.uniforms.find("show_edges"); it != shaderinfo.uniforms.end()) {
    glUniform1i(it->second, showedges ? 1 : 0);
  }
  // Used when a vertex state has no normals (the legacy pipeline's default normal)
  glVertexAttrib3f(ATTRIB_NORMAL, 0.0f, 0.0f, 1.0f);
}

}  // namespace ShaderUtils
