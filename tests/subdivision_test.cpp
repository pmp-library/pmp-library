// Copyright 2017-2022 the Polygon Mesh Processing Library developers.
// SPDX-License-Identifier: MIT

#include "gtest/gtest.h"

#include "pmp/algorithms/subdivision.h"
#include "pmp/algorithms/features.h"
#include "pmp/algorithms/shapes.h"
#include "pmp/algorithms/triangulation.h"
#include "helpers.h"

using namespace pmp;

TEST(SubdivisionTest, loop_subdivision)
{
    auto mesh = icosahedron();
    loop_subdivision(mesh);
    EXPECT_EQ(mesh.n_faces(), size_t(80));
}

TEST(SubdivisionTest, loop_with_features)
{
    auto mesh = icosahedron();
    detect_features(mesh, 25);
    loop_subdivision(mesh);
    EXPECT_EQ(mesh.n_faces(), size_t(80));
}

TEST(SubdivisionTest, loop_with_boundary)
{
    auto mesh = vertex_onering();
    loop_subdivision(mesh);
    EXPECT_EQ(mesh.n_faces(), size_t(24));
}

TEST(SubdivisionTest, catmull_clark_subdivision)
{
    auto mesh = hexahedron();
    catmull_clark_subdivision(mesh);
    EXPECT_EQ(mesh.n_faces(), size_t(24));
}

TEST(SubdivisionTest, catmull_clark_with_features)
{
    auto mesh = hexahedron();
    detect_features(mesh, 25);
    catmull_clark_subdivision(mesh);
    EXPECT_EQ(mesh.n_faces(), size_t(24));
}

TEST(SubdivisionTest, catmull_clark_with_boundary)
{
    auto mesh = plane(1);
    catmull_clark_subdivision(mesh);
    EXPECT_EQ(mesh.n_faces(), size_t(4));
}

TEST(SubdivisionTest, quad_tri_on_quads)
{
    auto mesh = hexahedron();
    quad_tri_subdivision(mesh);
    EXPECT_EQ(mesh.n_faces(), size_t(24));
}

TEST(SubdivisionTest, quad_tri_on_triangles)
{
    auto mesh = tetrahedron();
    quad_tri_subdivision(mesh);
    EXPECT_EQ(mesh.n_faces(), size_t(16));
}

TEST(SubdivisionTest, quad_tri_on_mixed)
{
    auto mesh = cone(4); // pyramid
    quad_tri_subdivision(mesh);
    EXPECT_EQ(mesh.n_faces(), size_t(20));
}

// on pure triangle meshes quad/tri subdivision reproduces Loop subdivision
TEST(SubdivisionTest, quad_tri_equals_loop_on_triangles)
{
    auto mesh = icosahedron();
    auto loop = mesh;
    quad_tri_subdivision(mesh);
    loop_subdivision(loop);
    ASSERT_EQ(mesh.n_vertices(), loop.n_vertices());
    for (auto v : mesh.vertices())
        EXPECT_LT(norm(mesh.position(v) - loop.position(v)), 1e-5);
}

// on open triangle meshes, also at corners covered by a single triangle,
// where an interior edge connects two boundary vertices after splitting
TEST(SubdivisionTest, quad_tri_equals_loop_with_boundary)
{
    auto mesh = plane(2);
    triangulate(mesh);
    auto loop = mesh;
    quad_tri_subdivision(mesh);
    loop_subdivision(loop);
    ASSERT_EQ(mesh.n_vertices(), loop.n_vertices());
    for (auto v : mesh.vertices())
        EXPECT_LT(norm(mesh.position(v) - loop.position(v)), 1e-5);
}

// on pure quad meshes quad/tri subdivision reproduces Catmull-Clark
TEST(SubdivisionTest, quad_tri_equals_catmull_clark_on_quads)
{
    auto mesh = hexahedron();
    auto cc = mesh;
    quad_tri_subdivision(mesh);
    catmull_clark_subdivision(cc);
    ASSERT_EQ(mesh.n_vertices(), cc.n_vertices());
    for (auto v : mesh.vertices())
        EXPECT_LT(norm(mesh.position(v) - cc.position(v)), 1e-5);
}

// isolated vertices are kept fixed
TEST(SubdivisionTest, quad_tri_with_isolated_vertex)
{
    auto mesh = icosahedron();
    const Point p(5, 5, 5);
    auto v = mesh.add_vertex(p);
    quad_tri_subdivision(mesh);
    EXPECT_EQ(mesh.position(v), p);
}
