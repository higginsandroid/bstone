/*
BStone: Unofficial source port of Blake Stone: Aliens of Gold and Blake Stone: Planet Strike
Copyright (c) 2026 Boris I. Bendovsky (bibendovsky@hotmail.com) and Contributors
SPDX-License-Identifier: MIT
*/

// Direct3D 9 3D renderer: Vertex input

#include "bstone_d3d9_r3r_vertex_input.h"
#include <cstddef>
#include <cstdint>
#include "bstone_exception.h"
#include "bstone_fixed_pool_resource.h"
#include "bstone_hw_shader_registry.h"
#include "bstone_r3r_limits.h"
#include "bstone_r3r_utils.h"

// ==========================================================================
namespace bstone {

IDirect3DVertexDeclaration9* D3d9R3rVertexInput::get_d3d9_declaration() const noexcept
{
	return do_get_d3d9_declaration();
}

const D3d9R3rBuffer& D3d9R3rVertexInput::get_index_buffer() const noexcept
{
	return do_get_index_buffer();
}

const D3d9R3rBuffer& D3d9R3rVertexInput::get_vertex_buffer() const noexcept
{
	return do_get_vertex_buffer();
}

int D3d9R3rVertexInput::get_stride() const noexcept
{
	return do_get_stride();
}

// ==========================================================================
namespace {

class D3d9R3rVertexInputImpl final : public D3d9R3rVertexInput
{
public:
	D3d9R3rVertexInputImpl(
		IDirect3DDevice9& device,
		const R3rDeviceFeatures& device_features,
		const R3rCreateVertexInputParam& param);
	~D3d9R3rVertexInputImpl() override = default;

	void* operator new(size_t size);
	void operator delete(void* ptr);

private:
	IDirect3DVertexDeclaration9* do_get_d3d9_declaration() const noexcept override;
	const D3d9R3rBuffer& do_get_index_buffer() const noexcept override;
	const D3d9R3rBuffer& do_get_vertex_buffer() const noexcept override;
	int do_get_stride() const noexcept override;

private:
	using MemoryPool = FixedPoolResource<D3d9R3rVertexInputImpl, R3rLimits::max_vertex_inputs()>;

private:
	static MemoryPool memory_pool_;

private:
	D3d9R3rBuffer* index_buffer_{};
	D3d9R3rBuffer* vertex_buffer_{};
	int stride_{};
	D3d9R3rComPtr<IDirect3DVertexDeclaration9> declaration_{};

private:
	static D3DVERTEXELEMENT9 make_element(const R3rVertexAttribDescr& description);
};

// --------------------------------------------------------------------------

D3d9R3rVertexInputImpl::MemoryPool D3d9R3rVertexInputImpl::memory_pool_{};

// --------------------------------------------------------------------------

D3d9R3rVertexInputImpl::D3d9R3rVertexInputImpl(
	IDirect3DDevice9& device,
	const R3rDeviceFeatures& device_features,
	const R3rCreateVertexInputParam& param)
try {
	R3rUtils::vertex_input_validate_param(device_features.max_vertex_input_locations, param);

	if (param.index_buffer == nullptr)
	{
		BSTONE_THROW_STATIC_SOURCE("No index buffer.");
	}

	index_buffer_ = static_cast<D3d9R3rBuffer*>(param.index_buffer);

	D3DVERTEXELEMENT9 elements[R3rLimits::max_vertex_attributes() + 1];
	int element_count = 0;

	for (const R3rVertexAttribDescr& description : param.attrib_descrs)
	{
		if (description.is_default)
		{
			// The fixed-function pipeline uses opaque white for a missing color.
			if (description.location == HwShaderRegistry::get_a_color_location())
			{
				for (const float component : description.default_value)
				{
					if (component != 1.0F)
					{
						BSTONE_THROW_STATIC_SOURCE("Unsupported default color.");
					}
				}
			}

			continue;
		}

		D3d9R3rBuffer* const vertex_buffer = static_cast<D3d9R3rBuffer*>(description.vertex_buffer);

		if (vertex_buffer_ != nullptr && (vertex_buffer_ != vertex_buffer || stride_ != description.stride))
		{
			BSTONE_THROW_STATIC_SOURCE("Multiple vertex buffers not supported.");
		}

		if (element_count == R3rLimits::max_vertex_attributes())
		{
			BSTONE_THROW_STATIC_SOURCE("Too many vertex attributes.");
		}

		vertex_buffer_ = vertex_buffer;
		stride_ = description.stride;
		elements[element_count++] = make_element(description);

		if (description.location == HwShaderRegistry::get_a_color_location())
		{
			vertex_buffer_->set_color_layout(description.offset, description.stride);
		}
	}

	if (vertex_buffer_ == nullptr)
	{
		BSTONE_THROW_STATIC_SOURCE("No vertex buffer.");
	}

	elements[element_count] = D3DDECL_END();

	IDirect3DVertexDeclaration9* declaration = nullptr;
	d3d9_r3r_ensure(device.CreateVertexDeclaration(elements, &declaration), "CreateVertexDeclaration");
	declaration_.reset(declaration);
} BSTONE_END_FUNC_CATCH_ALL_THROW_NESTED

void* D3d9R3rVertexInputImpl::operator new(size_t size)
try {
	return memory_pool_.allocate(static_cast<intptr_t>(size));
} BSTONE_END_FUNC_CATCH_ALL_THROW_NESTED

void D3d9R3rVertexInputImpl::operator delete(void* ptr)
{
	memory_pool_.deallocate(ptr);
}

IDirect3DVertexDeclaration9* D3d9R3rVertexInputImpl::do_get_d3d9_declaration() const noexcept
{
	return declaration_.get();
}

const D3d9R3rBuffer& D3d9R3rVertexInputImpl::do_get_index_buffer() const noexcept
{
	return *index_buffer_;
}

const D3d9R3rBuffer& D3d9R3rVertexInputImpl::do_get_vertex_buffer() const noexcept
{
	return *vertex_buffer_;
}

int D3d9R3rVertexInputImpl::do_get_stride() const noexcept
{
	return stride_;
}

D3DVERTEXELEMENT9 D3d9R3rVertexInputImpl::make_element(const R3rVertexAttribDescr& description)
{
	D3DVERTEXELEMENT9 element{};
	element.Offset = static_cast<WORD>(description.offset);
	element.Method = D3DDECLMETHOD_DEFAULT;

	if (description.location == HwShaderRegistry::get_a_position_location())
	{
		element.Usage = D3DDECLUSAGE_POSITION;
	}
	else if (description.location == HwShaderRegistry::get_a_color_location())
	{
		element.Usage = D3DDECLUSAGE_COLOR;
	}
	else if (description.location == HwShaderRegistry::get_a_tx_coords_location())
	{
		element.Usage = D3DDECLUSAGE_TEXCOORD;
	}
	else
	{
		BSTONE_THROW_STATIC_SOURCE("Unknown vertex attribute.");
	}

	switch (description.format)
	{
		case R3rVertexAttribFormat::rgba_8_unorm: element.Type = D3DDECLTYPE_D3DCOLOR; break;
		case R3rVertexAttribFormat::rg_32_sfloat: element.Type = D3DDECLTYPE_FLOAT2; break;
		case R3rVertexAttribFormat::rgb_32_sfloat: element.Type = D3DDECLTYPE_FLOAT3; break;
		default: BSTONE_THROW_STATIC_SOURCE("Unknown vertex attribute format.");
	}

	return element;
}

} // namespace

// ==========================================================================
D3d9R3rVertexInputUPtr make_d3d9_r3r_vertex_input(
	IDirect3DDevice9& device,
	const R3rDeviceFeatures& device_features,
	const R3rCreateVertexInputParam& param)
{
	return std::make_unique<D3d9R3rVertexInputImpl>(device, device_features, param);
}

} // namespace bstone
