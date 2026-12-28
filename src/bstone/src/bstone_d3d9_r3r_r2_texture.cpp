/*
BStone: Unofficial source port of Blake Stone: Aliens of Gold and Blake Stone: Planet Strike
Copyright (c) 2026 Boris I. Bendovsky (bibendovsky@hotmail.com) and Contributors
SPDX-License-Identifier: MIT
*/

// Direct3D 9 3D renderer: 2D texture

#include "bstone_d3d9_r3r_r2_texture.h"
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include "bstone_exception.h"
#include "bstone_fixed_pool_resource.h"
#include "bstone_r3r_limits.h"

// ==========================================================================
namespace bstone {

IDirect3DTexture9* D3d9R3rR2Texture::get_d3d9_texture() const noexcept
{
	return do_get_d3d9_texture();
}

// ==========================================================================
namespace {

class D3d9R3rR2TextureImpl final : public D3d9R3rR2Texture
{
public:
	D3d9R3rR2TextureImpl(
		IDirect3DDevice9& device,
		const R3rDeviceFeatures& device_features,
		const R3rR2TextureInitParam& param);
	~D3d9R3rR2TextureImpl() override = default;

	void* operator new(size_t size);
	void operator delete(void* ptr);

private:
	void do_update(const R3rR2TextureUpdateParam& param) override;
	void do_generate_mipmaps() override;
	IDirect3DTexture9* do_get_d3d9_texture() const noexcept override;

private:
	using MemoryPool = FixedPoolResource<D3d9R3rR2TextureImpl, R3rLimits::max_textures()>;

private:
	static MemoryPool memory_pool_;

private:
	int width_{};
	int height_{};
	int mip_count_{};
	D3d9R3rComPtr<IDirect3DTexture9> texture_{};
};

// --------------------------------------------------------------------------

D3d9R3rR2TextureImpl::MemoryPool D3d9R3rR2TextureImpl::memory_pool_{};

// --------------------------------------------------------------------------

D3d9R3rR2TextureImpl::D3d9R3rR2TextureImpl(
	IDirect3DDevice9& device,
	const R3rDeviceFeatures& device_features,
	const R3rR2TextureInitParam& param)
try
	:
	width_{param.width},
	height_{param.height},
	mip_count_{param.mipmap_count}
{
	if (width_ <= 0 || width_ > device_features.max_texture_dimension)
	{
		BSTONE_THROW_STATIC_SOURCE("Width out of range.");
	}

	if (height_ <= 0 || height_ > device_features.max_texture_dimension)
	{
		BSTONE_THROW_STATIC_SOURCE("Height out of range.");
	}

	if (mip_count_ < 1 || mip_count_ > R3rLimits::max_mipmap_count())
	{
		BSTONE_THROW_STATIC_SOURCE("Mipmap count out of range.");
	}

	if (param.pixel_format != R3rPixelFormat::rgba_8_unorm)
	{
		BSTONE_THROW_STATIC_SOURCE("Unknown pixel format.");
	}

	IDirect3DTexture9* texture = nullptr;
	d3d9_r3r_ensure(
		device.CreateTexture(
			static_cast<UINT>(width_),
			static_cast<UINT>(height_),
			static_cast<UINT>(mip_count_),
			0,
			D3DFMT_A8R8G8B8,
			D3DPOOL_MANAGED,
			&texture,
			nullptr),
		"CreateTexture");
	texture_.reset(texture);
} BSTONE_END_FUNC_CATCH_ALL_THROW_NESTED

void* D3d9R3rR2TextureImpl::operator new(size_t size)
try {
	return memory_pool_.allocate(static_cast<intptr_t>(size));
} BSTONE_END_FUNC_CATCH_ALL_THROW_NESTED

void D3d9R3rR2TextureImpl::operator delete(void* ptr)
{
	memory_pool_.deallocate(ptr);
}

void D3d9R3rR2TextureImpl::do_update(const R3rR2TextureUpdateParam& param)
try {
	if (param.image == nullptr)
	{
		BSTONE_THROW_STATIC_SOURCE("Null image data.");
	}

	if (param.mipmap_level < 0 || param.mipmap_level >= mip_count_)
	{
		BSTONE_THROW_STATIC_SOURCE("Mip level out of range.");
	}

	const UINT level = static_cast<UINT>(param.mipmap_level);
	const int mip_width = std::max(width_ >> param.mipmap_level, 1);
	const int mip_height = std::max(height_ >> param.mipmap_level, 1);

	D3DLOCKED_RECT locked_rect{};
	d3d9_r3r_ensure(texture_->LockRect(level, &locked_rect, nullptr, 0), "LockRect");

	const unsigned char* src = static_cast<const unsigned char*>(param.image);

	for (int y = 0; y < mip_height; ++y)
	{
		unsigned char* dst = static_cast<unsigned char*>(locked_rect.pBits) + static_cast<intptr_t>(y) * locked_rect.Pitch;

		for (int x = 0; x < mip_width; ++x)
		{
			// RGBA -> BGRA
			dst[0] = src[2];
			dst[1] = src[1];
			dst[2] = src[0];
			dst[3] = src[3];
			src += 4;
			dst += 4;
		}
	}

	d3d9_r3r_ensure(texture_->UnlockRect(level), "UnlockRect");
} BSTONE_END_FUNC_CATCH_ALL_THROW_NESTED

void D3d9R3rR2TextureImpl::do_generate_mipmaps()
{
	// The texture manager builds mipmaps, because the renderer reports no support for it.
	BSTONE_THROW_STATIC_SOURCE("Mipmap generation not supported.");
}

IDirect3DTexture9* D3d9R3rR2TextureImpl::do_get_d3d9_texture() const noexcept
{
	return texture_.get();
}

} // namespace

// ==========================================================================
D3d9R3rR2TextureUPtr make_d3d9_r3r_r2_texture(
	IDirect3DDevice9& device,
	const R3rDeviceFeatures& device_features,
	const R3rR2TextureInitParam& param)
{
	return std::make_unique<D3d9R3rR2TextureImpl>(device, device_features, param);
}

} // namespace bstone
