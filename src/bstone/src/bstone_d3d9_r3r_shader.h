/*
BStone: Unofficial source port of Blake Stone: Aliens of Gold and Blake Stone: Planet Strike
Copyright (c) 2026 Boris I. Bendovsky (bibendovsky@hotmail.com) and Contributors
SPDX-License-Identifier: MIT
*/

// Direct3D 9 3D renderer: Shader stand-ins

#ifndef BSTONE_D3D9_R3R_SHADER_INCLUDED
#define BSTONE_D3D9_R3R_SHADER_INCLUDED

#include "bstone_r3r_shader.h"
#include "bstone_r3r_shader_stage.h"

namespace bstone {

// The fixed-function pipeline has no shaders.
// These objects only let the game look up its shader variables by name.
// The renderer picks the transforms from them and ignores the rest.

R3rShaderUPtr make_d3d9_r3r_shader(const R3rShaderInitParam& param);
R3rShaderStageUPtr make_d3d9_r3r_shader_stage(const R3rShaderStageInitParam& param);

} // namespace bstone

#endif // BSTONE_D3D9_R3R_SHADER_INCLUDED
