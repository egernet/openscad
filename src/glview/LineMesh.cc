#include "glview/LineMesh.h"

#include <cstddef>

#include "geometry/Polygon2d.h"
#include "glview/ShaderUtils.h"
#include "glview/system-gl.h"

LineMesh::~LineMesh()
{
  if (vbo_) glDeleteBuffers(1, &vbo_);
}

void LineMesh::add(const Vector3d& p, const Vector3d& other, const Color4f& color, float cx, float cy)
{
  Vertex v{};
  for (int i = 0; i < 3; ++i) {
    v.position[i] = static_cast<float>(p[i]);
    v.other[i] = static_cast<float>(other[i]);
  }
  const auto c = color.toVector4f();
  for (int i = 0; i < 4; ++i) v.color[i] = c[i];
  v.corner[0] = cx;
  v.corner[1] = cy;
  vertices_.push_back(v);
  ++count_;
}

void LineMesh::addLine(const Vector3d& a, const Vector3d& b, const Color4f& color)
{
  // Two triangles; the corner's y component is the side of the segment
  add(a, b, color, 0, -1);
  add(a, b, color, 0, 1);
  add(b, a, color, 0, 1);
  add(a, b, color, 0, -1);
  add(b, a, color, 0, 1);
  add(b, a, color, 0, -1);
}

void LineMesh::addPoint(const Vector3d& p, const Color4f& color)
{
  add(p, p, color, -1, -1);
  add(p, p, color, 1, -1);
  add(p, p, color, 1, 1);
  add(p, p, color, -1, -1);
  add(p, p, color, 1, 1);
  add(p, p, color, -1, 1);
}

void LineMesh::addOutlines(const Polygon2d& polygon, const Color4f& color)
{
  for (const Outline2d& o : polygon.outlines()) {
    const size_t n = o.vertices.size();
    for (size_t i = 0; i < n; ++i) {
      const Vector2d& a = o.vertices[i];
      const Vector2d& b = o.vertices[(i + 1) % n];
      addLine(Vector3d(a[0], a[1], 0.0), Vector3d(b[0], b[1], 0.0), color);
    }
  }
}

void LineMesh::draw() const
{
  if (count_ == 0) return;

  if (!vbo_) {
    GL_CHECKD(glGenBuffers(1, &vbo_));
    GL_CHECKD(glBindBuffer(GL_ARRAY_BUFFER, vbo_));
    GL_CHECKD(glBufferData(GL_ARRAY_BUFFER, vertices_.size() * sizeof(Vertex), vertices_.data(),
                           GL_STATIC_DRAW));
    vertices_.clear();
    vertices_.shrink_to_fit();
  } else {
    GL_CHECKD(glBindBuffer(GL_ARRAY_BUFFER, vbo_));
  }

  const auto enable = [](GLuint location, GLint size, size_t offset) {
    glEnableVertexAttribArray(location);
    // NOLINTNEXTLINE(performance-no-int-to-ptr)
    glVertexAttribPointer(location, size, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void *>(offset));
  };
  enable(ShaderUtils::ATTRIB_POSITION, 3, offsetof(Vertex, position));
  enable(ShaderUtils::ATTRIB_OTHER, 3, offsetof(Vertex, other));
  enable(ShaderUtils::ATTRIB_COLOR, 4, offsetof(Vertex, color));
  enable(ShaderUtils::ATTRIB_CORNER, 2, offsetof(Vertex, corner));

  // The quads have no consistent winding
  const GLboolean cull = glIsEnabled(GL_CULL_FACE);
  if (cull) glDisable(GL_CULL_FACE);

  ShaderUtils::setWideMode(
    kind_ == Kind::LINES ? ShaderUtils::WideMode::LINES : ShaderUtils::WideMode::POINTS, size_);
  GL_CHECKD(glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(count_)));
  ShaderUtils::setWideMode(ShaderUtils::WideMode::NONE);

  if (cull) glEnable(GL_CULL_FACE);
  for (const auto location : {ShaderUtils::ATTRIB_POSITION, ShaderUtils::ATTRIB_OTHER,
                              ShaderUtils::ATTRIB_COLOR, ShaderUtils::ATTRIB_CORNER}) {
    glDisableVertexAttribArray(location);
  }
  GL_CHECKD(glBindBuffer(GL_ARRAY_BUFFER, 0));
}
