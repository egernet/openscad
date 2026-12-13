#include "glview/GLView.h"
#include "geometry/linalg.h"
#include "glview/ShaderUtils.h"
#include "core/Selection.h"
#include "glview/system-gl.h"
#include "glview/ColorMap.h"
#include "glview/RenderSettings.h"
#include "utils/printutils.h"
#include "glview/Renderer.h"
#include "utils/degree_trig.h"
#include "glview/hershey.h"
#include "glview/GLMatrix.h"
#include "glview/OverlayRenderer.h"

#include <functional>
#include <memory>
#include <cmath>
#include <cstdio>
#include <string>
#include <algorithm>

#ifdef ENABLE_OPENCSG
#include <opencsg.h>
#endif

namespace {

// Bridge to the legacy fixed-function matrix stack, only used by OpenCSG's depth pass.
// TODO(modern-gl): Remove once OpenCSG supports core profiles.
void loadLegacyMatrices(const Eigen::Matrix4d& projection, const Eigen::Matrix4d& modelview)
{
  glMatrixMode(GL_PROJECTION);
  glLoadMatrixd(projection.data());
  glMatrixMode(GL_MODELVIEW);
  glLoadMatrixd(modelview.data());
}

}  // namespace

GLView::GLView()
{
  aspectratio = 1;
  showedges = false;
  showaxes = false;
  showcrosshairs = false;
  showscale = false;
  colorscheme = &ColorMap::instance().defaultColorScheme();
  cam = Camera();
  far_far_away = RenderSettings::inst()->far_gl_clip_limit;
#ifdef ENABLE_OPENCSG
  is_opencsg_capable = false;
  has_shaders = false;
  static int sId = 0;
  this->opencsg_id = sId++;
#endif
}

GLView::~GLView()
{
  teardownShader();
}

void GLView::setupShader()
{
  if (!overlay) {
    auto renderer = std::make_shared<OverlayRenderer>();
    if (renderer->initialize()) overlay = renderer;
  }
  if (edge_shader) return;

  auto resource = ShaderUtils::compileShaderProgram(ShaderUtils::loadShaderSource("ViewEdges.vert"),
                                                    ShaderUtils::loadShaderSource("ViewEdges.frag"));

  edge_shader = std::make_unique<ShaderUtils::ShaderInfo>(ShaderUtils::ShaderInfo{
    .resource = resource,
    .type = ShaderUtils::ShaderType::EDGE_RENDERING,
    .uniforms =
      {
        {"show_edges", glGetUniformLocation(resource.shader_program, "show_edges")},
      },
    .attributes =
      {
        {"barycentric", glGetAttribLocation(resource.shader_program, "barycentric")},
      },
  });
}

void GLView::teardownShader()
{
  if (vertex_array) {
    glDeleteVertexArrays(1, &vertex_array);
    vertex_array = 0;
  }
  if (overlay) {
    overlay->release();
    overlay.reset();
  }
  if (edge_shader == nullptr) return;  // if OpenGL context was not initialized
  if (edge_shader->resource.shader_program) {
    glDeleteProgram(edge_shader->resource.shader_program);
  }
  if (edge_shader->resource.vertex_shader) {
    glDeleteShader(edge_shader->resource.vertex_shader);
  }
  if (edge_shader->resource.fragment_shader) {
    glDeleteShader(edge_shader->resource.fragment_shader);
  }
}

void GLView::setRenderer(std::shared_ptr<Renderer> r)
{
  this->renderer = r;
}

/* update the color schemes of the Renderer attached to this GLView
   to match the colorscheme of this GLView.*/
void GLView::updateColorScheme()
{
  if (this->renderer) this->renderer->setColorScheme(*this->colorscheme);
}

/* change this GLView's colorscheme to the one given, and update the
   Renderer attached to this GLView as well. */
void GLView::setColorScheme(const ColorScheme& cs)
{
  this->colorscheme = &cs;
  this->updateColorScheme();
}

void GLView::setColorScheme(const std::string& cs)
{
  const auto colorscheme = ColorMap::instance().findColorScheme(cs);
  if (colorscheme) {
    setColorScheme(*colorscheme);
  } else {
    LOG(message_group::UI_Warning, "GLView: unknown colorscheme %1$s", cs);
  }
}

void GLView::resizeGL(int w, int h)
{
  cam.pixel_width = w;
  cam.pixel_height = h;
  glViewport(0, 0, w, h);
  aspectratio = 1.0 * w / h;

  // FIXME: Only run once, not every time the window is resized
  setupShader();
}

void GLView::setCamera(const Camera& cam)
{
  this->cam = cam;
}

void GLView::setupCamera()
{
  const auto dist = cam.zoomValue();
  switch (this->cam.projection) {
  case Camera::ProjectionType::PERSPECTIVE: {
    this->projection_matrix = GLMatrix::perspective(cam.fov, aspectratio, 0.1 * dist, 100 * dist);
    break;
  }
  default:
  case Camera::ProjectionType::ORTHOGONAL: {
    auto height = dist * tan_degrees(cam.fov / 2);
    this->projection_matrix = GLMatrix::ortho(-height * aspectratio, height * aspectratio, -height,
                                              height, -100 * dist, +100 * dist);
    break;
  }
  }
  this->view_matrix = GLMatrix::lookAt({0.0, -dist, 0.0},  // eye
                                       {0.0, 0.0, 0.0},    // center
                                       {0.0, 0.0, 1.0}) *  // up
                      GLMatrix::rotateXYZ(cam.object_rot);
  // translation be part of modelview matrix!
  this->modelview_matrix = this->view_matrix * GLMatrix::translate(cam.object_trans);

  std::copy_n(this->modelview_matrix.data(), 16, this->modelview);
  std::copy_n(this->projection_matrix.data(), 16, this->projection);
}

void GLView::loadModelMatrices() const
{
  // OpenCSG.vert uses gl_ModelViewProjectionMatrix, which must be bit-identical to the "mvp"
  // uniform of our own shaders (GL_EQUAL depth test), so pass the product as the projection.
  if (!core_profile) {
    loadLegacyMatrices(this->projection_matrix * this->modelview_matrix, GLMatrix::identity());
  }
  ShaderUtils::setCameraMatrices(this->projection_matrix, this->modelview_matrix);
  if (edge_shader) {
    ShaderUtils::setMatrices(edge_shader->resource.shader_program, this->projection_matrix,
                             this->modelview_matrix);
  }
}

void GLView::paintGL()
{
  auto bgcol = ColorMap::getColor(*this->colorscheme, RenderColor::BACKGROUND_COLOR);
  auto bgstopcol = ColorMap::getColor(*this->colorscheme, RenderColor::BACKGROUND_STOP_COLOR);
  auto axescolor = ColorMap::getColor(*this->colorscheme, RenderColor::AXES_COLOR);
  auto crosshaircol = ColorMap::getColor(*this->colorscheme, RenderColor::CROSSHAIR_COLOR);

  // Core profiles require a bound vertex array object. Rebind it every frame, as the
  // toolkit may use the context in between.
  if (vertex_array) glBindVertexArray(vertex_array);

  glClearColor(bgcol.r(), bgcol.g(), bgcol.b(), 1.0);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

  if (bgcol != bgstopcol) {
    glDisable(GL_DEPTH_TEST);

    // draw screen aligned quad with color gradient
    const Color4f top(bgcol.r(), bgcol.g(), bgcol.b(), 1.0f);
    const Color4f bottom(bgstopcol.r(), bgstopcol.g(), bgstopcol.b(), 1.0f);
    OverlayBatch batch;
    batch.addTriangle({-1, +1, 0}, top, {+1, +1, 0}, top, {+1, -1, 0}, bottom);
    batch.addTriangle({-1, +1, 0}, top, {+1, -1, 0}, bottom, {-1, -1, 0}, bottom);
    if (overlay) {
      overlay->drawTriangles(batch, GLMatrix::identity(), GLMatrix::identity(), false);
    }
    glEnable(GL_DEPTH_TEST);
  }

  setupCamera();

  // The crosshair should be fixed at the center of the viewport...
  if (showcrosshairs) GLView::showCrosshairs(crosshaircol);
  loadModelMatrices();
  // ...the axis lines need to follow the object translation.
  if (showaxes) GLView::showAxes(axescolor);
  // mark the scale along the axis lines
  if (showaxes && showscale) GLView::showScalemarkers(axescolor);

  ShaderUtils::setLighting(true);
  glDepthFunc(GL_LESS);
  glCullFace(GL_BACK);
  glDisable(GL_CULL_FACE);

  if (this->renderer) {
#if defined(ENABLE_OPENCSG)
    // FIXME: This belongs in the OpenCSG renderer, but it doesn't know about this ID yet
    OpenCSG::setContext(this->opencsg_id);
#endif
    this->renderer->prepare(edge_shader.get());
    if (this->renderer->hasTransparent()) {
      this->renderer->drawOpaque(showedges, edge_shader.get());
      this->renderer->drawTransparent(showedges, edge_shader.get());
      this->renderer->drawTransparentOverlay(showedges, edge_shader.get());
    } else {
      this->renderer->draw(showedges, edge_shader.get());
    }
  }
  Vector3d eyedir(this->modelview[2], this->modelview[6], this->modelview[10]);
  for (const SelectedObject& obj : this->selected_obj) {
    showObject(obj, eyedir, Color4f(1.0f, 0.0f, 0.0f, 1.0f));
  }
  for (const SelectedObject& obj : this->shown_obj) {
    showObject(obj, eyedir, Color4f(0.0f, 1.0f, 0.0f, 1.0f));
  }
  if (showaxes) GLView::showSmallaxes(axescolor);

  // Workaround for inconsistent QT behavior related to handling custom OpenGL widgets that
  // leave non opaque alpha values in final output.
  // On wayland that can cause window to become transparent or blurry trail effect in the
  // parts that contain partially transparent objects.
  //
  // At the end of rendering clear alpha value, so that it doesn't matter how rest of the
  // compositing stack at QT and desktop level would interpret transparent pixels.
  //
  // Solves https://github.com/openscad/openscad/issues/3689.
  //
  // Originally developed by @karliss for FreeCAD (https://github.com/FreeCAD/FreeCAD/pull/19499).
  GLboolean mask[4];
  glGetBooleanv(GL_COLOR_WRITEMASK, mask);
  glColorMask(false, false, false, true);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  glColorMask(mask[0], mask[1], mask[2], mask[3]);
}

#ifdef ENABLE_OPENCSG

void glCompileCheck(GLuint shader)
{
  GLint status;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
  if (status == GL_FALSE) {
    int loglen;
    char logbuffer[1000];
    glGetShaderInfoLog(shader, sizeof(logbuffer), &loglen, logbuffer);
    PRINTDB("OpenGL Shader Program Compile Error:\n%s", logbuffer);
  }
}

void GLView::enable_opencsg_shaders()
{
  // All OpenGL 2 contexts are OpenCSG capable
#ifdef USE_GLEW
  const bool hasOpenGL2_0 = GLEW_VERSION_2_0;
#endif
#ifdef USE_GLAD
  const bool hasOpenGL2_0 = GLAD_GL_VERSION_2_0;
#endif
#ifdef OPENCSG_HAS_SHADER_PIPELINE
  if (core_profile) {
    // Our OpenCSG fork renders with shaders in core profile and OpenGL ES contexts.
    this->is_opencsg_capable = true;
    this->has_shaders = true;
    return;
  }
#endif
  if (core_profile) {
    // Stock OpenCSG's depth pass uses the fixed-function pipeline, which core profiles lack.
    static bool warned = false;
    if (!warned) {
      warned = true;
      LOG(message_group::UI_Warning,
          "OpenCSG preview is not available in an OpenGL core profile context; using Thrown Together "
          "preview instead.");
    }
  } else if (hasOpenGL2_0) {
    this->is_opencsg_capable = true;
    this->has_shaders = true;
  } else {
    display_opencsg_warning();
  }
}
#endif  // ifdef ENABLE_OPENCSG

#ifdef DEBUG
// Requires OpenGL 4.3+
/*
   void GLAPIENTRY MessageCallback(GLenum source, GLenum type, GLuint id, GLenum severity,
                                  GLsizei length, const GLchar* message, const void* userParam)
   {
    fprintf(stderr, "GL CALLBACK: %s type = 0x%X, severity = 0x%X, message = %s\n",
            (type == GL_DEBUG_TYPE_ERROR ? "** GL ERROR **" : "" ),
            type, severity, message);
   }
   //*/
#endif

void GLView::initializeGL()
{
#ifdef DEBUG
/*
   // Requires OpenGL 4.3+
   glEnable              ( GL_DEBUG_OUTPUT );
   glDebugMessageCallback( MessageCallback, 0 );
   //*/
#endif

  core_profile = gl_is_core_profile();
  if (core_profile && !vertex_array) {
    // All attribute state lives in this single vertex array object; the renderers set up their
    // attribute pointers per draw call, as they did with client-side arrays.
    glGenVertexArrays(1, &vertex_array);
    glBindVertexArray(vertex_array);
  }

  glEnable(GL_DEPTH_TEST);

  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

  // Lighting is done in the shaders, see ShaderUtils::setLighting()
#ifdef ENABLE_OPENCSG
  enable_opencsg_shaders();
#endif
}

void GLView::showSmallaxes(const Color4f& col)
{
  if (!overlay) return;
  double axisLength = 10;
  double labelPosition = 13;
  double labelSize = 8;

  auto dpi = this->getDPI();
  // Small axis cross in the lower left corner
  glDepthFunc(GL_ALWAYS);

  // Set up an orthographic projection of the axis cross in the corner
  const auto scale = 90.0;
  const Eigen::Matrix4d axes_projection =
    GLMatrix::translate(-0.8, -0.8, 0.0) *
    GLMatrix::ortho(-scale * dpi * aspectratio, scale * dpi * aspectratio, -scale * dpi, scale * dpi,
                    -scale * dpi, scale * dpi) *
    GLMatrix::lookAt({0.0, -1.0, 0.0},  // eye
                     {0.0, 0.0, 0.0},   // center
                     {0.0, 0.0, 1.0});  // up
  const Eigen::Matrix4d axes_modelview = GLMatrix::rotateXYZ(cam.object_rot);

  OverlayBatch axes;
  axes.setColor(1.0f, 0.0f, 0.0f);
  axes.addLine(Vector3d(0, 0, 0), Vector3d(axisLength * dpi, 0, 0));
  axes.setColor(0.0f, 1.0f, 0.0f);
  axes.addLine(Vector3d(0, 0, 0), Vector3d(0, axisLength * dpi, 0));
  axes.setColor(0.0f, 0.0f, 1.0f);
  axes.addLine(Vector3d(0, 0, 0), Vector3d(0, 0, axisLength * dpi));
  overlay->drawLines(axes, axes_projection, axes_modelview, {.width = dpi});

  GLint viewport[4];
  glGetIntegerv(GL_VIEWPORT, viewport);

  const auto projectLabel = [&](const Vector3d& pos) {
    Vector3d win(0, 0, 0);
    GLMatrix::project(pos, axes_modelview, axes_projection, viewport, win);
    return Vector3d(std::round(win.x()), std::round(win.y()), 0);
  };
  const Vector3d xl = projectLabel({labelPosition * dpi, 0, 0});
  const Vector3d yl = projectLabel({0, labelPosition * dpi, 0});
  const Vector3d zl = projectLabel({0, 0, labelPosition * dpi});

  const double d = labelSize * dpi / 2;
  OverlayBatch labels;
  labels.setColor(col.r(), col.g(), col.b());
  // X Label
  labels.addLine(xl + Vector3d(-d, -d, 0), xl + Vector3d(+d, +d, 0));
  labels.addLine(xl + Vector3d(-d, +d, 0), xl + Vector3d(+d, -d, 0));
  // Y Label
  labels.addLine(yl + Vector3d(0, -d, 0), yl);
  labels.addLine(yl + Vector3d(-d, +d, 0), yl);
  labels.addLine(yl + Vector3d(+d, +d, 0), yl);
  // Z Label
  labels.addLine(zl + Vector3d(-d, -d, 0), zl + Vector3d(+d, -d, 0));
  labels.addLine(zl + Vector3d(-d, +d, 0), zl + Vector3d(+d, +d, 0));
  labels.addLine(zl + Vector3d(-d, -d, 0), zl + Vector3d(+d, +d, 0));

  // Pixel coordinates
  const Eigen::Matrix4d pixel_projection =
    GLMatrix::translate(-1, -1, 0) * GLMatrix::scale(2.0 / viewport[2], 2.0 / viewport[3], 1);
  overlay->drawLines(labels, pixel_projection, GLMatrix::identity(), {.width = dpi});
}

void GLView::showAxes(const Color4f& col)
{
  if (!overlay) return;
  // Large gray axis cross inline with the model
  OverlayBatch solid, dashed;
  solid.setColor(col.r(), col.g(), col.b());
  dashed.setColor(col.r(), col.g(), col.b());
  const Eigen::Vector4d origin(0, 0, 0, 1);
  // w = 0 goes to infinity
  solid.addLineHomogeneous(origin, Eigen::Vector4d(1, 0, 0, 0));
  solid.addLineHomogeneous(origin, Eigen::Vector4d(0, 1, 0, 0));
  solid.addLineHomogeneous(origin, Eigen::Vector4d(0, 0, 1, 0));
  dashed.addLineHomogeneous(origin, Eigen::Vector4d(-1, 0, 0, 0));
  dashed.addLineHomogeneous(origin, Eigen::Vector4d(0, -1, 0, 0));
  dashed.addLineHomogeneous(origin, Eigen::Vector4d(0, 0, -1, 0));

  const float width = this->getDPI();
  overlay->drawLines(solid, projection_matrix, modelview_matrix, {.width = width});
  overlay->drawLines(dashed, projection_matrix, modelview_matrix, {.width = width, .stipple = true});
}

void GLView::showCrosshairs(const Color4f& col)
{
  if (!overlay) return;
  OverlayBatch batch;
  batch.setColor(col.r(), col.g(), col.b());
  const auto vd = cam.zoomValue() / 8;
  for (double xf : {-1.0, 1.0}) {
    for (double yf : {-1.0, 1.0}) {
      batch.addLine(Vector3d(-xf * vd, -yf * vd, -vd), Vector3d(+xf * vd, +yf * vd, +vd));
    }
  }
  // The crosshair is fixed at the center of the viewport, so it doesn't follow the object translation
  overlay->drawLines(batch, projection_matrix, view_matrix, {.width = this->getDPI()});
}

void GLView::showObject(const SelectedObject& obj, const Vector3d& eyedir, const Color4f& col)
{
  if (!overlay) return;
  OverlayBatch batch;
  batch.setColor(col);
  auto vd = cam.zoomValue() / 200.0;
  switch (obj.type) {
  case SelectionType::SELECTION_POINT: {
    const float n = 1 / sqrt(3);
    // create an octaeder
    // x- x+ y- y+ z- z+
    const Vector3d corners[] = {
      obj.p1 - Vector3d(vd, 0, 0), obj.p1 + Vector3d(vd, 0, 0), obj.p1 - Vector3d(0, vd, 0),
      obj.p1 + Vector3d(0, vd, 0), obj.p1 - Vector3d(0, 0, vd), obj.p1 + Vector3d(0, 0, vd),
    };
    int sequence[] = {2, 0, 4, 1, 2, 4, 0, 3, 4, 3, 1, 4, 0, 2, 5, 2, 1, 5, 3, 0, 5, 1, 3, 5};
    for (int i = 0; i < 8; i++) {
      batch.setNormal({(i & 1) ? -n : n, (i & 2) ? -n : n, (i & 4) ? -n : n});
      batch.addTriangle(corners[sequence[i * 3]], corners[sequence[i * 3 + 1]],
                        corners[sequence[i * 3 + 2]]);
    }
  } break;
  case SelectionType::SELECTION_LINE: {
    Vector3d diff = obj.p2 - obj.p1;
    Vector3d wdir = eyedir.cross(diff).normalized() * vd / 2.0;
    batch.addQuad(obj.p1 - wdir, obj.p2 - wdir, obj.p2 + wdir, obj.p1 + wdir);
  } break;
  }
  overlay->drawTriangles(batch, projection_matrix, modelview_matrix, true);
}

void GLView::showScalemarkers(const Color4f& col)
{
  if (!overlay) return;
  // Add scale ticks on large axes
  auto l = cam.zoomValue();
  // With a zero or negative distance, the tick width computed below would be zero, and
  // the loop over the ticks would practically never end.
  if (l <= 0 || !std::isfinite(l)) return;

  OverlayBatch solid, dashed;
  solid.setColor(col.r(), col.g(), col.b());
  dashed.setColor(col.r(), col.g(), col.b());

  // Take log of l, discretize, then exponentiate. This is done so that the tick
  // denominations change every time the viewport gets 10x bigger or smaller,
  // but stays constant in-between. l_adjusted is a step function of l.
  const int log_l = static_cast<int>(floor(log10(l)));
  const double l_adjusted = pow(10, log_l);

  // Calculate tick width.
  const double tick_width = l_adjusted / 10.0;

  const int size_div_sm = 60;  // divisor for l to determine minor tick size
  int line_cnt = 0;

  size_t divs = l / tick_width;
  for (size_t div = 0; div < divs; ++div) {
    double i = div * tick_width;  // i represents the position along the axis
    int size_div;
    if (line_cnt > 0 && line_cnt % 10 == 0) {               // major tick
      size_div = size_div_sm * .5;                          // resize to a major tick
      GLView::decodeMarkerValue(solid, i, l, size_div_sm);  // print number
    } else {                                                // minor tick
      size_div = size_div_sm;                               // set the minor tick to the standard size

      // Draw additional labels if there are few major tick labels visible due to
      // zoom. Because the spacing/units of major tick marks only change when the
      // viewport changes size by a factor of 10, it can be hard to see the
      // major tick labels when when the viewport is slightly larger than size at
      // which the last tick spacing change occurred. When zoom level is such
      // that very few major tick marks are visible, additional labels are drawn
      // every 2 minor ticks. We can detect that very few major ticks are visible
      // by checking if the viewport size is larger than the adjusted scale by
      // only a small ratio.
      const double more_labels_threshold = 3;
      // draw additional labels every 2 minor ticks
      const int more_labels_freq = 2;
      if (line_cnt > 0 && line_cnt % more_labels_freq == 0 && l / l_adjusted < more_labels_threshold) {
        GLView::decodeMarkerValue(solid, i, l, size_div_sm);  // print number
      }
    }
    line_cnt++;

    /*
     * The length of each tick is proportional to the length of the axis
     * (which changes with the zoom value.) l/size_div provides the
     * proportional length
     */
    const double tick = l / size_div;

    // positive axes, 1 arm each
    solid.addLine(Vector3d(i, 0, 0), Vector3d(i, -tick, 0));  // x
    solid.addLine(Vector3d(0, i, 0), Vector3d(-tick, i, 0));  // y
    solid.addLine(Vector3d(0, 0, i), Vector3d(-tick, 0, i));  // z

    // negative axes
    dashed.addLine(Vector3d(-i, 0, 0), Vector3d(-i, -tick, 0));  // x
    dashed.addLine(Vector3d(0, -i, 0), Vector3d(-tick, -i, 0));  // y
    dashed.addLine(Vector3d(0, 0, -i), Vector3d(-tick, 0, -i));  // z
  }

  const float width = this->getDPI();
  overlay->drawLines(solid, projection_matrix, modelview_matrix, {.width = width});
  overlay->drawLines(dashed, projection_matrix, modelview_matrix, {.width = width, .stipple = true});
}

void GLView::decodeMarkerValue(OverlayBatch& batch, double i, double l, int size_div_sm)
{
  // We draw both at once the positive and corresponding negative number.
  const std::string pos_number_str = STR(i);
  const std::string neg_number_str = "-" + pos_number_str;

  const float font_size = (l / size_div_sm);
  const float baseline_offset = font_size / 5;  // hovering a bit above axis

  // Length of the minus sign. We want the digits to be centered around
  // their ticks, but not have the minus prefix shift center of gravity.
  const float prefix_offset = hershey::TextWidth("-", font_size) / 2;

  // Functions that help map 2D axis label drawings into their plane.
  // Since we're just on axis, no need for fancy affine transformation,
  // just swizzling coordinates into the right plane.
  using PlaneMapping =
    std::function<Vector3d(float x, float y, float font_height, float baseline_offset)>;

  const PlaneMapping axis_planes[3] = {
    [](float x, float y, float /*fh*/, float bl) {
      return Vector3d(x, y + bl, 0);  // x-label along x-axis; font drawn above line
    },
    [](float x, float y, float fh, float bl) {
      return Vector3d(-y + (fh + bl), x, 0);  // y-label along y-axis; font below
    },
    [](float x, float y, float fh, float bl) {
      return Vector3d(-y + (fh + bl), 0, x);  // z-label along z-axis; font below
    },
  };
  for (const PlaneMapping& to_plane : axis_planes) {
    // We get 'plot instructions', a sequence of vertices. Translate into line strips
    const auto plot_fun = [&](bool pen_down, float x, float y) {
      if (!pen_down) batch.endStrip();  // Start a new line, coordinates just move not draw
      batch.addStripVertex(to_plane(x, y, font_size, baseline_offset));
    };

    hershey::DrawTextHershey(pos_number_str, i, 0, hershey::TextAlign::kCenter, font_size, plot_fun);
    batch.endStrip();
    hershey::DrawTextHershey(neg_number_str, -i - prefix_offset, 0, hershey::TextAlign::kCenter,
                             font_size, plot_fun);
    batch.endStrip();
  }
}
