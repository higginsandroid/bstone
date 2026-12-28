/*
BStone: Unofficial source port of Blake Stone: Aliens of Gold and Blake Stone: Planet Strike
Copyright (c) 2026 Boris I. Bendovsky (bibendovsky@hotmail.com) and Contributors
SPDX-License-Identifier: MIT
*/

// Direct3D 9 3D renderer: Shader stand-ins

#include "bstone_d3d9_r3r_shader.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "bstone_exception.h"
#include "bstone_utility.h"

// ==========================================================================
namespace bstone {

namespace {

class D3d9R3rShaderImpl final : public R3rShader
{
public:
	explicit D3d9R3rShaderImpl(R3rShaderType type)
		:
		type_{type}
	{}

	~D3d9R3rShaderImpl() override = default;

private:
	R3rShaderType do_get_type() const noexcept override { return type_; }

private:
	R3rShaderType type_{};
};

// ==========================================================================
class D3d9R3rShaderVarImpl final : public R3rShaderVar
{
public:
	D3d9R3rShaderVarImpl(const R3rShaderVarInfo& info, int index)
		:
		type_{info.type},
		type_id_{info.type_id},
		index_{index},
		name_{info.name}
	{}

	~D3d9R3rShaderVarImpl() override = default;

private:
	R3rShaderVarType do_get_type() const override { return type_; }
	R3rShaderVarTypeId do_get_type_id() const override { return type_id_; }
	int do_get_index() const override { return index_; }
	const std::string& do_get_name() const override { return name_; }

	void do_set_int32(int32_t value) override { maybe_unused(value); }
	void do_set_float32(float value) override { maybe_unused(value); }
	void do_set_vec2(const float* value) override { maybe_unused(value); }
	void do_set_vec3(const float* value) override { maybe_unused(value); }
	void do_set_vec4(const float* value) override { maybe_unused(value); }
	void do_set_mat4(const float* value) override { maybe_unused(value); }
	void do_set_r2_sampler(int32_t value) override { maybe_unused(value); }

private:
	R3rShaderVarType type_{};
	R3rShaderVarTypeId type_id_{};
	int index_{};
	std::string name_{};
};

// ==========================================================================
class D3d9R3rShaderStageImpl final : public R3rShaderStage
{
public:
	explicit D3d9R3rShaderStageImpl(const R3rShaderStageInitParam& param);
	~D3d9R3rShaderStageImpl() override = default;

private:
	R3rShaderVar* do_find_var(const char* name) override;
	R3rShaderVar* do_find_int32_var(const char* name) override;
	R3rShaderVar* do_find_float32_var(const char* name) override;
	R3rShaderVar* do_find_vec2_var(const char* name) override;
	R3rShaderVar* do_find_vec3_var(const char* name) override;
	R3rShaderVar* do_find_vec4_var(const char* name) override;
	R3rShaderVar* do_find_mat4_var(const char* name) override;
	R3rShaderVar* do_find_r2_sampler_var(const char* name) override;

private:
	std::vector<std::unique_ptr<R3rShaderVar>> vars_{};

private:
	R3rShaderVar* find_var_by_type(const char* name, R3rShaderVarTypeId type_id) const;
};

// --------------------------------------------------------------------------

D3d9R3rShaderStageImpl::D3d9R3rShaderStageImpl(const R3rShaderStageInitParam& param)
{
	for (const R3rShaderVarInfo& info : param.shader_var_infos)
	{
		vars_.emplace_back(std::make_unique<D3d9R3rShaderVarImpl>(info, static_cast<int>(vars_.size())));
	}
}

R3rShaderVar* D3d9R3rShaderStageImpl::do_find_var(const char* name)
{
	return find_var_by_type(name, R3rShaderVarTypeId::none);
}

R3rShaderVar* D3d9R3rShaderStageImpl::do_find_int32_var(const char* name)
{
	return find_var_by_type(name, R3rShaderVarTypeId::int32);
}

R3rShaderVar* D3d9R3rShaderStageImpl::do_find_float32_var(const char* name)
{
	return find_var_by_type(name, R3rShaderVarTypeId::float32);
}

R3rShaderVar* D3d9R3rShaderStageImpl::do_find_vec2_var(const char* name)
{
	return find_var_by_type(name, R3rShaderVarTypeId::vec2);
}

R3rShaderVar* D3d9R3rShaderStageImpl::do_find_vec3_var(const char* name)
{
	return find_var_by_type(name, R3rShaderVarTypeId::vec3);
}

R3rShaderVar* D3d9R3rShaderStageImpl::do_find_vec4_var(const char* name)
{
	return find_var_by_type(name, R3rShaderVarTypeId::vec4);
}

R3rShaderVar* D3d9R3rShaderStageImpl::do_find_mat4_var(const char* name)
{
	return find_var_by_type(name, R3rShaderVarTypeId::mat4);
}

R3rShaderVar* D3d9R3rShaderStageImpl::do_find_r2_sampler_var(const char* name)
{
	return find_var_by_type(name, R3rShaderVarTypeId::sampler2d);
}

R3rShaderVar* D3d9R3rShaderStageImpl::find_var_by_type(const char* name, R3rShaderVarTypeId type_id) const
{
	for (const std::unique_ptr<R3rShaderVar>& var : vars_)
	{
		if (var->get_name() == name && (type_id == R3rShaderVarTypeId::none || var->get_type_id() == type_id))
		{
			return var.get();
		}
	}

	return nullptr;
}

} // namespace

// ==========================================================================
R3rShaderUPtr make_d3d9_r3r_shader(const R3rShaderInitParam& param)
{
	return std::make_unique<D3d9R3rShaderImpl>(param.type);
}

R3rShaderStageUPtr make_d3d9_r3r_shader_stage(const R3rShaderStageInitParam& param)
{
	return std::make_unique<D3d9R3rShaderStageImpl>(param);
}

} // namespace bstone
