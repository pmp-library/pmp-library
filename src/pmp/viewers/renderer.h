// Copyright 2011-2021 the Polygon Mesh Processing Library developers.
// SPDX-License-Identifier: MIT

#pragma once

#include <limits>
#include <filesystem>
#include <memory>
#include <type_traits>

#include "pmp/types.h"
#include "pmp/viewers/drawable.h"
#include "pmp/viewers/gl.h"
#include "pmp/viewers/lighting.h"
#include "pmp/viewers/shader.h"
#include "pmp/mat_vec.h"

namespace pmp {

class SurfaceMesh;

//! Class for rendering surface meshes using OpenGL
//! \ingroup viewers
class Renderer
{
public:
    //! Constructor
    explicit Renderer(const SurfaceMesh& mesh);

    //! Default destructor, deletes all OpenGL buffers.
    virtual ~Renderer();

    //! get front color
    const vec3& front_color() const { return front_color_; }
    //! set front color
    void set_front_color(const vec3& color) { front_color_ = color; }

    //! get back color
    const vec3& back_color() const { return back_color_; }
    //! set back color
    void set_back_color(const vec3& color) { back_color_ = color; }

    //! get ambient reflection coefficient
    float ambient() const { return lighting_.ambient; }
    //! set ambient reflection coefficient
    void set_ambient(float a) { lighting_.ambient = a; }

    //! get diffuse reflection coefficient
    float diffuse() const { return lighting_.diffuse; }
    //! set diffuse reflection coefficient
    void set_diffuse(float d) { lighting_.diffuse = d; }

    //! get specular reflection coefficient
    float specular() const { return lighting_.specular; }
    //! set specular reflection coefficient
    void set_specular(float s) { lighting_.specular = s; }

    //! get specular shininess coefficient
    float shininess() const { return lighting_.shininess; }
    //! set specular shininess coefficient
    void set_shininess(float s) { lighting_.shininess = s; }

    //! get light setup and material coefficients
    const Lighting& lighting() const { return lighting_; }
    //! set light setup and material coefficients
    void set_lighting(const Lighting& lighting) { lighting_ = lighting; }

    //! get alpha value for transparent rendering
    float alpha() const { return alpha_; }
    //! set alpha value for transparent rendering
    void set_alpha(float a) { alpha_ = a; }

    //! get crease angle (in degrees) for visualization of sharp edges
    Scalar crease_angle() const { return crease_angle_; }
    //! set crease angle (in degrees) for visualization of sharp edges
    void set_crease_angle(Scalar ca);

    //! get point size for visualization of points
    int point_size() const { return point_size_; }
    //! set point size for visualization of points
    void set_point_size(int ps) { point_size_ = ps; }

    //! \brief Control usage of color information.
    //! \details Either per-vertex or per-face colors can be used. Vertex colors
    //! are only used if the mesh has a per-vertex property of type Color
    //! named \c "v:color". Face colors are only used if the mesh has a per-face
    //! property of type Color named \c "f:color". If set to false, the
    //! default front and back colors are used. Default is \c true.
    //! \note Vertex colors take precedence over face colors.
    void set_use_colors(bool use_colors) { use_colors_ = use_colors; }

    //! Draw the mesh.
    //! \details Derived classes can override this function to add draw modes,
    //! e.g., using their own shaders on the vertex array object, see
    //! MeshViewer::MeshViewer().
    virtual void draw(const mat4& projection_matrix,
                      const mat4& modelview_matrix,
                      const std::string& draw_mode);

    //! Update all OpenGL buffers for rendering.
    void update_opengl_buffers();

    //! Use color map to visualize scalar fields.
    void use_cold_warm_texture();

    //! Use checkerboard texture.
    void use_checkerboard_texture();

    //! Load texture from file.
    //! \param filename the location and name of the texture
    //! \param format internal format (GL_RGB, GL_RGBA, GL_SRGB8, etc.)
    //! \param min_filter interpolation filter for minification
    //! \param mag_filter interpolation filter for magnification
    //! \param wrap texture coordinates wrap preference
    //! \throw IOException in case of failure to load texture from file
    void load_texture(const std::filesystem::path& filename,
                      GLint format = GL_RGB,
                      GLint min_filter = GL_LINEAR_MIPMAP_LINEAR,
                      GLint mag_filter = GL_LINEAR,
                      GLint wrap = GL_CLAMP_TO_EDGE);

    //! Load mat-cap texture from file. The mat-cap will be used
    //! whenever the drawing mode is "Texture". This also means
    //! that you cannot have texture and mat-cap at the same time.
    //! \param filename the location and name of the texture
    //! \sa See src/apps/mview.cpp for an example usage.
    //! \throw IOException in case of failure to load texture from file
    void load_matcap(const std::filesystem::path& filename);

    //! Add a drawable overlay
    void add_overlay(std::shared_ptr<Drawable> drawable)
    {
        overlays_.push_back(std::move(drawable));
    }

protected:
    const SurfaceMesh& mesh_;

    // helpers for computing triangulation of a polygon
    struct Triangulation
    {
        Triangulation(Scalar a = std::numeric_limits<Scalar>::max(), int s = -1)
            : area(a), split(s)
        {
        }
        Scalar area;
        int split;
    };

    // table to hold triangulation data
    std::vector<Triangulation> triangulation_;

    // valence of currently triangulated polygon
    unsigned int polygon_valence_;

    // reserve n*n array for computing triangulation
    void init_triangulation(unsigned int n)
    {
        triangulation_.clear();
        triangulation_.resize(n * n);
        polygon_valence_ = n;
    }

    // access triangulation array
    Triangulation& triangulation(int start, int end)
    {
        return triangulation_[polygon_valence_ * start + end];
    }

    // compute squared area of triangle. used for triangulate().
    inline Scalar area(const vec3& p0, const vec3& p1, const vec3& p2) const
    {
        return sqrnorm(cross(p1 - p0, p2 - p0));
    }

    // triangulate a polygon such that the sum of squared triangle areas is minimized.
    // this prevents overlapping/folding triangles for non-convex polygons.
    void tessellate(const std::vector<vec3>& points,
                    std::vector<ivec3>& triangles);

    // OpenGL buffers
    GLuint vertex_array_object_;
    GLuint vertex_buffer_;
    GLuint color_buffer_;
    GLuint normal_buffer_;
    GLuint tex_coord_buffer_;
    GLuint edge_buffer_;
    GLuint feature_buffer_;
    GLuint selection_buffer_;

    // buffer sizes
    GLsizei n_vertices_;
    GLsizei n_edges_;
    GLsizei n_triangles_;
    GLsizei n_features_;
    GLsizei n_selected_;
    bool has_normals_;
    bool has_texcoords_;
    bool has_vertex_colors_;

    // shaders
    Shader phong_shader_;
    Shader matcap_shader_;

    // light setup and material coefficients
    Lighting lighting_;

    // material properties
    vec3 front_color_, back_color_;
    float alpha_;
    bool srgb_texture_; // texture has sRGB internal format
    bool use_colors_;
    float crease_angle_;
    int point_size_;

    // 1D texture for scalar field rendering
    GLuint texture_;
    enum class TextureMode
    {
        ColdWarm,
        Checkerboard,
        MatCap,
        Other
    } texture_mode_;

    // Overlay drawables
    std::vector<std::shared_ptr<Drawable>> overlays_;
};

//! \brief Create a renderer of type \p DerivedRenderer for \p mesh.
//! \details Can be passed as renderer factory to MeshViewer::MeshViewer(),
//! e.g., \c make_renderer<MyRenderer>, where \c MyRenderer is derived from
//! Renderer and constructible from a SurfaceMesh.
//! \ingroup viewers
template <class DerivedRenderer>
std::unique_ptr<Renderer> make_renderer(const SurfaceMesh& mesh)
{
    static_assert(std::is_base_of_v<Renderer, DerivedRenderer>,
                  "DerivedRenderer has to be derived from Renderer");
    return std::make_unique<DerivedRenderer>(mesh);
}

} // namespace pmp
