/*
BStone: Unofficial source port of Blake Stone: Aliens of Gold and Blake Stone: Planet Strike
Copyright (c) 2026 Boris I. Bendovsky (bibendovsky@hotmail.com) and Contributors
SPDX-License-Identifier: MIT
*/

// Direct3D 9 3D renderer: Buffer

#include "bstone_d3d9_r3r_buffer.h"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <vector>
#include "bstone_exception.h"
#include "bstone_fixed_pool_resource.h"
#include "bstone_r3r_limits.h"
#include "bstone_r3r_utils.h"

// ==========================================================================
namespace bstone {

IDirect3DVertexBuffer9* D3d9R3rBuffer::get_d3d9_vertex_buffer() const noexcept
{
	return do_get_d3d9_vertex_buffer();
}

IDirect3DIndexBuffer9* D3d9R3rBuffer::get_d3d9_index_buffer() const noexcept
{
	return do_get_d3d9_index_buffer();
}

void D3d9R3rBuffer::get_index_range(int index_offset, int index_count, int& min_index, int& max_index) const
{
	do_get_index_range(index_offset, index_count, min_index, max_index);
}

void D3d9R3rBuffer::set_color_layout(int offset, int stride)
{
	do_set_color_layout(offset, stride);
}

// ==========================================================================
namespace {

class D3d9R3rBufferImpl final : public D3d9R3rBuffer
{
public:
	D3d9R3rBufferImpl(IDirect3DDevice9& device, const R3rBufferInitParam& param);
	~D3d9R3rBufferImpl() override = default;

	void* operator new(size_t size);
	void operator delete(void* ptr);

private:
	R3rBufferType do_get_type() const noexcept override;
	R3rBufferUsageType do_get_usage_type() const noexcept override;
	int do_get_size() const noexcept override;
	void do_update(const R3rUpdateBufferParam& param) override;

	IDirect3DVertexBuffer9* do_get_d3d9_vertex_buffer() const noexcept override;
	IDirect3DIndexBuffer9* do_get_d3d9_index_buffer() const noexcept override;
	void do_get_index_range(int index_offset, int index_count, int& min_index, int& max_index) const override;
	void do_set_color_layout(int offset, int stride) override;

private:
	using MemoryPool = FixedPoolResource<D3d9R3rBufferImpl, R3rLimits::max_buffers()>;
	using Data = std::vector<unsigned char>;

private:
	static MemoryPool memory_pool_;

private:
	R3rBufferType type_{};
	R3rBufferUsageType usage_type_{};
	int size_{};
	int color_offset_{};
	int color_stride_{}; // Zero if there is no color.
	Data data_{}; // The data as provided by the game.
	D3d9R3rComPtr<IDirect3DVertexBuffer9> vertex_buffer_{};
	D3d9R3rComPtr<IDirect3DIndexBuffer9> index_buffer_{};

private:
	void upload(int offset, int size);
	void swap_colors(int offset, int size, unsigned char* bytes) const;
};

// --------------------------------------------------------------------------

D3d9R3rBufferImpl::MemoryPool D3d9R3rBufferImpl::memory_pool_{};

// --------------------------------------------------------------------------

D3d9R3rBufferImpl::D3d9R3rBufferImpl(IDirect3DDevice9& device, const R3rBufferInitParam& param)
try
	:
	type_{param.type},
	usage_type_{param.usage_type},
	size_{param.size}
{
	R3rUtils::validate_buffer_create_param(param);
	data_.resize(static_cast<size_t>(size_));

	// Managed resources survive a device reset.
	switch (type_)
	{
		case R3rBufferType::index:
		{
			IDirect3DIndexBuffer9* buffer = nullptr;
			d3d9_r3r_ensure(
				device.CreateIndexBuffer(
					static_cast<UINT>(size_), D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED, &buffer, nullptr),
				"CreateIndexBuffer");
			index_buffer_.reset(buffer);
			break;
		}

		case R3rBufferType::vertex:
		{
			IDirect3DVertexBuffer9* buffer = nullptr;
			d3d9_r3r_ensure(
				device.CreateVertexBuffer(
					static_cast<UINT>(size_), D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &buffer, nullptr),
				"CreateVertexBuffer");
			vertex_buffer_.reset(buffer);
			break;
		}

		default: BSTONE_THROW_STATIC_SOURCE("Unknown buffer type.");
	}
} BSTONE_END_FUNC_CATCH_ALL_THROW_NESTED

void* D3d9R3rBufferImpl::operator new(size_t size)
try {
	return memory_pool_.allocate(static_cast<intptr_t>(size));
} BSTONE_END_FUNC_CATCH_ALL_THROW_NESTED

void D3d9R3rBufferImpl::operator delete(void* ptr)
{
	memory_pool_.deallocate(ptr);
}

R3rBufferType D3d9R3rBufferImpl::do_get_type() const noexcept
{
	return type_;
}

R3rBufferUsageType D3d9R3rBufferImpl::do_get_usage_type() const noexcept
{
	return usage_type_;
}

int D3d9R3rBufferImpl::do_get_size() const noexcept
{
	return size_;
}

void D3d9R3rBufferImpl::do_update(const R3rUpdateBufferParam& param)
try {
	R3rUtils::validate_buffer_update_param(param);

	if (param.offset > size_ || param.size > size_ - param.offset)
	{
		BSTONE_THROW_STATIC_SOURCE("Block out of range.");
	}

	if (param.size == 0)
	{
		return;
	}

	std::memcpy(&data_[static_cast<size_t>(param.offset)], param.data, static_cast<size_t>(param.size));
	upload(param.offset, param.size);
} BSTONE_END_FUNC_CATCH_ALL_THROW_NESTED

IDirect3DVertexBuffer9* D3d9R3rBufferImpl::do_get_d3d9_vertex_buffer() const noexcept
{
	return vertex_buffer_.get();
}

IDirect3DIndexBuffer9* D3d9R3rBufferImpl::do_get_d3d9_index_buffer() const noexcept
{
	return index_buffer_.get();
}

void D3d9R3rBufferImpl::do_get_index_range(int index_offset, int index_count, int& min_index, int& max_index) const
{
	const int max_count = size_ / 2;

	if (type_ != R3rBufferType::index ||
		index_offset < 0 ||
		index_count <= 0 ||
		index_offset > max_count ||
		index_count > max_count - index_offset)
	{
		BSTONE_THROW_STATIC_SOURCE("Indices out of range.");
	}

	min_index = 0xFFFF;
	max_index = 0;

	for (int i = index_offset; i < index_offset + index_count; ++i)
	{
		uint16_t index;
		std::memcpy(&index, &data_[static_cast<size_t>(i) * 2], 2);
		min_index = std::min(min_index, static_cast<int>(index));
		max_index = std::max(max_index, static_cast<int>(index));
	}
}

void D3d9R3rBufferImpl::do_set_color_layout(int offset, int stride)
try {
	if (color_offset_ == offset && color_stride_ == stride)
	{
		return;
	}

	color_offset_ = offset;
	color_stride_ = stride;
	upload(0, size_);
} BSTONE_END_FUNC_CATCH_ALL_THROW_NESTED

void D3d9R3rBufferImpl::upload(int offset, int size)
{
	void* bytes = nullptr;
	const UINT d3d9_offset = static_cast<UINT>(offset);
	const UINT d3d9_size = static_cast<UINT>(size);

	if (type_ == R3rBufferType::index)
	{
		d3d9_r3r_ensure(index_buffer_->Lock(d3d9_offset, d3d9_size, &bytes, 0), "IDirect3DIndexBuffer9::Lock");
		std::memcpy(bytes, &data_[static_cast<size_t>(offset)], static_cast<size_t>(size));
		d3d9_r3r_ensure(index_buffer_->Unlock(), "IDirect3DIndexBuffer9::Unlock");
	}
	else
	{
		d3d9_r3r_ensure(vertex_buffer_->Lock(d3d9_offset, d3d9_size, &bytes, 0), "IDirect3DVertexBuffer9::Lock");
		std::memcpy(bytes, &data_[static_cast<size_t>(offset)], static_cast<size_t>(size));
		swap_colors(offset, size, static_cast<unsigned char*>(bytes));
		d3d9_r3r_ensure(vertex_buffer_->Unlock(), "IDirect3DVertexBuffer9::Unlock");
	}
}

void D3d9R3rBufferImpl::swap_colors(int offset, int size, unsigned char* bytes) const
{
	if (color_stride_ <= 0)
	{
		return;
	}

	const auto copy_byte = [this, offset, size, bytes](int dst_position, int src_position)
	{
		if (dst_position >= offset && dst_position < offset + size)
		{
			bytes[dst_position - offset] = data_[static_cast<size_t>(src_position)];
		}
	};

	const int first_vertex = offset / color_stride_;

	for (int position = first_vertex * color_stride_ + color_offset_;
		position < offset + size && position + 4 <= size_;
		position += color_stride_)
	{
		copy_byte(position + 0, position + 2);
		copy_byte(position + 2, position + 0);
	}
}

} // namespace

// ==========================================================================
D3d9R3rBufferUPtr make_d3d9_r3r_buffer(IDirect3DDevice9& device, const R3rBufferInitParam& param)
{
	return std::make_unique<D3d9R3rBufferImpl>(device, param);
}

} // namespace bstone
