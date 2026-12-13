#pragma once

/*
   LineMesh: Lines and round points with a size in pixels, drawn as triangles.

   Core profiles and OpenGL ES don't support glLineWidth() > 1 or fixed-function point sizes,
   so each line segment and point becomes a quad, which WideLines.glsl expands in screen space.
   The program which is current when calling draw() must include WideLines.glsl.
 */

#include <cstddef>
#include <vector>

#include "geometry/linalg.h"
#include "glview/system-gl.h"

class Polygon2d;

class LineMesh
{
public:
  enum class Kind { LINES, POINTS };

  // size: line width or point diameter, in pixels
  LineMesh(Kind kind, float size) : kind_(kind), size_(size) {}
  ~LineMesh();
  LineMesh(const LineMesh&) = delete;
  LineMesh& operator=(const LineMesh&) = delete;

  void addLine(const Vector3d& a, const Vector3d& b, const Color4f& color);
  void addPoint(const Vector3d& p, const Color4f& color);
  // Adds the closed outlines of a polygon in the z = 0 plane
  void addOutlines(const Polygon2d& polygon, const Color4f& color);
  [[nodiscard]] bool empty() const { return count_ == 0; }

  // Draws using the current program. Uploads the vertices to the GPU on first use.
  void draw() const;

private:
  struct Vertex {
    float position[3];
    float other[3];
    float color[4];
    float corner[2];
  };
  void add(const Vector3d& p, const Vector3d& other, const Color4f& color, float cx, float cy);

  Kind kind_;
  float size_;
  size_t count_ = 0;
  mutable std::vector<Vertex> vertices_;
  mutable GLuint vbo_ = 0;
};
