// Copyright 2011-2021 the Polygon Mesh Processing Library developers.
// SPDX-License-Identifier: MIT

#include "pmp/io/io_flags.h"
#include "surface_mesh_test.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>

#include <pmp/algorithms/normals.h>
#include <pmp/io/io.h>

using namespace pmp;

class IOTest : public SurfaceMeshTest
{
};

TEST_F(IOTest, obj_io)
{
    add_triangle();
    vertex_normals(mesh);
    mesh.add_halfedge_property<TexCoord>("h:tex", TexCoord(0, 0));
    auto filename = "test.obj";
    write(mesh, filename);
    mesh.clear();
    EXPECT_TRUE(mesh.is_empty());
    read(mesh, filename);
    EXPECT_EQ(mesh.n_vertices(), size_t(3));
    EXPECT_EQ(mesh.n_faces(), size_t(1));
    std::remove(filename);
}

TEST_F(IOTest, off_io)
{
    add_triangle();
    vertex_normals(mesh);
    mesh.add_vertex_property<TexCoord>("v:texcoord", TexCoord(0, 0));
    mesh.add_vertex_property<Color>("v:color", Color(0, 0, 0));

    IOFlags flags;
    flags.use_binary = false;
    flags.use_vertex_normals = true;
    flags.use_vertex_colors = true;
    flags.use_vertex_texcoords = true;

    auto filename = "test.off";
    write(mesh, filename, flags);
    mesh.clear();
    EXPECT_TRUE(mesh.is_empty());
    read(mesh, filename);
    EXPECT_EQ(mesh.n_vertices(), size_t(3));
    EXPECT_EQ(mesh.n_faces(), size_t(1));
    std::remove(filename);
}

TEST_F(IOTest, ply_io)
{
    add_triangle();
    auto filename = "test.ply";
    write(mesh, filename);

    std::ifstream in(filename);
    std::string header;
    std::getline(in, header);
    EXPECT_EQ(header, "ply");
    std::getline(in, header);
    EXPECT_EQ(header, "format ascii 1.0");

    mesh.clear();
    read(mesh, filename);
    EXPECT_EQ(mesh.n_vertices(), size_t(3));
    EXPECT_EQ(mesh.n_faces(), size_t(1));
    std::remove(filename);
}

TEST_F(IOTest, ply_io_crlf)
{
    const char* filename = "test_crlf.ply";
    std::ofstream out(filename, std::ios::binary);
    out << "ply\r\n"
           "format ascii 1.0\r\n"
           "comment generated with CRLF line endings\r\n"
           "element vertex 3\r\n"
           "property float x\r\n"
           "property float y\r\n"
           "property float z\r\n"
           "element face 1\r\n"
           "property list uchar int vertex_indices\r\n"
           "end_header\r\n"
           "0 0 0\r\n"
           "1 0 0\r\n"
           "0 1 0\r\n"
           "3 0 1 2\r\n";
    out.close();

    read(mesh, filename);
    EXPECT_EQ(mesh.n_vertices(), size_t(3));
    EXPECT_EQ(mesh.n_faces(), size_t(1));
    std::remove(filename);
}

TEST_F(IOTest, ply_io_ascii_leading_plus)
{
    const char* filename = "leading_plus.ply";
    std::ofstream out(filename);
    out << "ply\n"
           "format ascii 1.0\n"
           "element vertex 3\n"
           "property float x\n"
           "property float y\n"
           "property float z\n"
           "element face 1\n"
           "property list uchar int vertex_indices\n"
           "end_header\n"
           "0 0 0\n"
           "+1 0 0\n"
           "0 1 0\n"
           "3 0 1 2\n";
    out.close();

    read(mesh, filename);
    EXPECT_EQ(mesh.n_vertices(), size_t(3));
    auto points = mesh.get_vertex_property<Point>("v:point");
    ASSERT_TRUE(points);
    EXPECT_DOUBLE_EQ(points[Vertex(1)][0], 1.0);
    std::remove(filename);
}

TEST_F(IOTest, ply_io_binary_write)
{
    add_triangle();
    IOFlags flags;
    flags.use_binary = true;
    const char* filename = "binary_write.ply";

    write(mesh, filename, flags);

    std::ifstream in(filename, std::ios::binary);
    std::string header;
    std::getline(in, header);
    EXPECT_EQ(header, "ply");
    std::getline(in, header);
    EXPECT_EQ(header, "format binary_little_endian 1.0");
    in.close();

    mesh.clear();
    read(mesh, filename);
    EXPECT_EQ(mesh.n_vertices(), size_t(3));
    EXPECT_EQ(mesh.n_faces(), size_t(1));
    auto points = mesh.get_vertex_property<Point>("v:point");
    EXPECT_DOUBLE_EQ(points[Vertex(1)][0], 1.0);
    EXPECT_DOUBLE_EQ(points[Vertex(2)][1], 1.0);
    std::remove(filename);
}

TEST_F(IOTest, ply_io_vertex_attributes)
{
    add_triangle();
    auto normals = mesh.add_vertex_property<Normal>("v:normal");
    auto colors = mesh.add_vertex_property<Color>("v:color");

    normals[Vertex(0)] = Normal(0, 0, 1);
    normals[Vertex(1)] = Normal(0, 1, 0);
    normals[Vertex(2)] = Normal(1, 0, 0);
    colors[Vertex(0)] = Color(1, 0, 0);
    colors[Vertex(1)] = Color(0, 0.5, 0);
    colors[Vertex(2)] = Color(0, 0, 1);

    for (const bool use_binary : {false, true})
    {
        IOFlags flags;
        flags.use_binary = use_binary;
        flags.use_vertex_normals = true;
        flags.use_vertex_colors = true;
        const char* filename = use_binary ? "ply_attributes_binary.ply"
                                          : "ply_attributes_ascii.ply";

        write(mesh, filename, flags);

        std::ifstream in(filename, std::ios::binary);
        std::string header;
        std::getline(in, header);
        EXPECT_EQ(header, "ply");
        std::getline(in, header);
        EXPECT_EQ(header, use_binary ? "format binary_little_endian 1.0"
                                     : "format ascii 1.0");
        bool has_nx = false;
        bool has_ny = false;
        bool has_nz = false;
        bool has_red = false;
        bool has_green = false;
        bool has_blue = false;
        while (std::getline(in, header) && header != "end_header")
        {
            has_nx |= header == "property double nx";
            has_ny |= header == "property double ny";
            has_nz |= header == "property double nz";
            has_red |= header == "property uchar red";
            has_green |= header == "property uchar green";
            has_blue |= header == "property uchar blue";
        }
        EXPECT_TRUE(has_nx && has_ny && has_nz);
        EXPECT_TRUE(has_red && has_green && has_blue);
        in.close();

        SurfaceMesh read_mesh;
        read(read_mesh, filename);
        auto read_normals = read_mesh.get_vertex_property<Normal>("v:normal");
        auto read_colors = read_mesh.get_vertex_property<Color>("v:color");
        ASSERT_TRUE(read_normals);
        ASSERT_TRUE(read_colors);
        EXPECT_EQ(read_mesh.n_vertices(), size_t(3));
        EXPECT_NEAR(read_normals[Vertex(0)][2], 1.0, 1e-6);
        EXPECT_NEAR(read_normals[Vertex(1)][1], 1.0, 1e-6);
        EXPECT_NEAR(read_normals[Vertex(2)][0], 1.0, 1e-6);
        EXPECT_NEAR(read_colors[Vertex(0)][0], 1.0, 1e-6);
        EXPECT_NEAR(read_colors[Vertex(1)][1], 128.0 / 255.0, 1e-6);
        EXPECT_NEAR(read_colors[Vertex(2)][2], 1.0, 1e-6);
        std::remove(filename);
    }
}

TEST_F(IOTest, ply_io_binary)
{
    auto write_file = [](const char* filename, bool little_endian) {
        std::ofstream out(filename, std::ios::binary);
        out << "ply\nformat "
            << (little_endian ? "binary_little_endian" : "binary_big_endian")
            << " 1.0\n"
               "element vertex 3\n"
               "property float x\n"
               "property float y\n"
               "property float z\n"
               "element face 1\n"
               "property list uchar int vertex_indices\n"
               "end_header\n";

        auto write_value = [&out, little_endian](auto value) {
            std::array<char, sizeof(value)> bytes;
            std::memcpy(bytes.data(), &value, sizeof(value));
            if (little_endian != (std::endian::native == std::endian::little))
                std::reverse(bytes.begin(), bytes.end());
            out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        };

        for (const auto& point :
             {std::array<float, 3>{0, 0, 0}, {1, 0, 0}, {0, 1, 0}})
        {
            for (float coordinate : point)
                write_value(coordinate);
        }

        write_value(uint8_t{3});
        write_value(int32_t{0});
        write_value(int32_t{1});
        write_value(int32_t{2});
    };

    for (const bool little_endian : {true, false})
    {
        const char* filename =
            little_endian ? "binary_little.ply" : "binary_big.ply";
        write_file(filename, little_endian);

        read(mesh, filename);
        EXPECT_EQ(mesh.n_vertices(), size_t(3));
        EXPECT_EQ(mesh.n_faces(), size_t(1));
        auto points = mesh.get_vertex_property<Point>("v:point");
        EXPECT_DOUBLE_EQ(points[Vertex(1)][0], 1.0);
        EXPECT_DOUBLE_EQ(points[Vertex(2)][1], 1.0);

        std::remove(filename);
        mesh.clear();
    }
}

#ifndef PMP_SCALAR_TYPE_64
TEST_F(IOTest, off_io_binary)
{
    add_triangle();

    IOFlags flags;
    flags.use_binary = true;

    auto filename = "binary.off";
    write(mesh, filename, flags);
    mesh.clear();
    EXPECT_TRUE(mesh.is_empty());
    read(mesh, filename);
    EXPECT_EQ(mesh.n_vertices(), size_t(3));
    EXPECT_EQ(mesh.n_faces(), size_t(1));
    std::remove(filename);
}
#endif

TEST_F(IOTest, pmp_io)
{
    add_triangle();
    auto filename = "test.pmp";
    write(mesh, filename);
    mesh.clear();
    EXPECT_TRUE(mesh.is_empty());
    read(mesh, filename);
    EXPECT_EQ(mesh.n_vertices(), size_t(3));
    EXPECT_EQ(mesh.n_faces(), size_t(1));
    std::remove(filename);

    // check malformed file names
    EXPECT_THROW(write(mesh, "testpolyly"), IOException);
}

TEST_F(IOTest, read_stl_ascii)
{
    read(mesh, "data/stl/icosahedron_ascii.stl");
    EXPECT_EQ(mesh.n_vertices(), size_t(12));
    EXPECT_EQ(mesh.n_faces(), size_t(20));
    EXPECT_EQ(mesh.n_edges(), size_t(30));
}
TEST_F(IOTest, read_stl_binary)
{
    read(mesh, "data/stl/icosahedron_binary.stl");
    EXPECT_EQ(mesh.n_vertices(), size_t(12));
    EXPECT_EQ(mesh.n_faces(), size_t(20));
    EXPECT_EQ(mesh.n_edges(), size_t(30));
}

TEST_F(IOTest, write_stl_binary)
{
    add_triangle();
    face_normals(mesh);
    IOFlags flags;
    flags.use_binary = true;
    auto filename = "binary.stl";
    write(mesh, filename, flags);

    // inject solid keyword to test for robustness
    auto fp = fopen(filename, "r+b");
    std::string key{"solid"};
    fwrite(key.c_str(), 1, key.size(), fp);
    fclose(fp);

    read(mesh, filename);
    EXPECT_EQ(mesh.n_vertices(), size_t(3));
    EXPECT_EQ(mesh.n_faces(), size_t(1));
    std::remove(filename);
}

TEST_F(IOTest, write_stl_no_normals)
{
    // try to write without normals being present
    add_triangle();
    ASSERT_THROW(write(mesh, "test.stl"), InvalidInputException);
}

TEST_F(IOTest, write_stl_with_normals)
{
    // the same with normals computed
    add_triangle();
    face_normals(mesh);
    EXPECT_NO_THROW(write(mesh, "test.stl"));
    std::remove("test.stl");
}

TEST_F(IOTest, write_stl_no_triangles)
{
    // try to write non-triangle mesh
    add_quad();
    ASSERT_THROW(write(mesh, "test.stl"), InvalidInputException);
}
