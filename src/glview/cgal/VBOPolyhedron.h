/*
 *  OpenSCAD (www.openscad.org)
 *  Copyright (C) 2009-2011 Clifford Wolf <clifford@clifford.at> and
 *                          Marius Kintel <marius@kintel.net>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  As a special exception, you have permission to link this program
 *  with the CGAL library and distribute executables, as long as you
 *  follow the requirements of the GNU GPL in regard to all of the
 *  software in the executable aside from CGAL.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 *
 */

#pragma once

#include <cstdio>
#include <cassert>
#include <utility>
#include <memory>
#include <cstdlib>
#include <vector>

#include <CGAL/IO/Color.h>

#include "CGAL/OGL_helper.h"
#include "libtess2/Include/tesselator.h"
#include "glview/ColorMap.h"
#include "glview/VertexState.h"
#include "glview/ShaderUtils.h"
#include "glview/system-gl.h"
#include "glview/VBOBuilder.h"
#include "glview/ColorMap.h"
#include "utils/printutils.h"

class VBOPolyhedron : public CGAL::OGL::Polyhedron
{
public:
  enum CGALColorIndex {
    MARKED_VERTEX_COLOR = 0,
    MARKED_EDGE_COLOR,
    MARKED_FACET_COLOR,
    UNMARKED_VERTEX_COLOR,
    UNMARKED_EDGE_COLOR,
    UNMARKED_FACET_COLOR,
    NUM_COLORS
  };

  VBOPolyhedron(const ColorScheme& cs)
  {
    // Set default colors.
    setColor(CGALColorIndex::MARKED_VERTEX_COLOR, {0xb7, 0xe8, 0x5c});
    setColor(CGALColorIndex::UNMARKED_VERTEX_COLOR, {0xff, 0xf6, 0x7c});
    setColor(CGALColorIndex::MARKED_FACET_COLOR,
             ColorMap::getColor(cs, RenderColor::CGAL_FACE_BACK_COLOR));
    setColor(CGALColorIndex::UNMARKED_FACET_COLOR,
             ColorMap::getColor(cs, RenderColor::CGAL_FACE_FRONT_COLOR));
    setColor(CGALColorIndex::MARKED_EDGE_COLOR,
             ColorMap::getColor(cs, RenderColor::CGAL_EDGE_BACK_COLOR));
    setColor(CGALColorIndex::UNMARKED_EDGE_COLOR,
             ColorMap::getColor(cs, RenderColor::CGAL_EDGE_FRONT_COLOR));
  }

  ~VBOPolyhedron() override = default;

  void draw(Vertex_iterator v, VBOBuilder& vbo_builder) const
  {
    PRINTD("draw(Vertex_iterator)");

    CGAL::IO::Color c = getVertexColor(v);
    vbo_builder.createVertex({Vector3d(v->x(), v->y(), v->z())}, {},
                             Color4f(c.red(), c.green(), c.blue()), 0, 0, 1);
  }

  void draw(Edge_iterator e, VBOBuilder& vbo_builder) const
  {
    PRINTD("draw(Edge_iterator)");

    const Double_point p = e->source(), q = e->target();
    const CGAL::IO::Color c = getEdgeColor(e);
    const Color4f color(c.red(), c.green(), c.blue());

    vbo_builder.createVertex({Vector3d(p.x(), p.y(), p.z())}, {}, color, 0, 0, true);
    vbo_builder.createVertex({Vector3d(q.x(), q.y(), q.z())}, {}, color, 0, 1, true);
  }

  // Tessellates a Nef halffacet (outer cycle and holes) into triangles using libtess2.
  void draw(Halffacet_iterator f, VBOBuilder& vbo_builder) const
  {
    PRINTD("draw(Halffacet_iterator)");

    TESSalloc ma{};
    ma.memalloc = [](void *, unsigned int size) { return malloc(size); };
    ma.memfree = [](void *, void *ptr) { free(ptr); };
    ma.extraVertices = 256;  // realloc not provided, allow 256 extra vertices.
    TESStesselator *tess = tessNewTess(&ma);
    if (!tess) return;

    // Keep the original double precision coordinates; libtess2 works in float.
    std::vector<Vector3d> vertices;
    std::vector<TESSreal> contour;
    for (unsigned i = 0; i < f->number_of_facet_cycles(); ++i) {
      contour.clear();
      for (auto cit = f->facet_cycle_begin(i); cit != f->facet_cycle_end(i); ++cit) {
        const GLdouble *v = *cit;
        vertices.emplace_back(v[0], v[1], v[2]);
        contour.insert(contour.end(), {static_cast<TESSreal>(v[0]), static_cast<TESSreal>(v[1]),
                                       static_cast<TESSreal>(v[2])});
      }
      tessAddContour(tess, 3, contour.data(), sizeof(TESSreal) * 3,
                     static_cast<int>(contour.size() / 3));
    }

    // Explicitly provide the Nef halffacet normal: with TESS_WINDING_POSITIVE, omitting this
    // makes libtess estimate the normal from contour vertices, where floating-point noise on
    // collinear split vertices can invert the normal and silently cull the facet (see #5158).
    const TESSreal normal[3] = {static_cast<TESSreal>(f->dx()), static_cast<TESSreal>(f->dy()),
                                static_cast<TESSreal>(f->dz())};
    if (!tessTesselate(tess, TESS_WINDING_POSITIVE, TESS_POLYGONS, 3, 3, normal)) {
      LOG(message_group::Error, "Tessellation of a CGAL facet failed");
      tessDeleteTess(tess);
      return;
    }

    const TESSreal *tess_vertices = tessGetVertices(tess);
    const TESSindex *tess_vertex_indices = tessGetVertexIndices(tess);
    const TESSindex *elements = tessGetElements(tess);
    const int num_triangles = tessGetElementCount(tess);
    if (num_triangles == 0) {
      tessDeleteTess(tess);
      return;
    }

    const size_t last_size = vbo_builder.data()->sizeInBytes();
    size_t elements_offset = 0;
    if (vbo_builder.useElements()) {
      elements_offset = vbo_builder.elements().sizeInBytes();
      // this can vary size if polyset provides triangles
      vbo_builder.addElementsData(std::make_shared<AttributeData<GLuint, 1, GL_UNSIGNED_INT>>());
      vbo_builder.elementsMap().clear();
    }

    const GLdouble *facet_normal = f->normal();
    const CGAL::IO::Color c = getFacetColor(f);
    const Color4f color(c.red(), c.green(), c.blue());
    const auto vertex = [&](TESSindex idx) {
      const TESSindex orig = tess_vertex_indices[idx];
      // Vertices created by libtess2 at intersections have no original index
      if (orig != TESS_UNDEF) return vertices[orig];
      return Vector3d(tess_vertices[idx * 3], tess_vertices[idx * 3 + 1], tess_vertices[idx * 3 + 2]);
    };
    for (int t = 0; t < num_triangles; ++t) {
      for (int j = 0; j < 3; ++j) {
        vbo_builder.createVertex({vertex(elements[t * 3 + j])}, {Vector3d(facet_normal)}, color, 0, 0,
                                 3);
      }
    }
    tessDeleteTess(tess);

    GLenum elements_type = 0;
    if (vbo_builder.useElements()) elements_type = vbo_builder.elementsData()->glType();
    std::shared_ptr<VertexState> vs = vbo_builder.createVertexState(
      GL_TRIANGLES, num_triangles * 3, elements_type, vbo_builder.writeIndex(), elements_offset);
    vbo_builder.states().emplace_back(std::move(vs));
    vbo_builder.addAttributePointers(last_size);
  }

  void create_polyhedron()
  {
    PRINTD("create_polyhedron");

    points_edges_container_ = std::make_unique<VertexStateContainer>();

    VBOBuilder points_edges_builder(std::make_unique<VertexStateFactory>(),
                                    *points_edges_container_.get());

    points_edges_builder.addEdgeData();
    points_edges_builder.writeEdge();
    size_t last_size = 0;
    size_t elements_offset = 0;

    const size_t num_vertices = vertices_.size() + edges_.size() * 2;
    points_edges_builder.allocateBuffers(num_vertices);

    // Points
    Vertex_iterator v;
    if (points_edges_builder.useElements()) {
      elements_offset = points_edges_builder.elementsOffset();
      points_edges_builder.elementsMap().clear();
    }

    std::shared_ptr<VertexState> settings = std::make_shared<VertexState>();
    settings->glBegin().emplace_back([]() { ShaderUtils::setLighting(false); });
    settings->glBegin().emplace_back([]() {
      GL_TRACE0("glPointSize(10.0f)");
      GL_CHECKD(glPointSize(10.0f));
    });
    points_edges_container_->states().emplace_back(std::move(settings));

    for (v = vertices_.begin(); v != vertices_.end(); ++v) draw(v, points_edges_builder);

    GLenum elements_type = 0;
    if (points_edges_builder.useElements())
      elements_type = points_edges_builder.elementsData()->glType();
    std::shared_ptr<VertexState> vs = points_edges_builder.createVertexState(
      GL_POINTS, vertices_.size(), elements_type, points_edges_builder.writeIndex(), elements_offset);
    points_edges_container_->states().emplace_back(std::move(vs));
    points_edges_builder.addAttributePointers(last_size);

    // Edges
    Edge_iterator e;
    last_size = points_edges_builder.verticesOffset();
    elements_offset = 0;
    if (points_edges_builder.useElements()) {
      elements_offset = points_edges_builder.elementsOffset();
      points_edges_builder.elementsMap().clear();
    }

    settings = std::make_shared<VertexState>();
    settings->glBegin().emplace_back([]() { ShaderUtils::setLighting(false); });
    settings->glBegin().emplace_back([]() {
      GL_TRACE0("glLineWidth(5.0f)");
      GL_CHECKD(glLineWidth(5.0f));
    });
    points_edges_container_->states().emplace_back(std::move(settings));

    for (e = edges_.begin(); e != edges_.end(); ++e) draw(e, points_edges_builder);

    elements_type = 0;
    if (points_edges_builder.useElements())
      elements_type = points_edges_builder.elementsData()->glType();
    vs = points_edges_builder.createVertexState(GL_LINES, edges_.size() * 2, elements_type,
                                                points_edges_builder.writeIndex(), elements_offset);
    points_edges_container_->states().emplace_back(std::move(vs));
    points_edges_builder.addAttributePointers(last_size);

    points_edges_builder.createInterleavedVBOs();

    // Halffacets
    halffacets_container_ = std::make_unique<VertexStateContainer>();

    // FIXME: We don't know the size of this VertexArray in advanced, so we have to deal with some
    // fallback mechanism for filling in the data. This complicates code quite a bit
    VBOBuilder halffacets_builder(std::make_unique<VertexStateFactory>(), *halffacets_container_.get());
    halffacets_builder.addSurfaceData();
    halffacets_builder.writeSurface();

    settings = std::make_shared<VertexState>();
    settings->glBegin().emplace_back([]() { ShaderUtils::setLighting(true); });
    settings->glBegin().emplace_back([]() {
      GL_TRACE0("glLineWidth(5.0f)");
      GL_CHECKD(glLineWidth(5.0f));
    });
    halffacets_container_->states().emplace_back(std::move(settings));

    Halffacet_iterator f;
    for (f = halffacets_.begin(); f != halffacets_.end(); ++f) {
      draw(f, halffacets_builder);
    }

    halffacets_builder.createInterleavedVBOs();
  }

  void init() override
  {
    PRINTD("VBO init()");
    create_polyhedron();
    PRINTD("VBO init() end");
  }

  void draw() const override
  {
    PRINTD("VBO draw()");
    PRINTD("VBO draw() end");
  }

  void draw(bool showedges) const override
  {
    PRINTDB("VBO draw(showedges = %d)", showedges);
    // grab current state to restore after
    GLfloat current_point_size, current_line_width;

    GL_CHECKD(glGetFloatv(GL_POINT_SIZE, &current_point_size));
    GL_CHECKD(glGetFloatv(GL_LINE_WIDTH, &current_line_width));

    for (const auto& halffacet : halffacets_container_->states()) {
      if (halffacet) halffacet->draw();
    }

    if (showedges) {
      for (const auto& point_edge : points_edges_container_->states()) {
        if (point_edge) point_edge->draw();
      }
    }

    // restore states
    GL_TRACE("glPointSize(%d)", current_point_size);
    GL_CHECKD(glPointSize(current_point_size));
    GL_TRACE("glLineWidth(%d)", current_line_width);
    GL_CHECKD(glLineWidth(current_line_width));

    PRINTD("VBO draw() end");
  }

  // overrides function in OGL_helper.h
  [[nodiscard]] CGAL::IO::Color getVertexColor(Vertex_iterator v) const override
  {
    PRINTD("getVertexColor");
    CGAL::IO::Color c = v->mark() ? colors[CGALColorIndex::UNMARKED_VERTEX_COLOR]
                                  : colors[CGALColorIndex::MARKED_VERTEX_COLOR];
    return c;
  }

  // overrides function in OGL_helper.h
  [[nodiscard]] CGAL::IO::Color getEdgeColor(Edge_iterator e) const override
  {
    PRINTD("getEdgeColor");
    CGAL::IO::Color c = e->mark() ? colors[CGALColorIndex::UNMARKED_EDGE_COLOR]
                                  : colors[CGALColorIndex::MARKED_EDGE_COLOR];
    return c;
  }

  // overrides function in OGL_helper.h
  [[nodiscard]] CGAL::IO::Color getFacetColor(Halffacet_iterator f) const override
  {
    CGAL::IO::Color c = f->mark() ? colors[CGALColorIndex::UNMARKED_FACET_COLOR]
                                  : colors[CGALColorIndex::MARKED_FACET_COLOR];
    return c;
  }

  void setColor(CGALColorIndex color_index, const Color4f& c)
  {
    // Note: Not setting alpha here as none of our built-in colors currently have an alpha component
    // This _may_ yield unexpected results for user-defined colors with alpha components.
    PRINTDB("setColor %i %f %f %f", color_index % c.r() % c.g() % c.b());
    this->colors[color_index] = CGAL::IO::Color(c.r() * 255, c.g() * 255, c.b() * 255);
  }

protected:
  CGAL::IO::Color colors[CGALColorIndex::NUM_COLORS];
  std::unique_ptr<VertexStateContainer> points_edges_container_;
  std::unique_ptr<VertexStateContainer> halffacets_container_;
};  // Polyhedron
