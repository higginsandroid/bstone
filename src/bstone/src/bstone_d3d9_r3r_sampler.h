/*
BStone: Unofficial source port of Blake Stone: Aliens of Gold and Blake Stone: Planet Strike
Copyright (c) 2026 Boris I. Bendovsky (bibendovsky@hotmail.com) and Contributors
SPDX-License-Identifier: MIT
*/

// Direct3D 9 3D renderer: Sampler

#ifndef BSTONE_D3D9_R3R_SAMPLER_INCLUDED
#define BSTONE_D3D9_R3R_SAMPLER_INCLUDED

#include "bstone_r3r_sampler.h"

namespace bstone {

R3rSamplerUPtr make_d3d9_r3r_sampler(const R3rSamplerInitParam& param);

} // namespace bstone

#endif // BSTONE_D3D9_R3R_SAMPLER_INCLUDED
