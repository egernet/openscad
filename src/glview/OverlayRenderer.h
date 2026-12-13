#pragma once

/*
   OverlayRenderer: Draws view decorations (background gradient, axes, scale
   markers, crosshairs, selection markers) using a vertex buffer and a shader,
   replacing the legacy glBegin()/glEnd() immediate mode.

   Usage:
     OverlayBatch batch;
     batch.setColor(col);
     batch.addLine(Vector3d(0, 0, 0), Vector3d(1, 0, 0));
     overlay.drawLines(batch, projection, modelview, {.width = linewidth});
 */

#include <vector>

#include <Eigen/Core>

#include "geometry/linalg.h"
#include "glview/system-gl.h"

struct OverlayVertex {
  float position[4];
  float color[4];
  float normal[3];
  float line_start[4];
  float other[4];   // WideLines.glsl: the other end of the line segment
  float corner[2];  // WideLines.glsl: (0, side of the line segment)
};

class OverlayBatch
{
public:
  void setColor(const Color4f& color) { color_ = color.toVector4f(); }
  void setColor(float r, float g, float b, float a = 1.0f) { color_ = Eigen::Vector4f(r, g, b, a); }
  void setNormal(const Eigen::Vector3f& normal) { normal_ = normal; }

  // Points use homogeneous coordinates; w == 0 means a point at infinity.
  void addLineHomogeneous(const Eigen::Vector4d& a, const Eigen::Vector4d& b);
  void addLine(const Vector3d& a, const Vector3d& b) { addLineHomogeneous(toVec4(a), toVec4(b)); }
  void addTriangle(const Vector3d& a, const Vector3d& b, const Vector3d& c);
  // Triangle with per-vertex colors (Gouraud interpolated)
  void addTriangle(const Vector3d& a, const Color4f& ca, const Vector3d& b, const Color4f& cb,
                   const Vector3d& c, const Color4f& cc);
  void addQuad(const Vector3d& a, const Vector3d& b, const Vector3d& c, const Vector3d& d)
  {
    addTriangle(a, b, c);
    addTriangle(a, c, d);
  }
  // Like a single glVertex() inside glBegin(GL_LINE_STRIP): call endStrip() to start a new strip.
  void addStripVertex(const Vector3d& p);
  void endStrip() { strip_open_ = false; }

  [[nodiscard]] bool empty() const { return lines_.empty() && triangles_.empty(); }
  void clear()
  {
    lines_.clear();
    triangles_.clear();
    strip_open_ = false;
  }

  [[nodiscard]] const std::vector<OverlayVertex>& lines() const { return lines_; }
  [[nodiscard]] const std::vector<OverlayVertex>& triangles() const { return triangles_; }

private:
  static Eigen::Vector4d toVec4(const Vector3d& v) { return {v.x(), v.y(), v.z(), 1.0}; }
  OverlayVertex makeVertex(const Eigen::Vector4d& p, const Eigen::Vector4d& line_start) const;

  Eigen::Vector4f color_{0.0f, 0.0f, 0.0f, 1.0f};
  Eigen::Vector3f normal_{0.0f, 0.0f, 1.0f};
  std::vector<OverlayVertex> lines_;
  std::vector<OverlayVertex> triangles_;
  bool strip_open_ = false;
  Eigen::Vector4d strip_last_;
};

class OverlayRenderer
{
public:
  OverlayRenderer() = default;
  OverlayRenderer(const OverlayRenderer&) = delete;
  OverlayRenderer& operator=(const OverlayRenderer&) = delete;

  // Must be called with a current GL context.
  bool initialize();
  // Must be called with a current GL context before the context is destroyed.
  void release();

  struct LineStyle {
    float width = 1.0f;
    bool stipple = false;
  };

  void drawLines(const OverlayBatch& batch, const Eigen::Matrix4d& projection,
                 const Eigen::Matrix4d& modelview, LineStyle style) const;
  void drawTriangles(const OverlayBatch& batch, const Eigen::Matrix4d& projection,
                     const Eigen::Matrix4d& modelview, bool lighting) const;

private:
  // line_width > 0: vertices are line segments expanded to triangles by WideLines.glsl
  void draw(const std::vector<OverlayVertex>& vertices, const Eigen::Matrix4d& projection,
            const Eigen::Matrix4d& modelview, bool lighting, bool stipple, float line_width) const;

  GLuint program_ = 0;
  GLuint vertex_shader_ = 0;
  GLuint fragment_shader_ = 0;
  GLuint vbo_ = 0;

  struct {
    GLint projection = -1;
    GLint modelview = -1;
    GLint lighting = -1;
    GLint stipple = -1;
    GLint viewport = -1;
  } uniforms_;
  struct {
    GLint position = -1;
    GLint color = -1;
    GLint normal = -1;
    GLint line_start = -1;
    GLint other = -1;
    GLint corner = -1;
  } attributes_;
};
