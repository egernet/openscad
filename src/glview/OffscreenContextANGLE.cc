#include "glview/OffscreenContextANGLE.h"

#include <cstddef>
#include <memory>
#include <sstream>
#include <string>

#include "glview/OffscreenContext.h"
#include "glview/angle/ANGLE.h"
#include "utils/printutils.h"

using namespace angle;

class OffscreenContextANGLE : public OffscreenContext
{
public:
  OffscreenContextANGLE(int width, int height) : OffscreenContext(width, height) {}
  ~OffscreenContextANGLE() override
  {
    const EGL *e = egl();
    if (!e || !display_) return;
    e->MakeCurrent(display_, nullptr, nullptr, nullptr);
    if (context_) e->DestroyContext(display_, context_);
    if (surface_) e->DestroySurface(display_, surface_);
  }

  std::string getInfo() const override
  {
    std::ostringstream out;
    out << "GL context creator: ANGLE (EGL " << egl()->QueryString(display_, EGL_VERSION) << ")\n"
        << "ANGLE library directory: " << libraryDirectory() << "\n";
    return out.str();
  }

  bool makeCurrent() const override
  {
    if (!egl()->MakeCurrent(display_, surface_, surface_, context_)) {
      LOG("eglMakeCurrent() failed (error 0x%1$x)", egl()->GetError());
      return false;
    }
    return true;
  }

  EGLDisplay display_ = nullptr;
  EGLSurface surface_ = nullptr;
  EGLContext context_ = nullptr;
};

std::shared_ptr<OffscreenContext> CreateOffscreenContextANGLE(size_t width, size_t height)
{
  const EGL *e = egl();
  if (!e) {
    LOG("ANGLE (libEGL/libGLESv2) not found; set OPENSCAD_ANGLE_DIR to its directory");
    return nullptr;
  }
  auto ctx = std::make_shared<OffscreenContextANGLE>(width, height);
  ctx->display_ = display();
  if (!ctx->display_) return nullptr;

  const EGLint config_attribs[] = {EGL_SURFACE_TYPE,
                                   EGL_PBUFFER_BIT,
                                   EGL_RENDERABLE_TYPE,
                                   EGL_OPENGL_ES3_BIT,
                                   EGL_RED_SIZE,
                                   8,
                                   EGL_GREEN_SIZE,
                                   8,
                                   EGL_BLUE_SIZE,
                                   8,
                                   EGL_ALPHA_SIZE,
                                   8,
                                   EGL_DEPTH_SIZE,
                                   24,
                                   EGL_STENCIL_SIZE,
                                   8,
                                   EGL_NONE};
  EGLConfig config = nullptr;
  EGLint num_configs = 0;
  if (!e->ChooseConfig(ctx->display_, config_attribs, &config, 1, &num_configs) || num_configs == 0) {
    LOG("ANGLE: No suitable EGL config (error 0x%1$x)", e->GetError());
    return nullptr;
  }
  e->BindAPI(EGL_OPENGL_ES_API);

  // We render into our own framebuffer object, so the surface size doesn't matter much.
  const EGLint surface_attribs[] = {EGL_WIDTH, static_cast<EGLint>(width), EGL_HEIGHT,
                                    static_cast<EGLint>(height), EGL_NONE};
  ctx->surface_ = e->CreatePbufferSurface(ctx->display_, config, surface_attribs);
  if (!ctx->surface_) {
    LOG("ANGLE: Unable to create pbuffer surface (error 0x%1$x)", e->GetError());
    return nullptr;
  }
  const EGLint context_attribs[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 0,
                                    EGL_NONE};
  ctx->context_ = e->CreateContext(ctx->display_, config, nullptr, context_attribs);
  if (!ctx->context_) {
    LOG("ANGLE: Unable to create OpenGL ES 3.0 context (error 0x%1$x)", e->GetError());
    return nullptr;
  }
  return ctx;
}
