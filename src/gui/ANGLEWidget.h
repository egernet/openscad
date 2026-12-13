#pragma once

/*
   ANGLEWidget: A widget with an OpenGL ES 3 context provided by ANGLE, which renders with
   Metal on macOS (into a CAMetalLayer), instead of Apple's deprecated OpenGL.

   It mimics the parts of QOpenGLWidget's API used by QGLView: subclasses override
   initializeGL(), resizeGL() and paintGL(), and call update() to repaint.
 */

#include <QImage>
#include <QWidget>

#include "glview/angle/ANGLE.h"

class QEvent;
class QPaintEvent;
class QResizeEvent;

class ANGLEWidget : public QWidget
{
  Q_OBJECT

public:
  explicit ANGLEWidget(QWidget *parent = nullptr);
  ~ANGLEWidget() override;

  // Does nothing until the widget has been painted for the first time, like QOpenGLWidget
  void makeCurrent();
  void doneCurrent();
  [[nodiscard]] bool isValid() const { return context_ != nullptr; }
  // Renders a frame and returns it, like QOpenGLWidget::grabFramebuffer()
  QImage grabFramebuffer();

protected:
  virtual void initializeGL() {}
  virtual void resizeGL(int /*w*/, int /*h*/) {}
  virtual void paintGL() {}

  bool event(QEvent *event) override;
  void paintEvent(QPaintEvent *event) override;
  void resizeEvent(QResizeEvent *event) override;

private:
  bool ensureInitialized();
  void updateLayer();
  void setViewport();

  angle::EGLSurface surface_ = nullptr;
  angle::EGLContext context_ = nullptr;
  void *layer_ = nullptr;  // CAMetalLayer
  bool failed_ = false;
};
