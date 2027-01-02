/*
BStone: Unofficial source port of Blake Stone: Aliens of Gold and Blake Stone: Planet Strike
Copyright (c) 2013-2024 Boris I. Bendovsky (bibendovsky@hotmail.com) and Contributors
SPDX-License-Identifier: MIT
*/

// Detail maps (relief, roughness, metal, glow) of external textures for RTX Remix.

#ifndef BSTONE_REMIX_EXTERNAL_MOD_INCLUDED
#define BSTONE_REMIX_EXTERNAL_MOD_INCLUDED

#include <string>

#include "bstone_logger.h"

namespace bstone {

// Makes a mod for RTX Remix out of the detail maps that lie next to the external textures.
// RTX Remix looks for mods only when the 3D device is created, so call it before that.
// Does nothing if the files are the same as the last time.
void update_remix_external_mod(
	const std::string& mod_dir,
	int wall_count,
	int sprite_count,
	Logger& logger);

} // namespace bstone

#endif // BSTONE_REMIX_EXTERNAL_MOD_INCLUDED
