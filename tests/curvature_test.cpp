// Copyright 2017-2019 the Polygon Mesh Processing Library developers.
// SPDX-License-Identifier: MIT

#include "gtest/gtest.h"

#include "pmp/algorithms/curvature.h"
#include "pmp/algorithms/shapes.h"

using namespace pmp;

class CurvatureTest : public ::testing::Test
{
public:
    CurvatureTest() { mesh = icosphere(5); }

    SurfaceMesh mesh;
};

TEST_F(CurvatureTest, curvature)
{
    Scalar kmin = std::numeric_limits<Scalar>::max();
    Scalar kmax = -std::numeric_limits<Scalar>::max();
    Scalar mmin = std::numeric_limits<Scalar>::max();
    Scalar mmax = -std::numeric_limits<Scalar>::max();
    Scalar gmin = std::numeric_limits<Scalar>::max();
    Scalar gmax = -std::numeric_limits<Scalar>::max();

    curvature(mesh, Curvature::Min, 1);
    auto vcurv = mesh.vertex_property<Scalar>("v:curv");
    for (auto v : mesh.vertices())
        kmin = std::min(kmin, vcurv[v]);

    curvature(mesh, Curvature::Max, 1);
    for (auto v : mesh.vertices())
        kmax = std::max(kmax, vcurv[v]);

    curvature(mesh, Curvature::Mean, 1);
    for (auto v : mesh.vertices())
    {
        mmin = std::min(mmin, vcurv[v]);
        mmax = std::max(mmax, vcurv[v]);
    }

    curvature(mesh, Curvature::Gauss, 1);
    for (auto v : mesh.vertices())
    {
        gmin = std::min(gmin, vcurv[v]);
        gmax = std::max(gmax, vcurv[v]);
    }

    EXPECT_NEAR(kmin, 1.0, 0.02);
    EXPECT_NEAR(kmax, 1.0, 0.02);
    EXPECT_NEAR(mmin, 1.0, 0.02);
    EXPECT_NEAR(mmax, 1.0, 0.02);
    EXPECT_NEAR(gmin, 1.0, 0.02);
    EXPECT_NEAR(gmax, 1.0, 0.02);
}

TEST_F(CurvatureTest, curvature_to_texture_coordinates)
{
    curvature(mesh, Curvature::Mean, 1);
    curvature_to_texture_coordinates(mesh);
    auto tex = mesh.vertex_property<TexCoord>("v:tex");
    EXPECT_TRUE(tex);
}

// paraboloid z = s * (x^2 + y^2) / 2 over [-1,1]^2, normals pointing upwards.
// at the apex: k1 = k2 = -s, i.e., positive curvature for the downward cap
// (s = -1), which is convex w.r.t. its normal, like a sphere.
static SurfaceMesh paraboloid(Scalar s)
{
    auto mesh = plane(20);
    for (auto v : mesh.vertices())
    {
        auto& p = mesh.position(v);
        p[0] = 2 * p[0] - 1;
        p[1] = 2 * p[1] - 1;
        p[2] = s * (p[0] * p[0] + p[1] * p[1]) / 2;
    }
    return mesh;
}

static Scalar apex_curvature(SurfaceMesh& mesh, Curvature c, bool tensor)
{
    curvature(mesh, c, 0, tensor);
    const Vertex apex(10 + 10 * 21);
    EXPECT_NEAR(norm(mesh.position(apex)), 0.0, 1e-6);
    return mesh.vertex_property<Scalar>("v:curv")[apex];
}

TEST_F(CurvatureTest, signed_curvature)
{
    for (bool tensor : {false, true})
    {
        for (Scalar s : {Scalar(1), Scalar(-1)})
        {
            mesh = paraboloid(s);
            EXPECT_NEAR(apex_curvature(mesh, Curvature::Mean, tensor), -s,
                        0.05);
            EXPECT_NEAR(apex_curvature(mesh, Curvature::Min, tensor), -s, 0.05);
            EXPECT_NEAR(apex_curvature(mesh, Curvature::Max, tensor), -s, 0.05);
            EXPECT_NEAR(apex_curvature(mesh, Curvature::Gauss, tensor), 1,
                        0.05);
        }
    }
}

TEST_F(CurvatureTest, texture_coordinates_constant_curvature)
{
    // a plane has zero curvature everywhere
    mesh = plane(4);
    curvature(mesh, Curvature::Mean);
    curvature_to_texture_coordinates(mesh);
    auto tex = mesh.vertex_property<TexCoord>("v:tex");
    for (auto v : mesh.vertices())
    {
        EXPECT_TRUE(std::isfinite(tex[v][0]));
        EXPECT_GE(tex[v][0], 0.0);
        EXPECT_LE(tex[v][0], 1.0);
    }
}
