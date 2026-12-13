#pragma once

/*
   Runtime loader for ANGLE (https://chromium.googlesource.com/angle/angle), which implements
   OpenGL ES 3 and EGL on top of Metal on macOS (and Direct3D/Vulkan elsewhere).

   ANGLE is loaded with dlopen(), so it is an optional runtime dependency. The libraries
   (libEGL and libGLESv2) are searched for in:
   1. $OPENSCAD_ANGLE_DIR
   2. The application bundle's Frameworks directory, and next to the executable
   3. The default dynamic library search path
 */

#include <cstdint>
#include <string>

namespace angle {

using EGLDisplay = void *;
using EGLConfig = void *;
using EGLSurface = void *;
using EGLContext = void *;
using EGLint = int32_t;
using EGLBoolean = unsigned int;
using EGLenum = unsigned int;

constexpr EGLint EGL_NONE = 0x3038;
constexpr EGLint EGL_TRUE = 1;
constexpr EGLint EGL_ALPHA_SIZE = 0x3021;
constexpr EGLint EGL_BLUE_SIZE = 0x3022;
constexpr EGLint EGL_GREEN_SIZE = 0x3023;
constexpr EGLint EGL_RED_SIZE = 0x3024;
constexpr EGLint EGL_DEPTH_SIZE = 0x3025;
constexpr EGLint EGL_STENCIL_SIZE = 0x3026;
constexpr EGLint EGL_SAMPLES = 0x3031;
constexpr EGLint EGL_SAMPLE_BUFFERS = 0x3032;
constexpr EGLint EGL_SURFACE_TYPE = 0x3033;
constexpr EGLint EGL_RENDERABLE_TYPE = 0x3040;
constexpr EGLint EGL_HEIGHT = 0x3056;
constexpr EGLint EGL_WIDTH = 0x3057;
constexpr EGLint EGL_VENDOR = 0x3053;
constexpr EGLint EGL_VERSION = 0x3054;
constexpr EGLint EGL_EXTENSIONS = 0x3055;
constexpr EGLint EGL_CONTEXT_MAJOR_VERSION = 0x3098;
constexpr EGLint EGL_CONTEXT_MINOR_VERSION = 0x30FB;
constexpr EGLint EGL_PBUFFER_BIT = 0x0001;
constexpr EGLint EGL_WINDOW_BIT = 0x0004;
constexpr EGLint EGL_OPENGL_ES3_BIT = 0x0040;
constexpr EGLenum EGL_OPENGL_ES_API = 0x30A0;
constexpr EGLenum EGL_PLATFORM_ANGLE_ANGLE = 0x3202;
constexpr EGLint EGL_PLATFORM_ANGLE_TYPE_ANGLE = 0x3203;
constexpr EGLint EGL_PLATFORM_ANGLE_TYPE_METAL_ANGLE = 0x3489;

// The subset of EGL used by OpenSCAD
struct EGL {
  EGLDisplay (*GetPlatformDisplayEXT)(EGLenum platform, void *native_display, const EGLint *attrib_list);
  EGLDisplay (*GetDisplay)(void *display_id);
  EGLBoolean (*Initialize)(EGLDisplay dpy, EGLint *major, EGLint *minor);
  EGLBoolean (*Terminate)(EGLDisplay dpy);
  const char *(*QueryString)(EGLDisplay dpy, EGLint name);
  EGLBoolean (*BindAPI)(EGLenum api);
  EGLBoolean (*ChooseConfig)(EGLDisplay dpy, const EGLint *attrib_list, EGLConfig *configs,
                             EGLint config_size, EGLint *num_config);
  EGLSurface (*CreatePbufferSurface)(EGLDisplay dpy, EGLConfig config, const EGLint *attrib_list);
  EGLSurface (*CreateWindowSurface)(EGLDisplay dpy, EGLConfig config, void *win,
                                    const EGLint *attrib_list);
  EGLBoolean (*DestroySurface)(EGLDisplay dpy, EGLSurface surface);
  EGLContext (*CreateContext)(EGLDisplay dpy, EGLConfig config, EGLContext share_context,
                              const EGLint *attrib_list);
  EGLBoolean (*DestroyContext)(EGLDisplay dpy, EGLContext ctx);
  EGLBoolean (*MakeCurrent)(EGLDisplay dpy, EGLSurface draw, EGLSurface read, EGLContext ctx);
  EGLBoolean (*SwapBuffers)(EGLDisplay dpy, EGLSurface surface);
  EGLint (*GetError)();
  void *(*GetProcAddress)(const char *procname);
};

// Loads ANGLE on first use. Returns nullptr if it is not available.
const EGL *egl();

// Returns the ANGLE Metal display, initialized, or nullptr.
EGLDisplay display();

// For loading OpenGL ES functions, e.g. with gladLoadGL()
void *getProcAddress(const char *name);

// The directory ANGLE was loaded from, for diagnostics
std::string libraryDirectory();

}  // namespace angle
