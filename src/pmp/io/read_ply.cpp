// Copyright 2026 the Polygon Mesh Processing Library developers.
// SPDX-License-Identifier: MIT

#include <pmp/surface_mesh.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <cstdint>
#include <cstdlib>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <vector>

namespace pmp {
namespace {

enum class Encoding
{
    Ascii,
    BinaryLittleEndian,
    BinaryBigEndian
};

struct Property
{
    std::string type;
    std::string name;
    bool is_list = false;
    std::string count_type;
};

struct Element
{
    std::string name;
    size_t count = 0;
    std::vector<Property> properties;
};

bool is_integer_type(const std::string& type)
{
    return type == "char" || type == "int8" || type == "uchar" ||
           type == "uint8" || type == "short" || type == "int16" ||
           type == "ushort" || type == "uint16" || type == "int" ||
           type == "int32" || type == "uint" || type == "uint32";
}

bool is_scalar_type(const std::string& type)
{
    return is_integer_type(type) || type == "float" || type == "float32" ||
           type == "double" || type == "float64";
}

bool parse_real(const std::string& token, double& value)
{
#ifdef __EMSCRIPTEN__
    std::istringstream input(token);
    input.imbue(std::locale::classic());
    input >> std::noskipws >> value;
    return !input.fail() && input.eof();
#else
    const char* first = token.data();
    const char* last = first + token.size();
    if (first != last && *first == '+')
    {
        ++first;
        if (first == last || *first == '+' || *first == '-')
            return false;
    }

    const auto [end, error] =
        std::from_chars(first, last, value, std::chars_format::general);

    return error == std::errc{} && end == last;
#endif
}

bool parse_integer(const std::string& token, int64_t& value)
{
    try
    {
        size_t pos = 0;
        value = std::stoll(token, &pos);
        return pos == token.size();
    }
    catch (...)
    {
        return false;
    }
}

template <typename T>
bool read_binary_value(std::istream& in, bool little_endian, T& value)
{
    std::array<unsigned char, sizeof(T)> bytes{};
    if (!in.read(reinterpret_cast<char*>(bytes.data()),
                 static_cast<std::streamsize>(bytes.size())))
        return false;

    if (little_endian != (std::endian::native == std::endian::little))
        std::reverse(bytes.begin(), bytes.end());

    std::memcpy(&value, bytes.data(), sizeof(T));
    return true;
}

bool read_integer(std::istream& in, const std::string& type, Encoding encoding,
                  int64_t& value)
{
    if (encoding == Encoding::Ascii)
    {
        std::string token;
        if (!(in >> token) || !parse_integer(token, value))
            return false;
        return is_integer_type(type);
    }

    const bool little_endian = encoding == Encoding::BinaryLittleEndian;
    if (type == "char" || type == "int8")
    {
        int8_t n;
        if (!read_binary_value(in, little_endian, n))
            return false;
        value = n;
    }
    else if (type == "uchar" || type == "uint8")
    {
        uint8_t n;
        if (!read_binary_value(in, little_endian, n))
            return false;
        value = n;
    }
    else if (type == "short" || type == "int16")
    {
        int16_t n;
        if (!read_binary_value(in, little_endian, n))
            return false;
        value = n;
    }
    else if (type == "ushort" || type == "uint16")
    {
        uint16_t n;
        if (!read_binary_value(in, little_endian, n))
            return false;
        value = n;
    }
    else if (type == "int" || type == "int32")
    {
        int32_t n;
        if (!read_binary_value(in, little_endian, n))
            return false;
        value = n;
    }
    else if (type == "uint" || type == "uint32")
    {
        uint32_t n;
        if (!read_binary_value(in, little_endian, n))
            return false;
        value = n;
    }
    else
        return false;

    return true;
}

bool read_scalar(std::istream& in, const std::string& type, Encoding encoding,
                 double& value)
{
    if (!is_scalar_type(type))
        return false;

    if (is_integer_type(type))
    {
        int64_t n;
        if (!read_integer(in, type, encoding, n))
            return false;
        value = static_cast<double>(n);
        return true;
    }

    if (encoding == Encoding::Ascii)
    {
        std::string token;
        return (in >> token) && parse_real(token, value);
    }

    const bool little_endian = encoding == Encoding::BinaryLittleEndian;
    if (type == "float" || type == "float32")
    {
        float n;
        if (!read_binary_value(in, little_endian, n))
            return false;
        value = n;
    }
    else
    {
        double n;
        if (!read_binary_value(in, little_endian, n))
            return false;
        value = n;
    }

    return true;
}

bool read_index(std::istream& in, const std::string& type, Encoding encoding,
                size_t& index)
{
    int64_t n;
    if (!read_integer(in, type, encoding, n) || n < 0 ||
        static_cast<uint64_t>(n) > std::numeric_limits<size_t>::max())
        return false;

    index = static_cast<size_t>(n);
    return true;
}

bool read_header(std::istream& in, std::vector<Element>& elements,
                 Encoding& encoding)
{
    std::string line;

    if (!std::getline(in, line))
        return false;
    if (!line.empty() && line.back() == '\r')
        line.pop_back();
    if (line != "ply")
        return false;

    bool has_format = false;
    bool ended = false;
    Element* current = nullptr;

    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();

        std::istringstream ls(line);
        std::string keyword;
        ls >> keyword;

        if (keyword.empty() || keyword == "comment" || keyword == "obj_info")
            continue;

        if (keyword == "format")
        {
            std::string format, version;
            if (!(ls >> format >> version) || version != "1.0")
                return false;

            if (format == "ascii")
                encoding = Encoding::Ascii;
            else if (format == "binary_little_endian")
                encoding = Encoding::BinaryLittleEndian;
            else if (format == "binary_big_endian")
                encoding = Encoding::BinaryBigEndian;
            else
                return false;
            has_format = true;
        }
        else if (keyword == "element")
        {
            Element element;
            if (!(ls >> element.name >> element.count))
                return false;

            elements.push_back(std::move(element));
            current = &elements.back();
        }
        else if (keyword == "property")
        {
            if (!current)
                return false;

            Property property;
            std::string type;
            if (!(ls >> type))
                return false;

            if (type == "list")
            {
                property.is_list = true;
                if (!(ls >> property.count_type >> property.type >>
                      property.name))
                    return false;

                if (!is_integer_type(property.count_type) ||
                    !is_scalar_type(property.type))
                    return false;
            }
            else
            {
                property.type = type;
                if (!(ls >> property.name) || !is_scalar_type(property.type))
                    return false;
            }

            current->properties.push_back(std::move(property));
        }
        else if (keyword == "end_header")
        {
            ended = true;
            break;
        }
        else
            return false;
    }

    return has_format && ended;
}

} // namespace

void read_ply(std::istream& in, SurfaceMesh& mesh)
{
    std::vector<Element> elements;
    Encoding encoding;

    if (!read_header(in, elements, encoding))
        throw IOException("Invalid PLY header.");

    bool has_nx = false;
    bool has_ny = false;
    bool has_nz = false;
    bool has_red = false;
    bool has_green = false;
    bool has_blue = false;
    for (const auto& element : elements)
    {
        if (element.name != "vertex")
            continue;

        for (const auto& property : element.properties)
        {
            if (property.is_list)
                continue;

            if (property.name == "nx")
                has_nx = true;
            else if (property.name == "ny")
                has_ny = true;
            else if (property.name == "nz")
                has_nz = true;
            else if (property.name == "red")
                has_red = true;
            else if (property.name == "green")
                has_green = true;
            else if (property.name == "blue")
                has_blue = true;
        }
    }

    const bool has_normals = has_nx && has_ny && has_nz;
    const bool has_colors = has_red && has_green && has_blue;
    if ((has_nx || has_ny || has_nz) && !has_normals)
        throw IOException("Invalid vertex normal properties.");
    if ((has_red || has_green || has_blue) && !has_colors)
        throw IOException("Invalid vertex color properties.");

    std::vector<Point> points;
    std::vector<Normal> normals;
    std::vector<Color> colors;
    std::vector<std::vector<size_t>> faces;

    // Read all elements in the order specified by the header.
    for (const auto& element : elements)
    {
        for (size_t i = 0; i < element.count; ++i)
        {
            Point point(0, 0, 0);
            bool has_x = false;
            bool has_y = false;
            bool has_z = false;
            Normal normal(0, 0, 0);
            bool has_vertex_nx = false;
            bool has_vertex_ny = false;
            bool has_vertex_nz = false;
            Color color(0, 0, 0);
            bool has_vertex_red = false;
            bool has_vertex_green = false;
            bool has_vertex_blue = false;

            std::vector<size_t> face;

            for (const auto& property : element.properties)
            {
                if (property.is_list)
                {
                    std::string token;
                    int64_t list_count;

                    if (encoding == Encoding::Ascii)
                    {
                        if (!(in >> token) || !parse_integer(token, list_count))
                            throw IOException("PLY parse error.");
                    }
                    else if (!read_integer(in, property.count_type, encoding,
                                           list_count))
                        throw IOException("PLY parse error.");

                    if (list_count < 0 ||
                        static_cast<uint64_t>(list_count) >
                            std::numeric_limits<size_t>::max())
                        throw IOException("PLY parse error.");
                    const auto count = static_cast<size_t>(list_count);

                    const bool vertex_indices =
                        element.name == "face" &&
                        (property.name == "vertex_indices" ||
                         property.name == "vertex_index");

                    if (vertex_indices)
                        face.reserve(count);

                    for (size_t j = 0; j < count; ++j)
                    {
                        if (vertex_indices)
                        {
                            size_t index;
                            if (!read_index(in, property.type, encoding, index))
                                throw IOException("PLY read error.");
                            face.push_back(index);
                        }
                        else
                        {
                            double value;
                            if (!read_scalar(in, property.type, encoding,
                                             value))
                                throw IOException("PLY read error.");
                        }
                    }
                }
                else
                {
                    double value;
                    if (!read_scalar(in, property.type, encoding, value))
                        throw IOException("PLY read error.");

                    if (element.name == "vertex")
                    {
                        if (property.name == "x")
                        {
                            point[0] = value;
                            has_x = true;
                        }
                        else if (property.name == "y")
                        {
                            point[1] = value;
                            has_y = true;
                        }
                        else if (property.name == "z")
                        {
                            point[2] = value;
                            has_z = true;
                        }
                        else if (property.name == "nx")
                        {
                            normal[0] = value;
                            has_vertex_nx = true;
                        }
                        else if (property.name == "ny")
                        {
                            normal[1] = value;
                            has_vertex_ny = true;
                        }
                        else if (property.name == "nz")
                        {
                            normal[2] = value;
                            has_vertex_nz = true;
                        }
                        else if (property.name == "red")
                        {
                            color[0] = is_integer_type(property.type)
                                           ? value / 255.0
                                           : value;
                            has_vertex_red = true;
                        }
                        else if (property.name == "green")
                        {
                            color[1] = is_integer_type(property.type)
                                           ? value / 255.0
                                           : value;
                            has_vertex_green = true;
                        }
                        else if (property.name == "blue")
                        {
                            color[2] = is_integer_type(property.type)
                                           ? value / 255.0
                                           : value;
                            has_vertex_blue = true;
                        }
                    }
                }
            }

            if (element.name == "vertex")
            {
                if (!has_x || !has_y || !has_z)
                    throw IOException("Invalid vertex data.");
                if (has_normals &&
                    !(has_vertex_nx && has_vertex_ny && has_vertex_nz))
                    throw IOException("Invalid vertex normal data.");
                if (has_colors &&
                    !(has_vertex_red && has_vertex_green && has_vertex_blue))
                    throw IOException("Invalid vertex color data.");

                points.push_back(point);
                if (has_normals)
                    normals.push_back(normal);
                if (has_colors)
                    colors.push_back(color);
            }
            else if (element.name == "face")
            {
                if (face.size() < 3)
                    throw IOException("Invalid face data.");

                faces.push_back(std::move(face));
            }
        }
    }

    mesh.clear();

    std::vector<Vertex> vertices;
    vertices.reserve(points.size());

    VertexProperty<Normal> vertex_normals;
    VertexProperty<Color> vertex_colors;
    if (has_normals)
        vertex_normals = mesh.vertex_property<Normal>("v:normal");
    if (has_colors)
        vertex_colors = mesh.vertex_property<Color>("v:color");

    for (size_t i = 0; i < points.size(); ++i)
    {
        const auto v = mesh.add_vertex(points[i]);
        vertices.push_back(v);
        if (has_normals)
            vertex_normals[v] = normals[i];
        if (has_colors)
            vertex_colors[v] = colors[i];
    }

    for (const auto& face : faces)
    {
        std::vector<Vertex> v;
        v.reserve(face.size());

        for (const auto index : face)
        {
            if (index >= vertices.size())
                throw IOException("Invalid face index.");
            v.push_back(vertices[index]);
        }

        try
        {
            mesh.add_face(v);
        }
        catch (const TopologyException& e)
        {
            std::cerr << e.what() << std::endl;
        }
    }
}

void read_ply(const std::filesystem::path& filename, SurfaceMesh& mesh)
{
    std::ifstream in(filename, std::ios::binary);
    if (!in)
        throw IOException("Failed to open PLY file.");
    read_ply(in, mesh);
}

} // namespace pmp
