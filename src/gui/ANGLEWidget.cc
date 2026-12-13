#include "gui/ANGLEWidget.h"

#include <cstdint>
#include <vector>

#include <QEvent>
#include <QImage>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QWidget>

#include "glview/angle/ANGLE.h"
#include "glview/system-gl.h"
#include "gui/MetalLayer.h"
#include "utils/printutils.h"

using namespace angle;

namespace {

EGLConfig chooseConfig(EGLDisplay display)
{
  static EGLConfig config = [display]() -> EGLConfig {
    const EGLint attribs[] = {EGL_SURFACE_TYPE,
                              EGL_WINDOW_BIT | EGL_PBUFFER_BIT,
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
    EGLConfig c = nullptr;
    EGLint count = 0;
    if (!egl()->ChooseConfig(display, attribs, &c, 1, &count) || count == 0) return nullptr;
    return c;
  }();
  return config;
}

const EGLint kContextAttribs[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 0, EGL_NONE};

// All widget contexts share their objects with this context, which lives as long as the process:
// Renderers may release their buffers with another view's context current.
EGLContext shareContext(EGLDisplay display, EGLConfig config)
{
  static EGLContext share = egl()->CreateContext(display, config, nullptr, kContextAttribs);
  return share;
}

}  // namespace

ANGLEWidget::ANGLEWidget(QWidget *parent) : QWidget(parent)
{
  // A native NSView is needed for the CAMetalLayer. Don't make the ancestors native as well:
  // That happens while they are being shown, and invalidates their list of children.
  setAttribute(Qt::WA_DontCreateNativeAncestors);
  setAttribute(Qt::WA_NativeWindow);
  setAttribute(Qt::WA_NoSystemBackground);
  setAttribute(Qt::WA_OpaquePaintEvent);
}

ANGLEWidget::~ANGLEWidget()
{
  const EGL *e = egl();
  if (!e || !context_) return;
  EGLDisplay d = display();
  e->MakeCurrent(d, nullptr, nullptr, nullptr);
  e->DestroyContext(d, context_);
  e->DestroySurface(d, surface_);
}

bool ANGLEWidget::ensureInitialized()
{
  if (context_) return true;
  if (failed_) return false;
  failed_ = true;  // Until we succeed

  const EGL *e = egl();
  EGLDisplay d = display();
  if (!e || !d) {
    LOG(message_group::Error,
        "ANGLE (libEGL/libGLESv2) is not available, so the 3D view can't be shown. Set "
        "OPENSCAD_ANGLE_DIR to the directory containing it.");
    return false;
  }
  EGLConfig config = chooseConfig(d);
  if (!config) {
    LOG(message_group::Error, "ANGLE: No suitable EGL config (error 0x%1$x)", e->GetError());
    return false;
  }

  void *view = reinterpret_cast<void *>(winId());
  layer_ = createMetalLayer(view);
  updateMetalLayer(view, layer_, devicePixelRatioF());

  const EGLint surface_attribs[] = {EGL_NONE};
  surface_ = e->CreateWindowSurface(d, config, layer_, surface_attribs);
  if (!surface_) {
    LOG(message_group::Error, "ANGLE: Unable to create window surface (error 0x%1$x)", e->GetError());
    return false;
  }
  context_ = e->CreateContext(d, config, shareContext(d, config), kContextAttribs);
  if (!context_) {
    LOG(message_group::Error, "ANGLE: Unable to create OpenGL ES 3.0 context (error 0x%1$x)",
        e->GetError());
    return false;
  }
  failed_ = false;

  makeCurrent();
  initializeGL();
  resizeGL(width(), height());
  return true;
}

void ANGLEWidget::makeCurrent()
{
  // Like QOpenGLWidget, the context is only created when the widget is first painted
  if (!context_) return;
  egl()->MakeCurrent(display(), surface_, surface_, context_);
}

void ANGLEWidget::doneCurrent()
{
  if (context_) egl()->MakeCurrent(display(), nullptr, nullptr, nullptr);
}

void ANGLEWidget::updateLayer()
{
  if (layer_) updateMetalLayer(reinterpret_cast<void *>(winId()), layer_, devicePixelRatioF());
}

void ANGLEWidget::setViewport()
{
  // Like QOpenGLWidget, which binds its framebuffer before paintGL(): Other code (e.g. the
  // MouseSelector) may have left its own framebuffer object bound.
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  // Like QOpenGLWidget, resizeGL() gets the size in device independent pixels, while the
  // viewport covers all physical pixels.
  const qreal dpr = devicePixelRatioF();
  glViewport(0, 0, static_cast<GLsizei>(width() * dpr), static_cast<GLsizei>(height() * dpr));
}

bool ANGLEWidget::event(QEvent *event)
{
  if (event->type() == QEvent::DevicePixelRatioChange || event->type() == QEvent::ScreenChangeInternal) {
    updateLayer();
    update();
  }
  return QWidget::event(event);
}

void ANGLEWidget::resizeEvent(QResizeEvent *event)
{
  QWidget::resizeEvent(event);
  if (!context_) return;
  updateLayer();
  makeCurrent();
  resizeGL(width(), height());
}

void ANGLEWidget::paintEvent(QPaintEvent * /*event*/)
{
  if (!ensureInitialized()) return;
  makeCurrent();
  setViewport();
  paintGL();
  egl()->SwapBuffers(display(), surface_);
}

QImage ANGLEWidget::grabFramebuffer()
{
  if (!ensureInitialized()) return {};
  makeCurrent();
  setViewport();
  paintGL();
  const qreal dpr = devicePixelRatioF();
  const int w = static_cast<int>(width() * dpr);
  const int h = static_cast<int>(height() * dpr);
  QImage image(w, h, QImage::Format_RGBA8888);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, image.bits());
  image = image.flipped(Qt::Vertical);  // OpenGL's origin is the lower left corner
  image.setDevicePixelRatio(dpr);
  return image;
}
