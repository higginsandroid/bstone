/*
BStone: Unofficial source port of Blake Stone: Aliens of Gold and Blake Stone: Planet Strike
Copyright (c) 2026 Boris I. Bendovsky (bibendovsky@hotmail.com) and Contributors
SPDX-License-Identifier: MIT
*/

// Direct3D 9 3D renderer: Common

#ifndef BSTONE_D3D9_R3R_COMMON_INCLUDED
#define BSTONE_D3D9_R3R_COMMON_INCLUDED

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d9.h>
#include <memory>

namespace bstone {

struct D3d9R3rComDeleter
{
	void operator()(IUnknown* object) const noexcept
	{
		object->Release();
	}
};

template<typename T>
using D3d9R3rComPtr = std::unique_ptr<T, D3d9R3rComDeleter>;

// Throws an exception with the name of the failed function and its result code.
void d3d9_r3r_ensure(HRESULT result, const char* function_name);

} // namespace bstone

#endif // BSTONE_D3D9_R3R_COMMON_INCLUDED
