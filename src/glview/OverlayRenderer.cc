#include "glview/OverlayRenderer.h"

#include <cstddef>
#include <utility>
#include <vector>

#include <Eigen/Core>

#include "glview/ShaderUtils.h"
#include "glview/system-gl.h"

void OverlayBatch::addLineHomogeneous(const Eigen::Vector4d& a, const Eigen::Vector4d& b)
{
  lines_.push_back(makeVertex(a, a));
  lines_.push_back(makeVertex(b, a));
}

void OverlayBatch::addTriangle(const Vector3d& a, const Vector3d& b, const Vector3d& c)
{
  for (const auto& p : {a, b, c}) {
    triangles_.push_back(makeVertex(toVec4(p), toVec4(p)));
  }
}

void OverlayBatch::addTriangle(const Vector3d& a, const Color4f& ca, const Vector3d& b,
                               const Color4f& cb, const Vector3d& c, const Color4f& cc)
{
  const auto saved = color_;
  for (const auto& [p, col] : {std::pair{a, ca}, std::pair{b, cb}, std::pair{c, cc}}) {
    color_ = col.toVector4f();
    triangles_.push_back(makeVertex(toVec4(p), toVec4(p)));
  }
  color_ = saved;
}

void OverlayBatch::addStripVertex(const Vector3d& p)
{
  const auto v = toVec4(p);
  if (strip_open_) addLineHomogeneous(strip_last_, v);
  strip_last_ = v;
  strip_open_ = true;
}

OverlayVertex OverlayBatch::makeVertex(const Eigen::Vector4d& p, const Eigen::Vector4d& line_start) const
{
  OverlayVertex v{};
  for (int i = 0; i < 4; ++i) {
    v.position[i] = static_cast<float>(p[i]);
    v.color[i] = color_[i];
    v.line_start[i] = static_cast<float>(line_start[i]);
  }
  for (int i = 0; i < 3; ++i) v.normal[i] = normal_[i];
  return v;
}

bool OverlayRenderer::initialize()
{
  if (program_) return true;

  const auto resource = ShaderUtils::compileShaderProgram(ShaderUtils::loadShaderSource("Overlay.vert"),
                                                          ShaderUtils::loadShaderSource("Overlay.frag"));
  if (!resource.shader_program) return false;
  program_ = resource.shader_program;
  vertex_shader_ = resource.vertex_shader;
  fragment_shader_ = resource.fragment_shader;

  // Some compatibility-profile drivers only draw if generic attribute 0 is enabled,
  // so make sure position is bound there.
  glBindAttribLocation(program_, 0, "position");
  GL_CHECKD(glLinkProgram(program_));

  uniforms_.projection = glGetUniformLocation(program_, "projection");
  uniforms_.modelview = glGetUniformLocation(program_, "modelview");
  uniforms_.lighting = glGetUniformLocation(program_, "lighting");
  uniforms_.stipple = glGetUniformLocation(program_, "stipple");
  uniforms_.viewport = glGetUniformLocation(program_, "viewport");
  attributes_.position = glGetAttribLocation(program_, "position");
  attributes_.color = glGetAttribLocation(program_, "color");
  attributes_.normal = glGetAttribLocation(program_, "normal");
  attributes_.line_start = glGetAttribLocation(program_, "line_start");

  GL_CHECKD(glGenBuffers(1, &vbo_));
  return true;
}

void OverlayRenderer::release()
{
  if (vbo_) glDeleteBuffers(1, &vbo_);
  if (program_) glDeleteProgram(program_);
  if (vertex_shader_) glDeleteShader(vertex_shader_);
  if (fragment_shader_) glDeleteShader(fragment_shader_);
  vbo_ = program_ = vertex_shader_ = fragment_shader_ = 0;
}

void OverlayRenderer::drawLines(const OverlayBatch& batch, const Eigen::Matrix4d& projection,
                                const Eigen::Matrix4d& modelview, LineStyle style) const
{
  if (batch.lines().empty()) return;
  // TODO(modern-gl): Wide lines are not supported in core profiles; expand lines to quads instead.
  glLineWidth(style.width);
  draw(GL_LINES, batch.lines(), projection, modelview, false, style.stipple);
}

void OverlayRenderer::drawTriangles(const OverlayBatch& batch, const Eigen::Matrix4d& projection,
                                    const Eigen::Matrix4d& modelview, bool lighting) const
{
  draw(GL_TRIANGLES, batch.triangles(), projection, modelview, lighting, false);
}

void OverlayRenderer::draw(GLenum mode, const std::vector<OverlayVertex>& vertices,
                           const Eigen::Matrix4d& projection, const Eigen::Matrix4d& modelview,
                           bool lighting, bool stipple) const
{
  if (vertices.empty() || !program_) return;

  GLint viewport[4];
  glGetIntegerv(GL_VIEWPORT, viewport);

  const Eigen::Matrix4f proj = projection.cast<float>();
  const Eigen::Matrix4f mv = modelview.cast<float>();

  GL_CHECKD(glUseProgram(program_));
  glUniformMatrix4fv(uniforms_.projection, 1, GL_FALSE, proj.data());
  glUniformMatrix4fv(uniforms_.modelview, 1, GL_FALSE, mv.data());
  glUniform1i(uniforms_.lighting, lighting ? 1 : 0);
  glUniform1i(uniforms_.stipple, stipple ? 1 : 0);
  glUniform4f(uniforms_.viewport, viewport[0], viewport[1], viewport[2], viewport[3]);

  GL_CHECKD(glBindBuffer(GL_ARRAY_BUFFER, vbo_));
  GL_CHECKD(glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(OverlayVertex), vertices.data(),
                         GL_STREAM_DRAW));

  const auto enable = [](GLint location, GLint size, size_t offset) {
    if (location < 0) return;
    glEnableVertexAttribArray(location);
    glVertexAttribPointer(location, size, GL_FLOAT, GL_FALSE, sizeof(OverlayVertex),
                          reinterpret_cast<const void *>(offset));
  };
  enable(attributes_.position, 4, offsetof(OverlayVertex, position));
  enable(attributes_.color, 4, offsetof(OverlayVertex, color));
  enable(attributes_.normal, 3, offsetof(OverlayVertex, normal));
  enable(attributes_.line_start, 4, offsetof(OverlayVertex, line_start));

  GL_CHECKD(glDrawArrays(mode, 0, static_cast<GLsizei>(vertices.size())));

  for (const GLint location :
       {attributes_.position, attributes_.color, attributes_.normal, attributes_.line_start}) {
    if (location >= 0) glDisableVertexAttribArray(location);
  }
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glUseProgram(0);
}
