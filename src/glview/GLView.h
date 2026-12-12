#pragma once

/* GLView: A basic OpenGL rectangle for rendering images.

   This class is inherited by:

 * QGLview - for Qt GUI
 * OffscreenView - for offscreen rendering, in tests and from command-line
   (This class is also overridden by NULLGL.cc for special experiments)

   The view assumes either a Gimbal Camera (rotation,translation,distance)
   or Vector Camera (eye,center/target) is being used. See Camera.h. The
   cameras are not kept in sync.

   QGLView only uses GimbalCamera while OffscreenView can use either one.
   Some actions (showCrossHairs) only work properly on Gimbal Camera.

 */

#include <memory>
#include <Eigen/Core>
#include <Eigen/Geometry>
#include <string>
#include <vector>
#include "glview/Camera.h"
#include "glview/ShaderUtils.h"
#include "geometry/linalg.h"
#include "glview/ColorMap.h"
#include "glview/system-gl.h"
#include "core/Selection.h"
#include "glview/Renderer.h"

class OverlayBatch;
class OverlayRenderer;

class GLView
{
public:
  GLView();
  virtual ~GLView();

  void setupShader();
  void teardownShader();

  void setRenderer(std::shared_ptr<Renderer> r);
  [[nodiscard]] Renderer *getRenderer() const { return this->renderer.get(); }

  void initializeGL();
  void resizeGL(int w, int h);
  virtual void paintGL();

  void setCamera(const Camera& cam);
  // Computes the camera matrices and loads the view matrix (without object translation).
  void setupCamera();
  // Loads the camera matrices including the object translation (as used for drawing the model).
  void loadModelMatrices() const;

  void setColorScheme(const ColorScheme& cs);
  void setColorScheme(const std::string& cs);
  void updateColorScheme();

  [[nodiscard]] bool showAxes() const { return this->showaxes; }
  void setShowAxes(bool enabled) { this->showaxes = enabled; }
  [[nodiscard]] bool showScaleProportional() const { return this->showscale; }
  void setShowScaleProportional(bool enabled) { this->showscale = enabled; }
  [[nodiscard]] bool showEdges() const { return this->showedges; }
  void setShowEdges(bool enabled) { this->showedges = enabled; }
  [[nodiscard]] bool showCrosshairs() const { return this->showcrosshairs; }
  void setShowCrosshairs(bool enabled) { this->showcrosshairs = enabled; }

  virtual bool save(const char *filename) const = 0;
  [[nodiscard]] virtual std::string getRendererInfo() const = 0;
  virtual float getDPI() { return 1.0f; }

  std::unique_ptr<ShaderUtils::ShaderInfo> edge_shader;
  // Draws view decorations (axes, crosshairs, ...). Null until setupShader() has been called.
  std::shared_ptr<OverlayRenderer> overlay;
  std::shared_ptr<Renderer> renderer;
  const ColorScheme *colorscheme;
  Camera cam;
  double far_far_away;
  double aspectratio;
  bool showaxes;
  bool showedges;
  bool showcrosshairs;
  bool showscale;
  // Camera matrices, computed by setupCamera().
  Eigen::Matrix4d projection_matrix = Eigen::Matrix4d::Identity();
  Eigen::Matrix4d view_matrix = Eigen::Matrix4d::Identity();       // without object translation
  Eigen::Matrix4d modelview_matrix = Eigen::Matrix4d::Identity();  // with object translation
  // Column-major copies of modelview_matrix and projection_matrix.
  GLdouble modelview[16];
  GLdouble projection[16];
  std::vector<SelectedObject> selected_obj;
  std::vector<SelectedObject> shown_obj;

#ifdef ENABLE_OPENCSG
  bool is_opencsg_capable;
  bool has_shaders;
  // OpenGL 3.2+ core profile context: no fixed-function pipeline, a vertex array object is required
  bool core_profile = false;
  GLuint vertex_array = 0;
  void enable_opencsg_shaders();
  virtual void display_opencsg_warning() = 0;
  int opencsg_id;
#endif
  void showObject(const SelectedObject& pt, const Vector3d& eyedir, const Color4f& col);

private:
  void showCrosshairs(const Color4f& col);
  void showAxes(const Color4f& col);
  void showSmallaxes(const Color4f& col);
  void showScalemarkers(const Color4f& col);
  void decodeMarkerValue(OverlayBatch& batch, double i, double l, int size_div_sm);
};
