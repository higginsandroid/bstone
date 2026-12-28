/*
BStone: Unofficial source port of Blake Stone: Aliens of Gold and Blake Stone: Planet Strike
Copyright (c) 2026 Boris I. Bendovsky (bibendovsky@hotmail.com) and Contributors
SPDX-License-Identifier: MIT
*/

// Direct3D 9 3D renderer: 2D texture

#ifndef BSTONE_D3D9_R3R_R2_TEXTURE_INCLUDED
#define BSTONE_D3D9_R3R_R2_TEXTURE_INCLUDED

#include <memory>
#include "bstone_r3r_r2_texture.h"
#include "bstone_d3d9_r3r_common.h"

namespace bstone {

class D3d9R3rR2Texture : public R3rR2Texture
{
public:
	D3d9R3rR2Texture() = default;
	~D3d9R3rR2Texture() override = default;

	IDirect3DTexture9* get_d3d9_texture() const noexcept;

private:
	virtual IDirect3DTexture9* do_get_d3d9_texture() const noexcept = 0;
};

using D3d9R3rR2TextureUPtr = std::unique_ptr<D3d9R3rR2Texture>;

D3d9R3rR2TextureUPtr make_d3d9_r3r_r2_texture(
	IDirect3DDevice9& device,
	const R3rDeviceFeatures& device_features,
	const R3rR2TextureInitParam& param);

} // namespace bstone

#endif // BSTONE_D3D9_R3R_R2_TEXTURE_INCLUDED
