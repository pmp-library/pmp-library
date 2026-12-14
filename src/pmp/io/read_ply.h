// Copyright 2026 the Polygon Mesh Processing Library developers.
// SPDX-License-Identifier: MIT

#pragma once

#include <filesystem>

#include "pmp/surface_mesh.h"

namespace pmp {

void read_ply(const std::filesystem::path& file, SurfaceMesh& mesh);

} // namespace pmp
