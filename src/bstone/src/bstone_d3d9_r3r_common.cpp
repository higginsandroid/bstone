/*
BStone: Unofficial source port of Blake Stone: Aliens of Gold and Blake Stone: Planet Strike
Copyright (c) 2026 Boris I. Bendovsky (bibendovsky@hotmail.com) and Contributors
SPDX-License-Identifier: MIT
*/

// Direct3D 9 3D renderer: Common

#include "bstone_d3d9_r3r_common.h"
#include <cstdio>
#include "bstone_exception.h"

namespace bstone {

void d3d9_r3r_ensure(HRESULT result, const char* function_name)
{
	if (SUCCEEDED(result))
	{
		return;
	}

	char message[128];
	std::snprintf(
		message,
		sizeof(message),
		"[D3D9] %s failed (0x%08lX).",
		function_name,
		static_cast<unsigned long>(result));
	BSTONE_THROW_DYNAMIC_SOURCE(message);
}

} // namespace bstone
