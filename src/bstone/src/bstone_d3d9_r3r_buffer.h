/*
BStone: Unofficial source port of Blake Stone: Aliens of Gold and Blake Stone: Planet Strike
Copyright (c) 2026 Boris I. Bendovsky (bibendovsky@hotmail.com) and Contributors
SPDX-License-Identifier: MIT
*/

// Direct3D 9 3D renderer: Buffer

#ifndef BSTONE_D3D9_R3R_BUFFER_INCLUDED
#define BSTONE_D3D9_R3R_BUFFER_INCLUDED

#include <memory>
#include "bstone_r3r_buffer.h"
#include "bstone_d3d9_r3r_common.h"

namespace bstone {

class D3d9R3rBuffer : public R3rBuffer
{
public:
	D3d9R3rBuffer() = default;
	~D3d9R3rBuffer() override = default;

	IDirect3DVertexBuffer9* get_d3d9_vertex_buffer() const noexcept;
	IDirect3DIndexBuffer9* get_d3d9_index_buffer() const noexcept;

	// Finds the range of vertices referenced by 16-bit indices.
	void get_index_range(int index_offset, int index_count, int& min_index, int& max_index) const;

	// Direct3D 9 stores a vertex color as BGRA, but the game provides RGBA.
	// Tells the buffer which bytes to swap.
	void set_color_layout(int offset, int stride);

private:
	virtual IDirect3DVertexBuffer9* do_get_d3d9_vertex_buffer() const noexcept = 0;
	virtual IDirect3DIndexBuffer9* do_get_d3d9_index_buffer() const noexcept = 0;
	virtual void do_get_index_range(int index_offset, int index_count, int& min_index, int& max_index) const = 0;
	virtual void do_set_color_layout(int offset, int stride) = 0;
};

using D3d9R3rBufferUPtr = std::unique_ptr<D3d9R3rBuffer>;

D3d9R3rBufferUPtr make_d3d9_r3r_buffer(IDirect3DDevice9& device, const R3rBufferInitParam& param);

} // namespace bstone

#endif // BSTONE_D3D9_R3R_BUFFER_INCLUDED
