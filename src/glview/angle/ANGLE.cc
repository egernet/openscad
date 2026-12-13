#include "glview/angle/ANGLE.h"

#include <dlfcn.h>

#include <cstdlib>
#include <string>
#include <vector>

#include "platform/PlatformUtils.h"
#include "utils/printutils.h"

namespace angle {

namespace {

#ifdef __APPLE__
constexpr const char *kEGLLibrary = "libEGL.dylib";
constexpr const char *kGLESLibrary = "libGLESv2.dylib";
#else
constexpr const char *kEGLLibrary = "libEGL.so";
constexpr const char *kGLESLibrary = "libGLESv2.so";
#endif

std::string loaded_directory;

void *openLibraries()
{
  std::vector<std::string> directories;
  if (const char *dir = std::getenv("OPENSCAD_ANGLE_DIR")) directories.emplace_back(dir);
  const fs::path app = PlatformUtils::applicationPath();
  directories.push_back((app / ".." / "Frameworks").string());
  directories.push_back(app.string());
  directories.emplace_back();  // default search path

  for (const auto& dir : directories) {
    const std::string prefix = dir.empty() ? "" : dir + "/";
    // libEGL loads libGLESv2 at runtime; load it first so it's found in the same directory.
    void *gles = dlopen((prefix + kGLESLibrary).c_str(), RTLD_NOW | RTLD_GLOBAL);
    if (!gles) continue;
    if (void *handle = dlopen((prefix + kEGLLibrary).c_str(), RTLD_NOW | RTLD_GLOBAL)) {
      loaded_directory = dir.empty() ? "(default search path)" : dir;
      return handle;
    }
  }
  return nullptr;
}

template <typename T>
bool load(void *handle, T& function, const char *name)
{
  function = reinterpret_cast<T>(dlsym(handle, name));
  return function != nullptr;
}

EGL *loadEGL()
{
  void *handle = openLibraries();
  if (!handle) return nullptr;

  static EGL e{};
  bool ok = true;
  ok &= load(handle, e.GetDisplay, "eglGetDisplay");
  ok &= load(handle, e.Initialize, "eglInitialize");
  ok &= load(handle, e.Terminate, "eglTerminate");
  ok &= load(handle, e.QueryString, "eglQueryString");
  ok &= load(handle, e.BindAPI, "eglBindAPI");
  ok &= load(handle, e.ChooseConfig, "eglChooseConfig");
  ok &= load(handle, e.CreatePbufferSurface, "eglCreatePbufferSurface");
  ok &= load(handle, e.CreateWindowSurface, "eglCreateWindowSurface");
  ok &= load(handle, e.DestroySurface, "eglDestroySurface");
  ok &= load(handle, e.CreateContext, "eglCreateContext");
  ok &= load(handle, e.DestroyContext, "eglDestroyContext");
  ok &= load(handle, e.MakeCurrent, "eglMakeCurrent");
  ok &= load(handle, e.SwapBuffers, "eglSwapBuffers");
  ok &= load(handle, e.GetError, "eglGetError");
  ok &= load(handle, e.GetProcAddress, "eglGetProcAddress");
  if (!ok) {
    LOG(message_group::Error, "ANGLE: libEGL in %1$s lacks required functions", loaded_directory);
    return nullptr;
  }
  e.GetPlatformDisplayEXT =
    reinterpret_cast<decltype(e.GetPlatformDisplayEXT)>(e.GetProcAddress("eglGetPlatformDisplayEXT"));
  return &e;
}

}  // namespace

const EGL *egl()
{
  static const EGL *instance = loadEGL();
  return instance;
}

EGLDisplay display()
{
  static EGLDisplay dpy = []() -> EGLDisplay {
    const EGL *e = egl();
    if (!e) return nullptr;
    EGLDisplay d = nullptr;
    if (e->GetPlatformDisplayEXT) {
#ifdef __APPLE__
      const EGLint attribs[] = {EGL_PLATFORM_ANGLE_TYPE_ANGLE, EGL_PLATFORM_ANGLE_TYPE_METAL_ANGLE,
                                EGL_NONE};
#else
      const EGLint attribs[] = {EGL_NONE};
#endif
      d = e->GetPlatformDisplayEXT(EGL_PLATFORM_ANGLE_ANGLE, nullptr, attribs);
    }
    if (!d) d = e->GetDisplay(nullptr);
    EGLint major = 0, minor = 0;
    if (!d || !e->Initialize(d, &major, &minor)) {
      LOG(message_group::Error, "ANGLE: Unable to initialize EGL display (error 0x%1$x)", e->GetError());
      return nullptr;
    }
    PRINTDB("ANGLE: EGL %d.%d, %s", major % minor % e->QueryString(d, EGL_VERSION));
    return d;
  }();
  return dpy;
}

void *getProcAddress(const char *name)
{
  const EGL *e = egl();
  return e ? e->GetProcAddress(name) : nullptr;
}

std::string libraryDirectory()
{
  return loaded_directory;
}

}  // namespace angle
