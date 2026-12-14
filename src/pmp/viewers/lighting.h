// Copyright 2026 the Polygon Mesh Processing Library developers.
// SPDX-License-Identifier: MIT

#pragma once

#include "pmp/mat_vec.h"
#include "pmp/viewers/shader.h"

// clang-format off

//! \brief GLSL snippet implementing PMP's lighting model.
//! \details Shaders that want to reproduce PMP's lighting can insert this
//! string literal after their \c \#version and \c precision lines and before
//! \c main(), e.g.,
//! \code
//! const char* fshader = "#version 330\n" R"glsl(
//! precision mediump float;
//! )glsl" PMP_LIGHTING_GLSL R"glsl(
//! ...
//! void main() { ... rgb = pmp_lighting(N, V, color); ... }
//! )glsl";
//! \endcode
//! It declares the lighting uniforms, which are uploaded by
//! pmp::set_lighting_uniforms(), the functions \c srgb_to_linear() and
//! \c linear_to_srgb(), and the function
//! \c pmp_lighting(N,V,color), which takes the normalized view-space normal
//! \c N, the normalized view-space direction to the viewer \c V, and a linear
//! base color, and returns the lit color in linear space.
//! \ingroup viewers
#define PMP_LIGHTING_GLSL R"glsl(
uniform vec3  key_light_direction;   // directional key light (view space)
uniform float key_light_intensity;
uniform vec3  fill_light_direction;  // soft hemisphere fill light (view space)
uniform float fill_light_intensity;
uniform float ambient;
uniform float diffuse;
uniform float specular;
uniform float shininess;

vec3 srgb_to_linear(vec3 c)
{
    return pow(clamp(c, 0.0, 1.0), vec3(2.2));
}

vec3 linear_to_srgb(vec3 c)
{
    return pow(clamp(c, 0.0, 1.0), vec3(1.0 / 2.2));
}

// Fill light plus key light, computed in linear space.
// N, V: normalized view-space normal and direction to the viewer.
// color: linear base color. Returns linear RGB.
vec3 pmp_lighting(vec3 N, vec3 V, vec3 color)
{
    // fill light with hemisphere falloff, fading from full intensity for
    // normals facing the fill direction to zero for normals facing away
    // from it; scaled by the ambient coefficient
    float fill = 0.5 + 0.5 * dot(N, normalize(fill_light_direction));
    vec3  rgb  = ambient * fill_light_intensity * fill * color;

    // key light: Lambertian diffuse plus energy-normalized Blinn-Phong
    // specular. The normalization (n+8)/8 keeps the reflected energy
    // constant when the shininess n changes.
    vec3  L  = normalize(key_light_direction);
    float NL = dot(N, L);
    if (NL > 0.0)
    {
        vec3  H  = normalize(L + V);
        float NH = max(dot(N, H), 0.0);
        float normalization = (shininess + 8.0) / 8.0;
        rgb += key_light_intensity * NL *
               (diffuse * color + vec3(specular * normalization * pow(NH, shininess)));
    }

    return rgb;
}
)glsl"

// clang-format on

namespace pmp {

//! \brief Light setup and material coefficients of PMP's lighting model.
//! \details The default values are the ones used by pmp::Renderer.
//! Directions are given in view space.
//! \ingroup viewers
struct Lighting
{
    //! direction of the directional key light (view space)
    vec3 key_light_direction{-0.3, 0.6, 1.0};
    //! intensity of the key light
    float key_light_intensity{1.2f};
    //! direction of the soft hemisphere fill light (view space)
    vec3 fill_light_direction{-0.05, 0.4, 1.0};
    //! intensity of the fill light
    float fill_light_intensity{0.04f};

    //! ambient reflection coefficient (scales the fill light)
    float ambient{1.0f};
    //! diffuse reflection coefficient
    float diffuse{0.86f};
    //! specular reflection coefficient
    float specular{0.18f};
    //! specular shininess exponent
    float shininess{12.0f};
};

//! \brief Upload the uniforms declared by PMP_LIGHTING_GLSL.
//! \details The shader has to be in use, i.e., Shader::use() has to be
//! called before.
//! \ingroup viewers
inline void set_lighting_uniforms(Shader& shader, const Lighting& lighting = {})
{
    shader.set_uniform("key_light_direction", lighting.key_light_direction);
    shader.set_uniform("key_light_intensity", lighting.key_light_intensity);
    shader.set_uniform("fill_light_direction", lighting.fill_light_direction);
    shader.set_uniform("fill_light_intensity", lighting.fill_light_intensity);
    shader.set_uniform("ambient", lighting.ambient);
    shader.set_uniform("diffuse", lighting.diffuse);
    shader.set_uniform("specular", lighting.specular);
    shader.set_uniform("shininess", lighting.shininess);
}

} // namespace pmp
