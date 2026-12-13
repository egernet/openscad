
/* OpenGL helper functions */

#ifdef USE_GLAD
#define GLAD_GL_IMPLEMENTATION
#define GLAD_EGL_IMPLEMENTATION
#ifdef _WIN32
#define GLAD_WGL_IMPLEMENTATION
#endif
#endif

#include "glview/system-gl.h"

#include <algorithm>
#include <iostream>
#include <vector>
#include <sstream>
#include <string>

#include <boost/algorithm/string.hpp>
#include <boost/format.hpp>

const char *glErrorString(GLenum err)
{
  switch (err) {
  case GL_NO_ERROR:                      return "no error";
  case GL_INVALID_ENUM:                  return "invalid enumerant";
  case GL_INVALID_VALUE:                 return "invalid value";
  case GL_INVALID_OPERATION:             return "invalid operation";
  case GL_INVALID_FRAMEBUFFER_OPERATION: return "invalid framebuffer operation";
  case GL_OUT_OF_MEMORY:                 return "out of memory";
#ifdef GL_STACK_OVERFLOW
  case GL_STACK_OVERFLOW:  return "stack overflow";
  case GL_STACK_UNDERFLOW: return "stack underflow";
#endif
  default: return "unknown error";
  }
}

bool gl_is_gles()
{
  const auto *version = reinterpret_cast<const char *>(glGetString(GL_VERSION));
  return version && std::string(version).rfind("OpenGL ES", 0) == 0;
}

static double gl_version()
{
  std::string tmp((const char *)glGetString(GL_VERSION));
  // e.g. "OpenGL ES 3.0.0 (ANGLE 2.1.25000 ...)"
  if (const auto pos = tmp.find_first_of("0123456789"); pos != std::string::npos) tmp = tmp.substr(pos);
  std::vector<std::string> strs;
  boost::split(strs, tmp, boost::is_any_of("."));
  std::stringstream out;
  if (strs.size() >= 2) {
    out << strs[0] << "." << strs[1];
  } else {
    out << "0.0";
  }
  double d;
  out >> d;
  return d;
}

bool gl_is_core_profile()
{
  // OpenGL ES has no fixed-function pipeline either
  if (gl_is_gles()) return true;
  // GL_CONTEXT_PROFILE_MASK is only valid in 3.2+ contexts; querying it earlier is an error.
  if (gl_version() < 3.2) return false;
  GLint mask = 0;
  glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &mask);
  return (mask & GL_CONTEXT_CORE_PROFILE_BIT) != 0;
}

std::string gl_extensions_dump()
{
  std::string tmp;
  if (gl_version() >= 3.0) {
    GLint numexts = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &numexts);
    for (int i = 0; i < numexts; ++i) {
      tmp += (const char *)glGetStringi(GL_EXTENSIONS, i);
      tmp += " ";
    }
  } else {
    tmp = (const char *)glGetString(GL_EXTENSIONS);
  }
  std::vector<std::string> extensions;
  boost::split(extensions, tmp, boost::is_any_of(" "));
  std::sort(extensions.begin(), extensions.end());
  std::ostringstream out;
  out << "GL Extensions:";
  for (auto& extension : extensions) {
    out << extension << "\n";
  }
  return out.str();
}

std::string gl_dump()
{
  GLint rbits, gbits, bbits, abits, dbits, sbits;
  glGetIntegerv(GL_RED_BITS, &rbits);
  glGetIntegerv(GL_GREEN_BITS, &gbits);
  glGetIntegerv(GL_BLUE_BITS, &bbits);
  glGetIntegerv(GL_ALPHA_BITS, &abits);
  glGetIntegerv(GL_DEPTH_BITS, &dbits);
  glGetIntegerv(GL_STENCIL_BITS, &sbits);

  std::ostringstream out;
#ifdef USE_GLEW
  out << "GLEW version: " << glewGetString(GLEW_VERSION);
#endif
#ifdef USE_GLAD
  out << "GLAD version: " << GLAD_GENERATOR_VERSION;
#endif
  out << "\nOpenGL Version: " << (const char *)glGetString(GL_VERSION)
      << "\nGL Renderer: " << (const char *)glGetString(GL_RENDERER)
      << "\nGL Vendor: " << (const char *)glGetString(GL_VENDOR)
      << boost::format("\nRGBA(%d%d%d%d), depth(%d), stencil(%d)") % rbits % gbits % bbits % abits %
           dbits % sbits;
  out << "\nGL_ARB_framebuffer_object: " << (hasGLExtension(ARB_framebuffer_object) ? "yes" : "no")
      << "\nGL_EXT_framebuffer_object: " << (hasGLExtension(EXT_framebuffer_object) ? "yes" : "no")
      << "\nGL_EXT_packed_depth_stencil: " << (hasGLExtension(EXT_packed_depth_stencil) ? "yes" : "no")
      << "\n";
  return out.str();
}
