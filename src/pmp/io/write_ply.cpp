// Copyright 2026 the Polygon Mesh Processing Library developers.
// SPDX-License-Identifier: MIT

#include "pmp/io/write_ply.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>

#include "pmp/exceptions.h"

namespace pmp {
namespace {

uint8_t color_to_byte(double channel)
{
    const auto normalized = std::clamp(channel, 0.0, 1.0);
    return static_cast<uint8_t>(std::lround(normalized * 255.0));
}

template <typename T>
void write_binary_value(std::ofstream& out, T value)
{
    std::array<char, sizeof(T)> bytes;
    std::memcpy(bytes.data(), &value, sizeof(T));
    if (std::endian::native == std::endian::big)
        std::reverse(bytes.begin(), bytes.end());
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

} // namespace

void write_ply(const SurfaceMesh& mesh, const std::filesystem::path& file,
               const IOFlags& flags)
{
    const auto max_index = std::numeric_limits<uint32_t>::max();
    if (mesh.n_vertices() > max_index)
        throw InvalidInputException(
            "Mesh too large to be written with 32-bit indices.");

    for (auto f : mesh.faces())
    {
        if (mesh.valence(f) > std::numeric_limits<uint8_t>::max())
            throw InvalidInputException(
                "PLY faces cannot have more than 255 vertices.");
    }

    auto normals = mesh.get_vertex_property<Normal>("v:normal");
    auto colors = mesh.get_vertex_property<Color>("v:color");
    const bool write_normals = normals && flags.use_vertex_normals;
    const bool write_colors = colors && flags.use_vertex_colors;

    if (flags.use_binary)
    {
        std::ofstream out(file, std::ios::binary);
        if (!out)
            throw IOException("Failed to open file: " + file.string());

        out << "ply\n";
        out << "format binary_little_endian 1.0\n";
        out << "element vertex " << mesh.n_vertices() << "\n";
        out << "property double x\n";
        out << "property double y\n";
        out << "property double z\n";
        if (write_normals)
        {
            out << "property double nx\n";
            out << "property double ny\n";
            out << "property double nz\n";
        }
        if (write_colors)
        {
            out << "property uchar red\n";
            out << "property uchar green\n";
            out << "property uchar blue\n";
        }
        out << "element face " << mesh.n_faces() << "\n";
        out << "property list uchar uint vertex_indices\n";
        out << "end_header\n";

        auto points = mesh.get_vertex_property<Point>("v:point");
        for (auto v : mesh.vertices())
        {
            const Point& p = points[v];
            write_binary_value(out, static_cast<double>(p[0]));
            write_binary_value(out, static_cast<double>(p[1]));
            write_binary_value(out, static_cast<double>(p[2]));

            if (write_normals)
            {
                const Normal& n = normals[v];
                write_binary_value(out, static_cast<double>(n[0]));
                write_binary_value(out, static_cast<double>(n[1]));
                write_binary_value(out, static_cast<double>(n[2]));
            }

            if (write_colors)
            {
                const Color& c = colors[v];
                write_binary_value(out, color_to_byte(c[0]));
                write_binary_value(out, color_to_byte(c[1]));
                write_binary_value(out, color_to_byte(c[2]));
            }
        }

        for (auto f : mesh.faces())
        {
            write_binary_value(out, static_cast<uint8_t>(mesh.valence(f)));
            for (auto v : mesh.vertices(f))
                write_binary_value(out, static_cast<uint32_t>(v.idx()));
        }

        out.close();
        if (!out)
            throw IOException("Failed to write PLY file: " + file.string());
        return;
    }

    FILE* out = fopen(file.string().c_str(), "w");
    if (!out)
        throw IOException("Failed to open file: " + file.string());

    fprintf(out, "ply\n");
    fprintf(out, "format ascii 1.0\n");
    fprintf(out, "element vertex %zu\n", mesh.n_vertices());
    fprintf(out, "property double x\n");
    fprintf(out, "property double y\n");
    fprintf(out, "property double z\n");
    if (write_normals)
    {
        fprintf(out, "property double nx\n");
        fprintf(out, "property double ny\n");
        fprintf(out, "property double nz\n");
    }
    if (write_colors)
    {
        fprintf(out, "property uchar red\n");
        fprintf(out, "property uchar green\n");
        fprintf(out, "property uchar blue\n");
    }
    fprintf(out, "element face %zu\n", mesh.n_faces());
    fprintf(out, "property list uchar uint vertex_indices\n");
    fprintf(out, "end_header\n");

    auto points = mesh.get_vertex_property<Point>("v:point");
    for (auto v : mesh.vertices())
    {
        const Point& p = points[v];
        fprintf(out, "%.17g %.17g %.17g", p[0], p[1], p[2]);

        if (write_normals)
        {
            const Normal& n = normals[v];
            fprintf(out, " %.17g %.17g %.17g", n[0], n[1], n[2]);
        }

        if (write_colors)
        {
            const Color& c = colors[v];
            fprintf(out, " %u %u %u",
                    static_cast<unsigned>(color_to_byte(c[0])),
                    static_cast<unsigned>(color_to_byte(c[1])),
                    static_cast<unsigned>(color_to_byte(c[2])));
        }
        fprintf(out, "\n");
    }

    for (auto f : mesh.faces())
    {
        fprintf(out, "%zu", mesh.valence(f));
        for (auto v : mesh.vertices(f))
            fprintf(out, " %u", static_cast<uint32_t>(v.idx()));
        fprintf(out, "\n");
    }

    const bool write_error = ferror(out) != 0;
    const bool close_error = fclose(out) != 0;
    if (write_error || close_error)
        throw IOException("Failed to write PLY file: " + file.string());
}

} // namespace pmp
