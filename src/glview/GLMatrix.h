#pragma once

/*
   CPU-side replacements for the OpenGL fixed-function matrix stack.

   All matrices are column-major (Eigen's default), which matches the memory
   layout OpenGL expects, so matrix.data() can be passed directly to
   glUniformMatrix4fv()/glLoadMatrixd().

   The functions mirror the semantics of their legacy GL/GLU namesakes, so that
   e.g. `glFrustum(...); glRotated(...)` becomes
   `P = frustum(...); M = M * rotate(...)`.
 */

#include <Eigen/Core>
#include <cmath>

#include "utils/degree_trig.h"

namespace GLMatrix {

using Matrix4d = Eigen::Matrix4d;
using Vector3d = Eigen::Vector3d;
using Vector4d = Eigen::Vector4d;

inline Matrix4d identity()
{
  return Matrix4d::Identity();
}

// Equivalent to glFrustum()
inline Matrix4d frustum(double l, double r, double b, double t, double n, double f)
{
  Matrix4d m = Matrix4d::Zero();
  m(0, 0) = 2 * n / (r - l);
  m(1, 1) = 2 * n / (t - b);
  m(0, 2) = (r + l) / (r - l);
  m(1, 2) = (t + b) / (t - b);
  m(2, 2) = -(f + n) / (f - n);
  m(3, 2) = -1;
  m(2, 3) = -2 * f * n / (f - n);
  return m;
}

// Equivalent to gluPerspective()
inline Matrix4d perspective(double fovy, double aspect, double zNear, double zFar)
{
  const double ymax = zNear * tan_degrees(fovy / 2.0);
  const double xmax = ymax * aspect;
  return frustum(-xmax, xmax, -ymax, ymax, zNear, zFar);
}

// Equivalent to glOrtho()
inline Matrix4d ortho(double l, double r, double b, double t, double n, double f)
{
  Matrix4d m = Matrix4d::Identity();
  m(0, 0) = 2 / (r - l);
  m(1, 1) = 2 / (t - b);
  m(2, 2) = -2 / (f - n);
  m(0, 3) = -(r + l) / (r - l);
  m(1, 3) = -(t + b) / (t - b);
  m(2, 3) = -(f + n) / (f - n);
  return m;
}

// Equivalent to glTranslated()
inline Matrix4d translate(double x, double y, double z)
{
  Matrix4d m = Matrix4d::Identity();
  m(0, 3) = x;
  m(1, 3) = y;
  m(2, 3) = z;
  return m;
}

inline Matrix4d translate(const Vector3d& v)
{
  return translate(v.x(), v.y(), v.z());
}

// Equivalent to glScaled()
inline Matrix4d scale(double x, double y, double z)
{
  Matrix4d m = Matrix4d::Identity();
  m(0, 0) = x;
  m(1, 1) = y;
  m(2, 2) = z;
  return m;
}

// Equivalent to glRotated() (angle in degrees)
inline Matrix4d rotate(double angle, double x, double y, double z)
{
  const double len = std::sqrt(x * x + y * y + z * z);
  if (len == 0) return Matrix4d::Identity();
  x /= len;
  y /= len;
  z /= len;
  const double c = cos_degrees(angle);
  const double s = sin_degrees(angle);
  const double ic = 1 - c;
  Matrix4d m = Matrix4d::Identity();
  m(0, 0) = x * x * ic + c;
  m(0, 1) = x * y * ic - z * s;
  m(0, 2) = x * z * ic + y * s;
  m(1, 0) = y * x * ic + z * s;
  m(1, 1) = y * y * ic + c;
  m(1, 2) = y * z * ic - x * s;
  m(2, 0) = x * z * ic - y * s;
  m(2, 1) = y * z * ic + x * s;
  m(2, 2) = z * z * ic + c;
  return m;
}

// Rotation by Euler angles (degrees), applied like
// glRotated(x,1,0,0); glRotated(y,0,1,0); glRotated(z,0,0,1);
inline Matrix4d rotateXYZ(const Vector3d& angles)
{
  return rotate(angles.x(), 1, 0, 0) * rotate(angles.y(), 0, 1, 0) * rotate(angles.z(), 0, 0, 1);
}

// Equivalent to gluLookAt()
inline Matrix4d lookAt(const Vector3d& eye, const Vector3d& center, const Vector3d& up)
{
  const Vector3d f = (center - eye).normalized();
  const Vector3d s = f.cross(up).normalized();
  const Vector3d u = s.cross(f);
  Matrix4d m = Matrix4d::Identity();
  m.block<1, 3>(0, 0) = s.transpose();
  m.block<1, 3>(1, 0) = u.transpose();
  m.block<1, 3>(2, 0) = -f.transpose();
  return m * translate(-eye);
}

// Equivalent to gluProject(). Returns false if the point projects to infinity.
inline bool project(const Vector3d& obj, const Matrix4d& modelview, const Matrix4d& projection,
                    const int viewport[4], Vector3d& win)
{
  Vector4d v = projection * (modelview * Vector4d(obj.x(), obj.y(), obj.z(), 1.0));
  if (v.w() == 0.0) return false;
  v /= v.w();
  win.x() = viewport[0] + (1.0 + v.x()) * viewport[2] / 2.0;
  win.y() = viewport[1] + (1.0 + v.y()) * viewport[3] / 2.0;
  win.z() = (1.0 + v.z()) / 2.0;
  return true;
}

// Equivalent to gluUnProject(). Returns false if the matrix is not invertible.
inline bool unProject(const Vector3d& win, const Matrix4d& modelview, const Matrix4d& projection,
                      const int viewport[4], Vector3d& obj)
{
  const Matrix4d inv = (projection * modelview).inverse();
  if (!inv.allFinite()) return false;
  Vector4d v((win.x() - viewport[0]) * 2.0 / viewport[2] - 1.0,
             (win.y() - viewport[1]) * 2.0 / viewport[3] - 1.0, 2.0 * win.z() - 1.0, 1.0);
  v = inv * v;
  if (v.w() == 0.0) return false;
  obj = v.head<3>() / v.w();
  return true;
}

}  // namespace GLMatrix
