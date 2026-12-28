/*
BStone: Unofficial source port of Blake Stone: Aliens of Gold and Blake Stone: Planet Strike
Copyright (c) 2026 Boris I. Bendovsky (bibendovsky@hotmail.com) and Contributors
SPDX-License-Identifier: MIT
*/

// Direct3D 9 3D renderer: Vertex input

#ifndef BSTONE_D3D9_R3R_VERTEX_INPUT_INCLUDED
#define BSTONE_D3D9_R3R_VERTEX_INPUT_INCLUDED

#include <memory>
#include "bstone_r3r_vertex_input.h"
#include "bstone_d3d9_r3r_buffer.h"
#include "bstone_d3d9_r3r_common.h"

namespace bstone {

class D3d9R3rVertexInput : public R3rVertexInput
{
public:
	D3d9R3rVertexInput() = default;
	~D3d9R3rVertexInput() override = default;

	IDirect3DVertexDeclaration9* get_d3d9_declaration() const noexcept;
	const D3d9R3rBuffer& get_index_buffer() const noexcept;
	const D3d9R3rBuffer& get_vertex_buffer() const noexcept;
	int get_stride() const noexcept;

private:
	virtual IDirect3DVertexDeclaration9* do_get_d3d9_declaration() const noexcept = 0;
	virtual const D3d9R3rBuffer& do_get_index_buffer() const noexcept = 0;
	virtual const D3d9R3rBuffer& do_get_vertex_buffer() const noexcept = 0;
	virtual int do_get_stride() const noexcept = 0;
};

using D3d9R3rVertexInputUPtr = std::unique_ptr<D3d9R3rVertexInput>;

D3d9R3rVertexInputUPtr make_d3d9_r3r_vertex_input(
	IDirect3DDevice9& device,
	const R3rDeviceFeatures& device_features,
	const R3rCreateVertexInputParam& param);

} // namespace bstone

#endif // BSTONE_D3D9_R3R_VERTEX_INPUT_INCLUDED
