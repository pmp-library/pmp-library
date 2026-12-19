// Copyright 2011-2021 the Polygon Mesh Processing Library developers.
// SPDX-License-Identifier: MIT

#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include "pmp/viewers/trackball_viewer.h"
#include "pmp/surface_mesh.h"
#include "pmp/viewers/renderer.h"

namespace pmp {

//! Simple viewer for a SurfaceMesh
//! \ingroup viewers
class MeshViewer : public TrackballViewer
{
public:
    //! function creating the renderer of a mesh
    using RendererFactory =
        std::function<std::unique_ptr<Renderer>(const SurfaceMesh&)>;

    //! constructor
    //! \param title window title
    //! \param width window width
    //! \param height window height
    //! \param showgui whether to show the ImGui interface
    //! \param renderer_factory optionally creates the renderer of mesh_, e.g.,
    //! a class derived from Renderer that adds draw modes, see
    //! make_renderer(). By default, a Renderer is used.
    MeshViewer(const char* title, int width, int height, bool showgui = true,
               const RendererFactory& renderer_factory = nullptr);

    //! destructor
    ~MeshViewer() override = default;

    //! load a mesh from file \p filename
    virtual void load_mesh(const std::filesystem::path& filename);

    //! load a matcap texture from file \p filename
    void load_matcap(const std::filesystem::path& filename);

    //! load a texture from file \p filename
    void load_texture(const std::filesystem::path& filename,
                      GLint format = GL_RGB,
                      GLint min_filter = GL_LINEAR_MIPMAP_LINEAR,
                      GLint mag_filter = GL_LINEAR,
                      GLint wrap = GL_CLAMP_TO_EDGE);

    //! update mesh normals and all buffers for OpenGL rendering.  call this
    //! function whenever you change either the vertex positions or the
    //! triangulation of the mesh
    virtual void update_mesh();

    //! draw the scene in different draw modes
    void draw(const std::string& draw_mode) override;

    //! handle ImGUI interface
    void process_imgui() override;

    //! this function handles keyboard events
    void keyboard(int key, int code, int action, int mod) override;

    //! load mesh by dropping file onto the window
    void drop(int count, const char** paths) override;

    //! get vertex closest to 3D position under the mouse cursor
    Vertex pick_vertex(int x, int y);

protected:
    SurfaceMesh mesh_;

private:
    // owns the renderer, which has to be created after mesh_
    std::unique_ptr<Renderer> renderer_ptr_;

protected:
    Renderer& renderer_;
    std::filesystem::path filename_; //!< the current file
    float crease_angle_;
    int point_size_;
};

} // namespace pmp
