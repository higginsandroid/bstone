/*
BStone: Unofficial source port of Blake Stone: Aliens of Gold and Blake Stone: Planet Strike
Copyright (c) 2026 Boris I. Bendovsky (bibendovsky@hotmail.com) and Contributors
SPDX-License-Identifier: MIT
*/

// Direct3D 9 3D renderer: Main

/*
Uses only the fixed-function pipeline, so that tools which capture it (like RTX Remix) understand the scene.

Differences from the other 3D renderers:
- There is no distance shading, unless RTX Remix is switched off. It is done by a fragment shader in the other renderers.
- Depth writes are off whenever the depth test is off, as Direct3D 9 does internally.
  RTX Remix looks at the render state itself to tell the user interface from the scene.
*/

#include "bstone_d3d9_r3r.h"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "bstone_assert.h"
#include "bstone_exception.h"
#include "bstone_hw_shader_registry.h"
#include "bstone_r3r_cmd_buffer.h"
#include "bstone_r3r_limits.h"
#include "bstone_shared_library.h"
#include "bstone_single_pool_resource.h"
#include "bstone_sys_window_sdl2.h"
#include "bstone_utility.h"
#include "bstone_d3d9_r3r_buffer.h"
#include "bstone_d3d9_r3r_common.h"
#include "bstone_d3d9_r3r_r2_texture.h"
#include "bstone_d3d9_r3r_sampler.h"
#include "bstone_d3d9_r3r_shader.h"
#include "bstone_d3d9_r3r_vertex_input.h"
#ifdef _WIN64
#define REMIX_WINAPI_NO_LIBRARY_LOADER
#include <remix/remix_c.h>
#endif

// ==========================================================================

namespace bstone {

namespace {

class D3d9R3rImpl final : public R3r
{
public:
	D3d9R3rImpl(sys::VideoMgr& video_mgr, sys::WindowMgr& window_mgr, const R3rInitParam& param);
	~D3d9R3rImpl() override = default;

	void* operator new(size_t size);
	void operator delete(void* ptr);

private:
	R3rType do_get_type() const noexcept override;
	StringView do_get_name() const noexcept override;
	StringView do_get_description() const noexcept override;

	const R3rDeviceFeatures& do_get_device_features() const noexcept override;
	const R3rDeviceInfo& do_get_device_info() const noexcept override;

	void do_enable_checking_api_calls_for_errors(bool is_enable) override;

	sys::Window& do_get_window() const noexcept override;
	void do_handle_resize(sys::WindowSize new_size) override;

	bool do_get_vsync() const noexcept override;
	void do_enable_vsync(bool is_enabled) override;

	void do_set_anti_aliasing(R3rAaType aa_type, int aa_value) override;

	void do_read_pixels(
		sys::PixelFormat pixel_format,
		void* buffer,
		bool& is_flipped_vertically) override;

	void do_present() override;

	R3rBufferUPtr do_create_buffer(const R3rBufferInitParam& param) override;
	R3rR2TextureUPtr do_create_r2_texture(const R3rR2TextureInitParam& param) override;
	R3rSamplerUPtr do_create_sampler(const R3rSamplerInitParam& param) override;
	R3rVertexInputUPtr do_create_vertex_input(const R3rCreateVertexInputParam& param) override;
	R3rShaderUPtr do_create_shader(const R3rShaderInitParam& param) override;
	R3rShaderStageUPtr do_create_shader_stage(const R3rShaderStageInitParam& param) override;

	void do_set_lamps(Span<const R3rLamp> lamps) override;
	void do_set_haze(float density) override;
	void do_enable_rtx(bool is_enabled) override;
#ifdef _WIN64
	void do_set_glass(Span<const R3rGlass> glass) override;
	void do_set_strong_motion_blur(bool is_strong) override;
#endif
	void do_submit_commands(Span<R3rCmdBuffer*> command_buffers) override;
	void do_wait_for_device() override;

private:
	using MemoryPool = SinglePoolResource<D3d9R3rImpl>;
	using Direct3DCreate9Func = IDirect3D9* (WINAPI*)(UINT sdk_version);

	struct DrawState
	{
		R3rViewport viewport;
		bool is_culling_enabled;
		bool is_depth_test_enabled;
		bool is_depth_write_enabled;
		bool is_blending_enabled;
		R3rBlendingFunc blending_func;
		R3rMat4 model_matrix;
		R3rMat4 view_matrix;
		R3rMat4 projection_matrix;
		const D3d9R3rR2Texture* r2_texture;
		const R3rSampler* sampler;
		const D3d9R3rVertexInput* vertex_input;
	};

#ifdef _WIN64
	// A light for the API of RTX Remix.
	struct FixedLight
	{
		D3DLIGHT9 light;
		float haze_glow;
	};

	struct GlassInstance
	{
		remixapi_MeshHandle mesh;
		R3rMat4 model_matrix;
	};
#endif

private:
	static MemoryPool memory_pool_;

private:
	sys::Logger& logger_;
	sys::WindowMgr& window_mgr_;

	R3rDeviceFeatures device_features_{};
	R3rDeviceInfo device_info_{};
	std::string device_name_{};
	std::string device_version_{};

	// The order matters: the device has to be destroyed first and the library last.
	SharedLibrary library_{};
	sys::WindowUPtr window_{};
	D3d9R3rComPtr<IDirect3D9> d3d9_{};
	D3d9R3rComPtr<IDirect3DDevice9> device_{};

	D3DCAPS9 caps_{};
	D3DPRESENT_PARAMETERS present_parameters_{};
	bool is_device_lost_{};
	DrawState draw_state_{};
	std::vector<D3DLIGHT9> lamps_{};
	bool are_lamps_sent_{true};
#ifdef _WIN64
	remixapi_Interface remix_{}; // Empty without RTX Remix.
	int remix_dust_opacity_{-1}; // In percent.
	bool is_motion_blur_strong_{};
	std::vector<FixedLight> fixed_lights_{};
	std::vector<FixedLight> sent_fixed_lights_{}; // In this frame.
	std::vector<FixedLight> last_fixed_lights_{}; // In the last frame.
	std::unordered_map<int, remixapi_MeshHandle> glass_meshes_{};
	std::vector<GlassInstance> glass_{}; // To send in this frame.
#endif
	float haze_density_{};

	// Distance shading. The names are the ones of the shader variables.
	bool is_rtx_enabled_{true};
	std::int32_t shading_mode_{};
	float shade_max_{};
	float normal_shade_{};
	float height_numerator_{};
	float extra_lighting_{};
	R3rVec2 view_direction_{};
	R3rVec2 view_position_{};
	std::map<std::pair<float, float>, D3d9R3rR2TextureUPtr> shading_textures_{};

private:
	void initialize_window();
	void initialize_d3d9();
	void initialize_device_info();
	void initialize_present_parameters(const R3rInitParam& param);
	void initialize_device();
	void initialize_device_features();
#ifdef _WIN64
	void initialize_remix();
	void send_fixed_lights();
	remixapi_MaterialHandle create_glass_material(bool is_water);
	remixapi_MeshHandle create_glass_mesh(const R3rGlass& glass);
	void send_glass();
#endif

	bool is_msaa_supported(int sample_count) const;
	D3DMULTISAMPLE_TYPE choose_msaa(R3rAaType aa_type, int aa_value) const;

	void set_default_device_state();
	void reset_device();
	bool restore_lost_device();

	void submit_command_buffer(R3rCmdBuffer& command_buffer);
	void submit_clear(const R3rClearCmd& command);
	void submit_set_mat4_uniform(const R3rSetMat4UniformCmd& command);
	void submit_set_float32_uniform(const R3rSetFloat32UniformCmd& command);
	void submit_draw_indexed(const R3rDrawIndexedCmd& command);

	D3DVIEWPORT9 make_d3d9_viewport() const;
	void apply_transforms(const D3DVIEWPORT9& d3d9_viewport);
	void apply_render_states();
	void send_lamps(int min_vertex, int vertex_count, int first_index);
	void apply_sampler_state();
	void apply_shading();
	const D3d9R3rR2Texture& get_shading_texture();

	static D3DBLEND map_blending_factor(R3rBlendingFactor factor);
	static D3DTEXTUREFILTERTYPE map_filter(R3rFilterType filter);
	static D3DTEXTUREFILTERTYPE map_mipmap_mode(R3rMipmapMode mipmap_mode);
	static D3DTEXTUREADDRESS map_address_mode(R3rAddressMode address_mode);
	static D3DMATRIX make_d3d9_matrix(const R3rMat4& matrix);
};

// --------------------------------------------------------------------------

D3d9R3rImpl::MemoryPool D3d9R3rImpl::memory_pool_{};

// --------------------------------------------------------------------------

D3d9R3rImpl::D3d9R3rImpl(sys::VideoMgr& video_mgr, sys::WindowMgr& window_mgr, const R3rInitParam& param)
try
	:
	logger_(video_mgr.get_logger()),
	window_mgr_(window_mgr)
{
	BSTONE_ASSERT(param.renderer_type == R3rType::d3d9);

	initialize_window();
	initialize_d3d9();
	initialize_device_info();
	initialize_present_parameters(param);
	initialize_device();
	initialize_device_features();
	set_default_device_state();
} BSTONE_END_FUNC_CATCH_ALL_THROW_NESTED

void* D3d9R3rImpl::operator new(size_t size)
try {
	return memory_pool_.allocate(static_cast<intptr_t>(size));
} BSTONE_END_FUNC_CATCH_ALL_THROW_NESTED

void D3d9R3rImpl::operator delete(void* ptr)
{
	memory_pool_.deallocate(ptr);
}

R3rType D3d9R3rImpl::do_get_type() const noexcept
{
	return R3rType::d3d9;
}

StringView D3d9R3rImpl::do_get_name() const noexcept
{
	return "D3D9";
}

StringView D3d9R3rImpl::do_get_description() const noexcept
{
	return "Direct3D 9";
}

const R3rDeviceFeatures& D3d9R3rImpl::do_get_device_features() const noexcept
{
	return device_features_;
}

const R3rDeviceInfo& D3d9R3rImpl::do_get_device_info() const noexcept
{
	return device_info_;
}

void D3d9R3rImpl::do_enable_checking_api_calls_for_errors(bool is_enable)
{
	// Errors are always checked.
	maybe_unused(is_enable);
}

sys::Window& D3d9R3rImpl::do_get_window() const noexcept
{
	return *window_;
}

void D3d9R3rImpl::do_handle_resize(sys::WindowSize new_size)
try {
	if (new_size.width < R3rLimits::min_viewport_width() ||
		new_size.width > device_features_.max_viewport_width ||
		new_size.height < R3rLimits::min_viewport_height() ||
		new_size.height > device_features_.max_viewport_height)
	{
		BSTONE_THROW_STATIC_SOURCE("Invalid size.");
	}

	const UINT width = static_cast<UINT>(new_size.width);
	const UINT height = static_cast<UINT>(new_size.height);

	if (present_parameters_.BackBufferWidth == width && present_parameters_.BackBufferHeight == height)
	{
		return;
	}

	present_parameters_.BackBufferWidth = width;
	present_parameters_.BackBufferHeight = height;
	reset_device();
} BSTONE_END_FUNC_CATCH_ALL_THROW_NESTED

bool D3d9R3rImpl::do_get_vsync() const noexcept
{
	return present_parameters_.PresentationInterval == D3DPRESENT_INTERVAL_ONE;
}

void D3d9R3rImpl::do_enable_vsync(bool is_enabled)
{
	if (is_enabled == do_get_vsync())
	{
		return;
	}

	present_parameters_.PresentationInterval = is_enabled ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;
	reset_device();
}

void D3d9R3rImpl::do_set_anti_aliasing(R3rAaType aa_type, int aa_value)
{
	const D3DMULTISAMPLE_TYPE multi_sample_type = choose_msaa(aa_type, aa_value);

	if (present_parameters_.MultiSampleType == multi_sample_type)
	{
		return;
	}

	present_parameters_.MultiSampleType = multi_sample_type;
	reset_device();
}

void D3d9R3rImpl::do_read_pixels(
	sys::PixelFormat pixel_format,
	void* buffer,
	bool& is_flipped_vertically)
{
	if (pixel_format != sys::PixelFormat::r8g8b8)
	{
		BSTONE_THROW_STATIC_SOURCE("Unsupported pixel format.");
	}

	if (is_device_lost_)
	{
		BSTONE_THROW_STATIC_SOURCE("Device lost.");
	}

	is_flipped_vertically = false;

	const UINT width = present_parameters_.BackBufferWidth;
	const UINT height = present_parameters_.BackBufferHeight;
	const D3DFORMAT format = present_parameters_.BackBufferFormat;

	IDirect3DSurface9* surface = nullptr;
	d3d9_r3r_ensure(device_->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &surface), "GetBackBuffer");
	D3d9R3rComPtr<IDirect3DSurface9> source{surface};

	if (present_parameters_.MultiSampleType != D3DMULTISAMPLE_NONE)
	{
		surface = nullptr;
		d3d9_r3r_ensure(
			device_->CreateRenderTarget(width, height, format, D3DMULTISAMPLE_NONE, 0, FALSE, &surface, nullptr),
			"CreateRenderTarget");
		D3d9R3rComPtr<IDirect3DSurface9> resolved{surface};
		d3d9_r3r_ensure(
			device_->StretchRect(source.get(), nullptr, resolved.get(), nullptr, D3DTEXF_NONE),
			"StretchRect");
		source = std::move(resolved);
	}

	surface = nullptr;
	d3d9_r3r_ensure(
		device_->CreateOffscreenPlainSurface(width, height, format, D3DPOOL_SYSTEMMEM, &surface, nullptr),
		"CreateOffscreenPlainSurface");
	const D3d9R3rComPtr<IDirect3DSurface9> destination{surface};
	d3d9_r3r_ensure(device_->GetRenderTargetData(source.get(), destination.get()), "GetRenderTargetData");

	D3DLOCKED_RECT locked_rect{};
	d3d9_r3r_ensure(destination->LockRect(&locked_rect, nullptr, D3DLOCK_READONLY), "LockRect");

	const intptr_t dst_pitch = (static_cast<intptr_t>(width) * 3 + 3) / 4 * 4;

	for (UINT y = 0; y < height; ++y)
	{
		const unsigned char* src =
			static_cast<const unsigned char*>(locked_rect.pBits) + static_cast<intptr_t>(y) * locked_rect.Pitch;
		unsigned char* dst = static_cast<unsigned char*>(buffer) + static_cast<intptr_t>(y) * dst_pitch;

		for (UINT x = 0; x < width; ++x)
		{
			// BGRX -> RGB
			dst[0] = src[2];
			dst[1] = src[1];
			dst[2] = src[0];
			src += 4;
			dst += 3;
		}
	}

	d3d9_r3r_ensure(destination->UnlockRect(), "UnlockRect");
}

void D3d9R3rImpl::do_present()
{
#ifdef _WIN64
	last_fixed_lights_.swap(sent_fixed_lights_);
	sent_fixed_lights_.clear();
#endif

	if (is_device_lost_)
	{
		return;
	}

	const HRESULT result = device_->Present(nullptr, nullptr, nullptr, nullptr);

	if (result == D3DERR_DEVICELOST)
	{
		is_device_lost_ = true;
		return;
	}

	d3d9_r3r_ensure(result, "Present");
}

R3rBufferUPtr D3d9R3rImpl::do_create_buffer(const R3rBufferInitParam& param)
{
	return make_d3d9_r3r_buffer(*device_, param);
}

R3rR2TextureUPtr D3d9R3rImpl::do_create_r2_texture(const R3rR2TextureInitParam& param)
{
	return make_d3d9_r3r_r2_texture(*device_, device_features_, param);
}

R3rSamplerUPtr D3d9R3rImpl::do_create_sampler(const R3rSamplerInitParam& param)
{
	return make_d3d9_r3r_sampler(param);
}

R3rVertexInputUPtr D3d9R3rImpl::do_create_vertex_input(const R3rCreateVertexInputParam& param)
{
	return make_d3d9_r3r_vertex_input(*device_, device_features_, param);
}

R3rShaderUPtr D3d9R3rImpl::do_create_shader(const R3rShaderInitParam& param)
{
	return make_d3d9_r3r_shader(param);
}

R3rShaderStageUPtr D3d9R3rImpl::do_create_shader_stage(const R3rShaderStageInitParam& param)
{
	return make_d3d9_r3r_shader_stage(param);
}

void D3d9R3rImpl::do_set_lamps(Span<const R3rLamp> lamps)
{
	// A lamp shines evenly downward, because a light in all directions burns out the ceiling.
	// A weaker light near the floor shines upward. It stands in for the light which a real room sends back,
	// because the dark floor textures reflect too little and leave the ceiling black.
	constexpr float up_height = 0.1F;
	constexpr float up_brightness = 0.5F;

	lamps_.clear();
#ifdef _WIN64
	fixed_lights_.clear();
#endif

	for (const R3rLamp& lamp : lamps)
	{
		const R3rVec3& position = lamp.position;
		const R3rVec3& color = lamp.color;

		const auto add_light = [this, &lamp](const D3DLIGHT9& light, float haze_glow)
		{
#ifdef _WIN64
			// Only the API of RTX Remix can dim the glow of a light in haze.
			if (lamp.haze_glow < 1.0F && remix_.DrawLightInstance != nullptr)
			{
				fixed_lights_.emplace_back(FixedLight{light, haze_glow});
				return;
			}
#endif

			lamps_.emplace_back(light);
		};

		D3DLIGHT9 light{};
		light.Type = D3DLIGHT_SPOT;
		light.Diffuse = D3DCOLORVALUE{color[0], color[1], color[2], 1.0F};
		light.Position = D3DVECTOR{position[0], position[1], position[2]};
		light.Direction = D3DVECTOR{0.0F, 0.0F, -1.0F};
		light.Range = 100.0F; // Longer than the map's diagonal.
		light.Attenuation2 = 1.0F;
		light.Phi = 3.14159265F;
		light.Theta = 2.94F; // Softens only the edge.

		if (lamp.is_all_around)
		{
			light.Type = D3DLIGHT_POINT;
			add_light(light, lamp.haze_glow);
			continue;
		}

		add_light(light, lamp.haze_glow);

		light.Diffuse.r *= up_brightness;
		light.Diffuse.g *= up_brightness;
		light.Diffuse.b *= up_brightness;
		light.Position.z = up_height;
		light.Direction.z = 1.0F;
		add_light(light, 0.0F); // Nothing to see there that could glow.
	}

	are_lamps_sent_ = false;
}

void D3d9R3rImpl::do_set_haze(float density)
{
	haze_density_ = density;

#ifdef _WIN64
	// The dust of RTX Remix doesn't depend on the haze, so fade it along. The clean rooms have none.
	constexpr float percent_per_density = 14000.0F; // Tripled opacity in the thickest haze.
	const int dust_opacity = static_cast<int>(density * percent_per_density);

	if (remix_.SetConfigVariable != nullptr && dust_opacity != remix_dust_opacity_)
	{
		remix_dust_opacity_ = dust_opacity;
		remix_.SetConfigVariable("rtx.dust.opacity", std::to_string(dust_opacity / 100.0F).c_str());
	}
#endif
}

void D3d9R3rImpl::do_enable_rtx(bool is_enabled)
{
	is_rtx_enabled_ = is_enabled;

#ifdef _WIN64
	if (remix_.SetConfigVariable != nullptr)
	{
		remix_.SetConfigVariable("rtx.enableRaytracing", is_enabled ? "True" : "False");
	}
#endif
}

#ifdef _WIN64
void D3d9R3rImpl::do_set_glass(Span<const R3rGlass> glass)
{
	glass_.clear();

	if (remix_.DrawInstance == nullptr)
	{
		return;
	}

	for (const R3rGlass& item : glass)
	{
		if (glass_meshes_.find(item.id) == glass_meshes_.cend())
		{
			glass_meshes_[item.id] = create_glass_mesh(item);
		}

		const remixapi_MeshHandle mesh = glass_meshes_[item.id];

		if (mesh != nullptr)
		{
			glass_.emplace_back(GlassInstance{mesh, item.model_matrix});
		}
	}
}

void D3d9R3rImpl::do_set_strong_motion_blur(bool is_strong)
{
	if (remix_.SetConfigVariable == nullptr || is_strong == is_motion_blur_strong_)
	{
		return;
	}

	is_motion_blur_strong_ = is_strong;

	// shortcut: goes back to the defaults of RTX Remix, as its API can't read the values. Add cvars if someone changes them.
	remix_.SetConfigVariable("rtx.postfx.exposureFraction", is_strong ? "1.5" : "0.4");
	remix_.SetConfigVariable("rtx.postfx.blurDiameterFraction", is_strong ? "0.2" : "0.02");
	remix_.SetConfigVariable("rtx.postfx.motionBlurSampleCount", is_strong ? "10" : "4");
}
#endif

void D3d9R3rImpl::do_submit_commands(Span<R3rCmdBuffer*> command_buffers)
{
	if (!restore_lost_device())
	{
		return;
	}

	d3d9_r3r_ensure(device_->BeginScene(), "BeginScene");

	for (R3rCmdBuffer* const command_buffer : command_buffers)
	{
		if (command_buffer->is_enabled())
		{
			submit_command_buffer(*command_buffer);
		}
	}

	d3d9_r3r_ensure(device_->EndScene(), "EndScene");
}

void D3d9R3rImpl::do_wait_for_device()
{
	// Direct3D 9 keeps resources alive while the device uses them.
}

void D3d9R3rImpl::initialize_window()
{
	sys::WindowInitParam param{};
	param.x = sys::WindowOffset::make_centered();
	param.y = sys::WindowOffset::make_centered();
	param.width = R3rLimits::min_viewport_width();
	param.height = R3rLimits::min_viewport_height();
	param.rounded_corner_type = sys::WindowRoundedCornerType::none;
	param.fullscreen_type = sys::WindowFullscreenType::none;
	param.renderer_type = sys::WindowRendererType::none;

	window_ = window_mgr_.make_window(param);
}

void D3d9R3rImpl::initialize_d3d9()
{
	// Load the library by its bare name to pick up a replacement located next to the executable.
	library_.open("d3d9.dll");

	const auto direct_3d_create_9 = library_.find_symbol<Direct3DCreate9Func>("Direct3DCreate9");

	if (direct_3d_create_9 == nullptr)
	{
		BSTONE_THROW_STATIC_SOURCE("Direct3DCreate9 not found.");
	}

	d3d9_.reset(direct_3d_create_9(D3D_SDK_VERSION));

	if (d3d9_ == nullptr)
	{
		BSTONE_THROW_STATIC_SOURCE("Direct3DCreate9 failed.");
	}

	d3d9_r3r_ensure(d3d9_->GetDeviceCaps(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, &caps_), "GetDeviceCaps");
}

void D3d9R3rImpl::initialize_device_info()
{
	D3DADAPTER_IDENTIFIER9 identifier{};
	d3d9_r3r_ensure(d3d9_->GetAdapterIdentifier(D3DADAPTER_DEFAULT, 0, &identifier), "GetAdapterIdentifier");

	device_name_ = identifier.Description;
	device_version_ =
		std::to_string(HIWORD(identifier.DriverVersion.HighPart)) + '.' +
		std::to_string(LOWORD(identifier.DriverVersion.HighPart)) + '.' +
		std::to_string(HIWORD(identifier.DriverVersion.LowPart)) + '.' +
		std::to_string(LOWORD(identifier.DriverVersion.LowPart));

	switch (identifier.VendorId)
	{
		case 0x1002: device_info_.vendor = "AMD"; break;
		case 0x10DE: device_info_.vendor = "NVIDIA"; break;
		case 0x8086: device_info_.vendor = "Intel"; break;
		default: device_info_.vendor = "Unknown"; break;
	}

	device_info_.name = device_name_.c_str();
	device_info_.version = device_version_.c_str();
}

void D3d9R3rImpl::initialize_present_parameters(const R3rInitParam& param)
{
	// The window handles full screen modes by itself.
	present_parameters_.Windowed = TRUE;
	present_parameters_.hDeviceWindow = static_cast<HWND>(
		static_cast<const sys::Sdl2WindowInternal&>(*window_).get_native_handle());
	present_parameters_.SwapEffect = D3DSWAPEFFECT_DISCARD;
	present_parameters_.BackBufferCount = 1;
	present_parameters_.BackBufferFormat = D3DFMT_X8R8G8B8;
	present_parameters_.BackBufferWidth = static_cast<UINT>(R3rLimits::min_viewport_width());
	present_parameters_.BackBufferHeight = static_cast<UINT>(R3rLimits::min_viewport_height());
	present_parameters_.EnableAutoDepthStencil = TRUE;
	present_parameters_.AutoDepthStencilFormat = D3DFMT_D24X8;
	present_parameters_.MultiSampleType = choose_msaa(param.aa_type, param.aa_value);
	present_parameters_.PresentationInterval =
		param.is_vsync ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;
}

void D3d9R3rImpl::initialize_device()
{
	const bool has_hardware_vertex_processing = (caps_.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) != 0;

	const DWORD flags =
		D3DCREATE_FPU_PRESERVE |
		(has_hardware_vertex_processing ? D3DCREATE_HARDWARE_VERTEXPROCESSING : D3DCREATE_SOFTWARE_VERTEXPROCESSING);

	IDirect3DDevice9* device = nullptr;
	d3d9_r3r_ensure(
		d3d9_->CreateDevice(
			D3DADAPTER_DEFAULT,
			D3DDEVTYPE_HAL,
			present_parameters_.hDeviceWindow,
			flags,
			&present_parameters_,
			&device),
		"CreateDevice");
	device_.reset(device);

#ifdef _WIN64
	initialize_remix();
#endif
}

#ifdef _WIN64
void D3d9R3rImpl::initialize_remix()
{
	const auto initialize_library =
		library_.find_symbol<PFN_remixapi_InitializeLibrary>("remixapi_InitializeLibrary");

	if (initialize_library == nullptr)
	{
		return;
	}

	remixapi_InitializeLibraryInfo info{};
	info.sType = REMIXAPI_STRUCT_TYPE_INITIALIZE_LIBRARY_INFO;
	info.version = REMIXAPI_VERSION_MAKE(REMIXAPI_VERSION_MAJOR, REMIXAPI_VERSION_MINOR, REMIXAPI_VERSION_PATCH);

	auto result = initialize_library(&info, &remix_);

	if (result == REMIXAPI_ERROR_CODE_SUCCESS)
	{
		const auto get_ref_count = [this]()
		{
			d3d9_->AddRef();
			return d3d9_->Release();
		};

		const auto ref_count = get_ref_count();
		result = remix_.dxvk_RegisterD3D9Device(static_cast<IDirect3DDevice9Ex*>(device_.get()));

		// The registration keeps a reference which nothing releases.
		if (get_ref_count() > ref_count)
		{
			d3d9_->Release();
		}
	}

	if (result != REMIXAPI_ERROR_CODE_SUCCESS)
	{
		remix_ = remixapi_Interface{};
		logger_.log_warning("[D3D9] RTX Remix API is not available. All lights will glow in haze.");
	}

	// The settings that the player saves in RTX Remix could hold it switched off.
	do_enable_rtx(true);
}

remixapi_MaterialHandle D3d9R3rImpl::create_glass_material(bool is_water)
{
	remixapi_MaterialInfoTranslucentEXT translucent{};
	translucent.sType = REMIXAPI_STRUCT_TYPE_MATERIAL_INFO_TRANSLUCENT_EXT;
	translucent.refractiveIndex = is_water ? 1.33F : 1.5F;
	translucent.transmittanceColor = is_water ? remixapi_Float3D{0.75F, 0.9F, 1.0F} : remixapi_Float3D{0.9F, 0.95F, 1.0F};
	translucent.transmittanceMeasurementDistance = 0.25F; // In tiles.

	remixapi_MaterialInfo info{};
	info.sType = REMIXAPI_STRUCT_TYPE_MATERIAL_INFO;
	info.pNext = &translucent;
	info.hash = is_water ? 2 : 1;

	remixapi_MaterialHandle handle{};
	remix_.CreateMaterial(&info, &handle);
	return handle;
}

remixapi_MeshHandle D3d9R3rImpl::create_glass_mesh(const R3rGlass& glass)
{
	static constexpr int segment_count = 48;
	static constexpr float pi = 3.14159265F;
	static constexpr float water_flatness = 0.35F; // A round body of water would turn the view behind it around.
	static constexpr float water_ripple = 0.08F;

	const int ring_count = static_cast<int>(glass.slices.get_size());

	const auto get_position = [&glass](int ring, int segment)
	{
		const R3rVec3& slice = glass.slices[ring];
		const float angle = 2.0F * pi * static_cast<float>(segment) / segment_count;
		float radius = slice[1];
		float flatness = 1.0F;
		float x = 0.0F;

		if (glass.is_water)
		{
			// The ripples differ between the pictures, so they move with the animation.
			const float phase = 40.0F * slice[2] + 2.0F * static_cast<float>(glass.id);
			radius *= 1.0F + water_ripple * std::sin(3.0F * angle + phase);
			flatness = water_flatness;
			x = -0.5F * water_flatness; // Behind the picture, which shows the outline and the drops.
		}

		return R3rVec3{x + flatness * radius * std::cos(angle), slice[0] + radius * std::sin(angle), slice[2]};
	};

	std::vector<remixapi_HardcodedVertex> vertices{};
	std::vector<std::uint32_t> indices{};

	for (int ring = 0; ring < ring_count; ++ring)
	{
		for (int segment = 0; segment <= segment_count; ++segment)
		{
			const R3rVec3 position = get_position(ring, segment);
			const R3rVec3 a0 = get_position(ring, segment - 1);
			const R3rVec3 a1 = get_position(ring, segment + 1);
			const R3rVec3 b0 = get_position(std::max(ring - 1, 0), segment);
			const R3rVec3 b1 = get_position(std::min(ring + 1, ring_count - 1), segment);
			const R3rVec3 a{a1[0] - a0[0], a1[1] - a0[1], a1[2] - a0[2]};
			const R3rVec3 b{b1[0] - b0[0], b1[1] - b0[1], b1[2] - b0[2]};
			R3rVec3 normal{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
			const float length = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);

			if (length > 1.0E-9F)
			{
				normal = R3rVec3{normal[0] / length, normal[1] / length, normal[2] / length};
			}
			else
			{
				// The tip at the bottom or at the top.
				normal = R3rVec3{0.0F, 0.0F, ring == 0 ? -1.0F : 1.0F};
			}

			remixapi_HardcodedVertex vertex{};
			std::copy(position.cbegin(), position.cend(), vertex.position);
			std::copy(normal.cbegin(), normal.cend(), vertex.normal);
			vertex.color = 0xFFFFFFFF;
			vertices.emplace_back(vertex);

			if (ring > 0 && segment > 0)
			{
				// Clockwise from outside. Otherwise the view starts at the back.
				const auto i11 = static_cast<std::uint32_t>(vertices.size() - 1);
				const std::uint32_t i10 = i11 - 1;
				const std::uint32_t i01 = i11 - (segment_count + 1);
				const std::uint32_t i00 = i01 - 1;
				indices.insert(indices.end(), {i00, i01, i11, i00, i11, i10});
			}
		}
	}

	remixapi_MeshInfoSurfaceTriangles surface{};
	surface.vertices_values = vertices.data();
	surface.vertices_count = vertices.size();
	surface.indices_values = indices.data();
	surface.indices_count = indices.size();
	surface.material = create_glass_material(glass.is_water);

	remixapi_MeshInfo info{};
	info.sType = REMIXAPI_STRUCT_TYPE_MESH_INFO;
	info.hash = static_cast<std::uint64_t>(glass.id);
	info.surfaces_values = &surface;
	info.surfaces_count = 1;

	remixapi_MeshHandle handle{};

	if (surface.material == nullptr || remix_.CreateMesh(&info, &handle) != REMIXAPI_ERROR_CODE_SUCCESS)
	{
		logger_.log_warning("[D3D9] Failed to create a glass shape for RTX Remix.");
		return nullptr;
	}

	return handle;
}

void D3d9R3rImpl::send_glass()
{
	// After the scene, which brings the camera, and before the 2D part, which ends the scene for RTX Remix.
	constexpr int perspective_44 = 15;

	if (draw_state_.projection_matrix[perspective_44] == 0.0F)
	{
		return;
	}

	for (const GlassInstance& item : glass_)
	{
		remixapi_InstanceInfo info{};
		info.sType = REMIXAPI_STRUCT_TYPE_INSTANCE_INFO;
		info.mesh = item.mesh;

		for (int row = 0; row < 3; ++row)
		{
			for (int column = 0; column < 4; ++column)
			{
				info.transform.matrix[row][column] = item.model_matrix[column * 4 + row];
			}
		}

		remix_.DrawInstance(&info);
	}

	glass_.clear();
}

void D3d9R3rImpl::send_fixed_lights()
{
	// The same light as RTX Remix makes of a Direct3D light, if `rtx.conf` has
	// this scale and leaves the `rtx.lightConversion` settings alone.
	constexpr float radius = 4.0F * 0.0041F; // Fixed radius times "rtx.sceneScale".
	constexpr float pi = 3.14159265F;
	constexpr float radiance_scale = 2.55F / (pi * radius * radius);

	for (std::size_t i = 0; i < fixed_lights_.size(); ++i)
	{
		const FixedLight& fixed_light = fixed_lights_[i];
		const D3DLIGHT9& light = fixed_light.light;
		const auto is_same = [&fixed_light](const FixedLight& other)
		{
			return std::memcmp(&fixed_light, &other, sizeof(FixedLight)) == 0;
		};

		// One light per tile and direction.
		const auto handle_value =
			1 +
			2 * (static_cast<std::uint64_t>(light.Position.y) * 1024 + static_cast<std::uint64_t>(light.Position.x)) +
			(light.Direction.z > 0.0F ? 1 : 0);
		auto handle = reinterpret_cast<remixapi_LightHandle>(handle_value);

		// Creating a light anew makes it noisy for a while, so keep it as long as it doesn't change.
		// But a light that was away has to be new, because RTX Remix has lost track of it.
		if (std::none_of(last_fixed_lights_.cbegin(), last_fixed_lights_.cend(), is_same))
		{
			remixapi_LightInfoSphereEXT sphere{};
			sphere.sType = REMIXAPI_STRUCT_TYPE_LIGHT_INFO_SPHERE_EXT;
			sphere.position = remixapi_Float3D{light.Position.x, light.Position.y, light.Position.z};
			sphere.radius = radius;
			sphere.shaping_hasvalue = 1;
			sphere.shaping_value.direction = remixapi_Float3D{0.0F, 0.0F, light.Direction.z};
			sphere.shaping_value.coneAngleDegrees = light.Phi * 0.5F * 180.0F / pi;
			sphere.shaping_value.coneSoftness = std::cos(light.Theta * 0.5F) - std::cos(light.Phi * 0.5F);
			sphere.volumetricRadianceScale = fixed_light.haze_glow;

			remixapi_LightInfo info{};
			info.sType = REMIXAPI_STRUCT_TYPE_LIGHT_INFO;
			info.pNext = &sphere;
			info.hash = handle_value;
			info.radiance = remixapi_Float3D{
				light.Diffuse.r * radiance_scale,
				light.Diffuse.g * radiance_scale,
				light.Diffuse.b * radiance_scale};
			remix_.CreateLight(&info, &handle);
		}

		remix_.DrawLightInstance(handle);
	}

	sent_fixed_lights_ = fixed_lights_;
}
#endif

void D3d9R3rImpl::initialize_device_features()
{
	device_features_.is_vsync_available = true;
	device_features_.is_vsync_requires_restart = false;

	device_features_.max_texture_dimension = static_cast<int>(std::min(caps_.MaxTextureWidth, caps_.MaxTextureHeight));

	// Direct3D 9 has no viewport limits. A back buffer is limited like a texture.
	device_features_.max_viewport_width = static_cast<int>(caps_.MaxTextureWidth);
	device_features_.max_viewport_height = static_cast<int>(caps_.MaxTextureHeight);

	device_features_.is_anisotropy_available =
		(caps_.RasterCaps & D3DPRASTERCAPS_ANISOTROPY) != 0 && caps_.MaxAnisotropy > 1;
	device_features_.max_anisotropy_degree = static_cast<int>(caps_.MaxAnisotropy);

	device_features_.is_npot_available = (caps_.TextureCaps & D3DPTEXTURECAPS_POW2) == 0;

	// Let the texture manager build mipmaps.
	device_features_.is_mipmap_available = false;

	device_features_.is_sampler_available = true;

	device_features_.max_msaa_degree = R3rLimits::min_aa_off();

	for (int sample_count = R3rLimits::min_aa_on(); sample_count <= D3DMULTISAMPLE_16_SAMPLES; ++sample_count)
	{
		if (is_msaa_supported(sample_count))
		{
			device_features_.max_msaa_degree = sample_count;
		}
	}

	device_features_.is_msaa_available = device_features_.max_msaa_degree > R3rLimits::min_aa_off();
	device_features_.is_msaa_render_to_window = true;
	device_features_.is_msaa_requires_restart = false;

	device_features_.max_vertex_input_locations = R3rLimits::max_vertex_attributes();
}

bool D3d9R3rImpl::is_msaa_supported(int sample_count) const
{
	const auto is_format_supported = [this, sample_count](D3DFORMAT format)
	{
		return SUCCEEDED(d3d9_->CheckDeviceMultiSampleType(
			D3DADAPTER_DEFAULT,
			D3DDEVTYPE_HAL,
			format,
			TRUE,
			static_cast<D3DMULTISAMPLE_TYPE>(sample_count),
			nullptr));
	};

	return
		is_format_supported(present_parameters_.BackBufferFormat) &&
		is_format_supported(present_parameters_.AutoDepthStencilFormat);
}

D3DMULTISAMPLE_TYPE D3d9R3rImpl::choose_msaa(R3rAaType aa_type, int aa_value) const
{
	if (aa_type != R3rAaType::ms)
	{
		return D3DMULTISAMPLE_NONE;
	}

	// Not every sample count has to be supported.
	for (int sample_count = std::min(aa_value, static_cast<int>(D3DMULTISAMPLE_16_SAMPLES));
		sample_count >= R3rLimits::min_aa_on();
		--sample_count)
	{
		if (is_msaa_supported(sample_count))
		{
			return static_cast<D3DMULTISAMPLE_TYPE>(sample_count);
		}
	}

	return D3DMULTISAMPLE_NONE;
}

void D3d9R3rImpl::set_default_device_state()
{
	device_->SetRenderState(D3DRS_LIGHTING, FALSE);
	device_->SetRenderState(D3DRS_FOGENABLE, FALSE);
	device_->SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_EXP);
	device_->SetRenderState(D3DRS_FOGEND, bit_cast<DWORD>(1000.0F)); // Else RTX Remix takes the fog for water.
	device_->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	device_->SetRenderState(D3DRS_SHADEMODE, D3DSHADE_GOURAUD);
	device_->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
	device_->SetRenderState(D3DRS_ALPHAREF, 0x80);

	// color = vertex color * texture color
	device_->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
	device_->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	device_->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
	device_->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
	device_->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
	device_->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
	device_->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	device_->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

	// The game's V coordinate goes up: v = 1 - v.
	// A coordinate with two components has an implicit third one equal to 1.
	const D3DMATRIX texture_matrix = make_d3d9_matrix(R3rMat4{
		1.0F,  0.0F, 0.0F, 0.0F,
		0.0F, -1.0F, 0.0F, 0.0F,
		0.0F,  1.0F, 1.0F, 0.0F,
		0.0F,  0.0F, 0.0F, 1.0F,
	});

	device_->SetTransform(D3DTS_TEXTURE0, &texture_matrix);
	device_->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
}

void D3d9R3rImpl::reset_device()
{
	// The renderer has no resources in the default memory pool, so there is nothing to release.
	const HRESULT result = device_->Reset(&present_parameters_);

	if (result == D3DERR_DEVICELOST)
	{
		is_device_lost_ = true;
		return;
	}

	d3d9_r3r_ensure(result, "Reset");
	is_device_lost_ = false;
	set_default_device_state();
}

bool D3d9R3rImpl::restore_lost_device()
{
	if (!is_device_lost_)
	{
		return true;
	}

	const HRESULT result = device_->TestCooperativeLevel();

	if (result == D3DERR_DEVICELOST)
	{
		// Nothing to do until the system gives the device back.
		Sleep(10);
		return false;
	}

	if (result != D3DERR_DEVICENOTRESET)
	{
		d3d9_r3r_ensure(result, "TestCooperativeLevel");
	}

	logger_.log_information("[D3D9] Restore the lost device.");
	reset_device();
	return !is_device_lost_;
}

void D3d9R3rImpl::submit_command_buffer(R3rCmdBuffer& command_buffer)
{
	command_buffer.begin_read();

	for (int i = 0, count = command_buffer.get_count(); i < count; ++i)
	{
		switch (command_buffer.read_command_id())
		{
			case R3rCmdId::clear:
				submit_clear(command_buffer.read_clear());
				break;

			case R3rCmdId::set_viewport:
				draw_state_.viewport = command_buffer.read_set_viewport().viewport;
				break;

			case R3rCmdId::enable_culling:
				draw_state_.is_culling_enabled = command_buffer.read_enable_culling().is_enable;
				break;

			case R3rCmdId::enable_depth_test:
				draw_state_.is_depth_test_enabled = command_buffer.read_enable_depth_test().is_enable;
				break;

			case R3rCmdId::enable_depth_write:
				draw_state_.is_depth_write_enabled = command_buffer.read_enable_depth_write().is_enable;
				break;

			case R3rCmdId::enable_blending:
				draw_state_.is_blending_enabled = command_buffer.read_enable_blending().is_enable;
				break;

			case R3rCmdId::set_blending_func:
				draw_state_.blending_func = command_buffer.read_set_blending_func().blending_func;
				break;

			case R3rCmdId::set_texture:
				draw_state_.r2_texture =
					static_cast<const D3d9R3rR2Texture*>(command_buffer.read_set_texture().r2_texture);
				break;

			case R3rCmdId::set_sampler:
				draw_state_.sampler = command_buffer.read_set_sampler().sampler;
				break;

			case R3rCmdId::set_vertex_input:
				draw_state_.vertex_input =
					static_cast<const D3d9R3rVertexInput*>(command_buffer.read_set_vertex_input().vertex_input);
				break;

			case R3rCmdId::set_mat4_uniform:
				submit_set_mat4_uniform(command_buffer.read_set_mat4_uniform());
				break;

			case R3rCmdId::set_int32_uniform:
			{
				const R3rSetInt32UniformCmd& command = command_buffer.read_set_int32_uniform();

				if (command.var->get_name() == HwShaderRegistry::get_u_shading_mode_name())
				{
					shading_mode_ = command.value;
				}

				break;
			}

			case R3rCmdId::set_float32_uniform:
				submit_set_float32_uniform(command_buffer.read_set_float32_uniform());
				break;

			case R3rCmdId::set_vec2_uniform:
			{
				const R3rSetVec2UniformCmd& command = command_buffer.read_set_vec2_uniform();
				const bool is_direction = command.var->get_name() == HwShaderRegistry::get_u_view_direction_name();
				(is_direction ? view_direction_ : view_position_) = command.value;
				break;
			}

			case R3rCmdId::draw_indexed:
				submit_draw_indexed(command_buffer.read_draw_indexed());
				break;

			// Has no meaning in the fixed-function pipeline.
			//
			case R3rCmdId::set_shader_stage: command_buffer.read_set_shader_stage(); break;
			case R3rCmdId::set_vec4_uniform: command_buffer.read_set_vec4_uniform(); break;
			case R3rCmdId::set_r2_sampler_uniform: command_buffer.read_set_r2_sampler_uniform(); break;

			default: BSTONE_THROW_STATIC_SOURCE("Unknown command.");
		}
	}

	command_buffer.end_read();
}

void D3d9R3rImpl::submit_clear(const R3rClearCmd& command)
{
	// Direct3D 9 clears only the area of the viewport.
	D3DVIEWPORT9 d3d9_viewport{};
	d3d9_viewport.Width = present_parameters_.BackBufferWidth;
	d3d9_viewport.Height = present_parameters_.BackBufferHeight;
	d3d9_viewport.MaxZ = 1.0F;
	d3d9_r3r_ensure(device_->SetViewport(&d3d9_viewport), "SetViewport");

	const sys::Color& color = command.clear.color;
	d3d9_r3r_ensure(
		device_->Clear(
			0,
			nullptr,
			D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER,
			D3DCOLOR_ARGB(color.a, color.r, color.g, color.b),
			1.0F,
			0),
		"Clear");
}

void D3d9R3rImpl::submit_set_mat4_uniform(const R3rSetMat4UniformCmd& command)
{
	if (command.var == nullptr)
	{
		BSTONE_THROW_STATIC_SOURCE("No shader variable.");
	}

	const std::string& name = command.var->get_name();

	if (name == HwShaderRegistry::get_u_model_mat_name())
	{
		draw_state_.model_matrix = command.value;
	}
	else if (name == HwShaderRegistry::get_u_view_mat_name())
	{
		draw_state_.view_matrix = command.value;
	}
	else if (name == HwShaderRegistry::get_u_projection_mat_name())
	{
		draw_state_.projection_matrix = command.value;
	}
	else
	{
		BSTONE_THROW_STATIC_SOURCE("Unknown matrix.");
	}
}

void D3d9R3rImpl::submit_set_float32_uniform(const R3rSetFloat32UniformCmd& command)
{
	const std::string& name = command.var->get_name();

	if (name == HwShaderRegistry::get_u_shade_max_name())
	{
		shade_max_ = command.value;
	}
	else if (name == HwShaderRegistry::get_u_normal_shade_name())
	{
		normal_shade_ = command.value;
	}
	else if (name == HwShaderRegistry::get_u_height_numerator_name())
	{
		height_numerator_ = command.value;
	}
	else if (name == HwShaderRegistry::get_u_extra_lighting_name())
	{
		extra_lighting_ = command.value;
	}
}

void D3d9R3rImpl::submit_draw_indexed(const R3rDrawIndexedCmd& command)
{
	const R3rDrawIndexedParam& param = command.draw_indexed;

	if (param.primitive_type != R3rPrimitiveType::triangle_list)
	{
		BSTONE_THROW_STATIC_SOURCE("Unknown primitive type.");
	}

	if (param.index_byte_depth != 2)
	{
		BSTONE_THROW_STATIC_SOURCE("Unsupported index byte depth.");
	}

	if (draw_state_.r2_texture == nullptr || draw_state_.sampler == nullptr || draw_state_.vertex_input == nullptr)
	{
		BSTONE_THROW_STATIC_SOURCE("Incomplete draw state.");
	}

	// It is the number of indices despite the name.
	const int triangle_count = param.vertex_count / 3;

	if (triangle_count <= 0 || draw_state_.viewport.width <= 0 || draw_state_.viewport.height <= 0)
	{
		return;
	}

	const D3d9R3rVertexInput& vertex_input = *draw_state_.vertex_input;
	const D3d9R3rBuffer& index_buffer = vertex_input.get_index_buffer();
	const int first_index = param.index_buffer_offset / param.index_byte_depth + param.index_offset;

	int min_vertex;
	int max_vertex;
	index_buffer.get_index_range(first_index, triangle_count * 3, min_vertex, max_vertex);

	const D3DVIEWPORT9 d3d9_viewport = make_d3d9_viewport();
	d3d9_r3r_ensure(device_->SetViewport(&d3d9_viewport), "SetViewport");
	apply_transforms(d3d9_viewport);
	apply_render_states();
	apply_sampler_state();
	apply_shading();

	d3d9_r3r_ensure(device_->SetTexture(0, draw_state_.r2_texture->get_d3d9_texture()), "SetTexture");
	d3d9_r3r_ensure(device_->SetVertexDeclaration(vertex_input.get_d3d9_declaration()), "SetVertexDeclaration");
	d3d9_r3r_ensure(
		device_->SetStreamSource(
			0,
			vertex_input.get_vertex_buffer().get_d3d9_vertex_buffer(),
			0,
			static_cast<UINT>(vertex_input.get_stride())),
		"SetStreamSource");
	d3d9_r3r_ensure(device_->SetIndices(index_buffer.get_d3d9_index_buffer()), "SetIndices");
	send_lamps(min_vertex, max_vertex - min_vertex + 1, first_index);
#ifdef _WIN64
	send_glass();
#endif
	d3d9_r3r_ensure(
		device_->DrawIndexedPrimitive(
			D3DPT_TRIANGLELIST,
			0,
			static_cast<UINT>(min_vertex),
			static_cast<UINT>(max_vertex - min_vertex + 1),
			static_cast<UINT>(first_index),
			static_cast<UINT>(triangle_count)),
		"DrawIndexedPrimitive");
}

D3DVIEWPORT9 D3d9R3rImpl::make_d3d9_viewport() const
{
	const R3rViewport& viewport = draw_state_.viewport;
	const int target_width = static_cast<int>(present_parameters_.BackBufferWidth);
	const int target_height = static_cast<int>(present_parameters_.BackBufferHeight);

	// The game counts from the bottom, Direct3D 9 counts from the top.
	const int y = target_height - viewport.y - viewport.height;

	if (viewport.x < 0 || viewport.x + viewport.width > target_width || y < 0 || y + viewport.height > target_height)
	{
		BSTONE_THROW_STATIC_SOURCE("Viewport out of range.");
	}

	D3DVIEWPORT9 d3d9_viewport;
	d3d9_viewport.X = static_cast<DWORD>(viewport.x);
	d3d9_viewport.Y = static_cast<DWORD>(y);
	d3d9_viewport.Width = static_cast<DWORD>(viewport.width);
	d3d9_viewport.Height = static_cast<DWORD>(viewport.height);
	d3d9_viewport.MinZ = viewport.min_depth;
	d3d9_viewport.MaxZ = viewport.max_depth;
	return d3d9_viewport;
}

void D3d9R3rImpl::apply_transforms(const D3DVIEWPORT9& d3d9_viewport)
{
	const D3DMATRIX world_matrix = make_d3d9_matrix(draw_state_.model_matrix);
	const D3DMATRIX view_matrix = make_d3d9_matrix(draw_state_.view_matrix);
	D3DMATRIX projection_matrix = make_d3d9_matrix(draw_state_.projection_matrix);

	// Direct3D 9 places a pixel center at the pixel's corner.
	// Shift 2D images by half a pixel to map texels to pixels exactly.
	// Leave the perspective projection as is, because RTX Remix gets the camera from it.
	if (projection_matrix._44 == 1.0F)
	{
		projection_matrix._41 -= 1.0F / static_cast<float>(d3d9_viewport.Width);
		projection_matrix._42 += 1.0F / static_cast<float>(d3d9_viewport.Height);
	}

	device_->SetTransform(D3DTS_WORLD, &world_matrix);
	device_->SetTransform(D3DTS_VIEW, &view_matrix);
	device_->SetTransform(D3DTS_PROJECTION, &projection_matrix);
}

void D3d9R3rImpl::send_lamps(int min_vertex, int vertex_count, int first_index)
{
	// Direct3D 9 allows eight lights at once, but RTX Remix collects the lights of all draws in a frame.
	// So the first 3D draw brings eight, and extra draws before it bring the others.
	// Without RTX Remix they do nothing, because lighting is off.
	constexpr std::size_t max_lights = 8;
	constexpr int perspective_44 = 15;

	if (are_lamps_sent_ || draw_state_.projection_matrix[perspective_44] != 0.0F)
	{
		return;
	}

	// An extra draw is one triangle of the current draw, far below the level.
	const D3DMATRIX world_matrix = make_d3d9_matrix(draw_state_.model_matrix);
	D3DMATRIX hidden_world_matrix = world_matrix;
	hidden_world_matrix._43 -= 1000.0F;

	const auto draw_hidden_triangle = [&]()
	{
		device_->SetTransform(D3DTS_WORLD, &hidden_world_matrix);
		d3d9_r3r_ensure(
			device_->DrawIndexedPrimitive(
				D3DPT_TRIANGLELIST,
				0,
				static_cast<UINT>(min_vertex),
				static_cast<UINT>(vertex_count),
				static_cast<UINT>(first_index),
				1),
			"DrawIndexedPrimitive");
	};

	for (std::size_t first_lamp = 0; first_lamp == 0 || first_lamp < lamps_.size(); first_lamp += max_lights)
	{
		if (first_lamp > 0)
		{
			draw_hidden_triangle();
		}

		for (std::size_t i = 0; i < max_lights; ++i)
		{
			const bool is_used = first_lamp + i < lamps_.size();

			if (is_used)
			{
				d3d9_r3r_ensure(device_->SetLight(static_cast<DWORD>(i), &lamps_[first_lamp + i]), "SetLight");
			}

			d3d9_r3r_ensure(device_->LightEnable(static_cast<DWORD>(i), is_used), "LightEnable");
		}
	}

	// RTX Remix turns the first fog of a frame into haze for the whole frame.
	// Only a hidden draw has it, so without RTX Remix nothing changes.
	if (haze_density_ > 0.0F)
	{
		device_->SetRenderState(D3DRS_FOGENABLE, TRUE);
		device_->SetRenderState(D3DRS_FOGDENSITY, bit_cast<DWORD>(haze_density_));
		draw_hidden_triangle();
		device_->SetRenderState(D3DRS_FOGENABLE, FALSE);
	}

	device_->SetTransform(D3DTS_WORLD, &world_matrix);

#ifdef _WIN64
	send_fixed_lights();
#endif

	are_lamps_sent_ = true;
}

void D3d9R3rImpl::apply_render_states()
{
	const bool is_depth_test = draw_state_.is_depth_test_enabled;
	const bool is_depth_write = is_depth_test && draw_state_.is_depth_write_enabled;

	// Front faces are counterclockwise.
	device_->SetRenderState(D3DRS_CULLMODE, draw_state_.is_culling_enabled ? D3DCULL_CW : D3DCULL_NONE);
	device_->SetRenderState(D3DRS_ZENABLE, is_depth_test ? D3DZB_TRUE : D3DZB_FALSE);
	device_->SetRenderState(D3DRS_ZWRITEENABLE, is_depth_write ? TRUE : FALSE);
	device_->SetRenderState(D3DRS_ALPHABLENDENABLE, draw_state_.is_blending_enabled ? TRUE : FALSE);

	// Only solid sprites are drawn in 3D with neither depth writing nor blending. Cut them out by their alpha.
	const bool is_cutout = is_depth_test && !is_depth_write && !draw_state_.is_blending_enabled;
	device_->SetRenderState(D3DRS_ALPHATESTENABLE, is_cutout ? TRUE : FALSE);

	if (draw_state_.is_blending_enabled)
	{
		device_->SetRenderState(D3DRS_SRCBLEND, map_blending_factor(draw_state_.blending_func.src_factor));
		device_->SetRenderState(D3DRS_DESTBLEND, map_blending_factor(draw_state_.blending_func.dst_factor));
	}
}

void D3d9R3rImpl::apply_sampler_state()
{
	const R3rSamplerState& state = draw_state_.sampler->get_state();
	const D3DTEXTUREFILTERTYPE mipmap_filter = map_mipmap_mode(state.mipmap_mode);

	const int anisotropy = device_features_.is_anisotropy_available && mipmap_filter != D3DTEXF_NONE
		? std::min(state.anisotropy, device_features_.max_anisotropy_degree)
		: R3rLimits::min_anisotropy_off();

	const bool is_anisotropic = anisotropy > R3rLimits::min_anisotropy_off();

	device_->SetSamplerState(0, D3DSAMP_ADDRESSU, map_address_mode(state.address_mode_u));
	device_->SetSamplerState(0, D3DSAMP_ADDRESSV, map_address_mode(state.address_mode_v));
	device_->SetSamplerState(0, D3DSAMP_MAGFILTER, map_filter(state.mag_filter));
	device_->SetSamplerState(0, D3DSAMP_MINFILTER, is_anisotropic ? D3DTEXF_ANISOTROPIC : map_filter(state.min_filter));
	device_->SetSamplerState(0, D3DSAMP_MIPFILTER, mipmap_filter);
	device_->SetSamplerState(0, D3DSAMP_MAXANISOTROPY, static_cast<DWORD>(std::max(anisotropy, 1)));
}

// The shading depends only on the distance along the view direction.
// So a second texture holds the brightness by distance, and its coordinate comes from the position.
constexpr float max_shading_distance = 91.0F; // The map's diagonal in tiles.

void D3d9R3rImpl::apply_shading()
{
	if (is_rtx_enabled_ || shading_mode_ == 0 || shade_max_ <= 0.0F)
	{
		device_->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
		device_->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
		return;
	}

	// Direct3D 9 generates coordinates from the camera space, so turn the direction and the position into it.
	// The view matrix only rotates and moves.
	const R3rMat4& view = draw_state_.view_matrix;
	float scales[3];
	float offset = -(view_direction_[0] * view_position_[0] + view_direction_[1] * view_position_[1]);

	for (int i = 0; i < 3; ++i)
	{
		scales[i] = view[i] * view_direction_[0] + view[4 + i] * view_direction_[1];
		offset -= scales[i] * view[12 + i];
	}

	D3DMATRIX matrix{};
	matrix._11 = scales[0] / max_shading_distance;
	matrix._21 = scales[1] / max_shading_distance;
	matrix._31 = scales[2] / max_shading_distance;
	matrix._41 = offset / max_shading_distance;
	matrix._42 = 0.5F;
	device_->SetTransform(D3DTS_TEXTURE1, &matrix);

	device_->SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION | 1);
	device_->SetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
	device_->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
	device_->SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	device_->SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
	device_->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	device_->SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
	device_->SetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	device_->SetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	device_->SetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	device_->SetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	d3d9_r3r_ensure(device_->SetTexture(1, get_shading_texture().get_d3d9_texture()), "SetTexture");
}

const D3d9R3rR2Texture& D3d9R3rImpl::get_shading_texture()
{
	// The same formula as in the fragment shader of the other renderers.
	const float max_index = shade_max_ + extra_lighting_;
	const float height_scale = height_numerator_ / normal_shade_;
	D3d9R3rR2TextureUPtr& texture = shading_textures_[std::make_pair(max_index, height_scale)];

	if (texture == nullptr)
	{
		constexpr int width = 1024;
		std::vector<unsigned char> pixels(width * 4, 0xFF);

		for (int i = 0; i < width; ++i)
		{
			const float distance = (static_cast<float>(i) + 0.5F) * max_shading_distance / width;
			const float height = std::max(32.0F * height_scale / distance, 1.0F / normal_shade_);
			const float index = std::min(std::max(max_index - 63.0F * height, 0.0F), 63.0F);
			std::fill_n(&pixels[i * 4], 3, static_cast<unsigned char>(255.0F * (1.0F - index / 65.0F) + 0.5F));
		}

		R3rR2TextureInitParam param{};
		param.pixel_format = R3rPixelFormat::rgba_8_unorm;
		param.width = width;
		param.height = 1;
		param.mipmap_count = 1;
		texture = make_d3d9_r3r_r2_texture(*device_, device_features_, param);

		R3rR2TextureUpdateParam update_param{};
		update_param.image = pixels.data();
		texture->update(update_param);
	}

	return *texture;
}

D3DBLEND D3d9R3rImpl::map_blending_factor(R3rBlendingFactor factor)
{
	switch (factor)
	{
		case R3rBlendingFactor::src_alpha: return D3DBLEND_SRCALPHA;
		case R3rBlendingFactor::one_minus_src_alpha: return D3DBLEND_INVSRCALPHA;
		default: BSTONE_THROW_STATIC_SOURCE("Unknown blending factor.");
	}
}

D3DTEXTUREFILTERTYPE D3d9R3rImpl::map_filter(R3rFilterType filter)
{
	switch (filter)
	{
		case R3rFilterType::nearest: return D3DTEXF_POINT;
		case R3rFilterType::linear: return D3DTEXF_LINEAR;
		default: BSTONE_THROW_STATIC_SOURCE("Unknown filter.");
	}
}

D3DTEXTUREFILTERTYPE D3d9R3rImpl::map_mipmap_mode(R3rMipmapMode mipmap_mode)
{
	switch (mipmap_mode)
	{
		case R3rMipmapMode::none: return D3DTEXF_NONE;
		case R3rMipmapMode::nearest: return D3DTEXF_POINT;
		case R3rMipmapMode::linear: return D3DTEXF_LINEAR;
		default: BSTONE_THROW_STATIC_SOURCE("Unknown mipmap mode.");
	}
}

D3DTEXTUREADDRESS D3d9R3rImpl::map_address_mode(R3rAddressMode address_mode)
{
	switch (address_mode)
	{
		case R3rAddressMode::clamp: return D3DTADDRESS_CLAMP;
		case R3rAddressMode::repeat: return D3DTADDRESS_WRAP;
		default: BSTONE_THROW_STATIC_SOURCE("Unknown address mode.");
	}
}

D3DMATRIX D3d9R3rImpl::make_d3d9_matrix(const R3rMat4& matrix)
{
	// The game stores column vectors column by column.
	// Direct3D 9 stores row vectors row by row, which is the same layout in memory.
	D3DMATRIX d3d9_matrix;

	for (size_t i = 0; i < 16; ++i)
	{
		d3d9_matrix.m[i / 4][i % 4] = matrix[i];
	}

	return d3d9_matrix;
}

} // namespace

// ==========================================================================

R3rUPtr make_d3d9_r3r(sys::VideoMgr& video_mgr, sys::WindowMgr& window_mgr, const R3rInitParam& param)
try {
	return std::make_unique<D3d9R3rImpl>(video_mgr, window_mgr, param);
} BSTONE_END_FUNC_CATCH_ALL_THROW_NESTED

} // namespace bstone
