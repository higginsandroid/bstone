/*
BStone: Unofficial source port of Blake Stone: Aliens of Gold and Blake Stone: Planet Strike
Copyright (c) 2026 Boris I. Bendovsky (bibendovsky@hotmail.com) and Contributors
SPDX-License-Identifier: MIT
*/

// Direct3D 9 3D renderer: Sampler

#include "bstone_d3d9_r3r_sampler.h"
#include <cstddef>
#include <cstdint>
#include "bstone_exception.h"
#include "bstone_fixed_pool_resource.h"
#include "bstone_r3r_limits.h"

// ==========================================================================
namespace bstone {

namespace {

// Direct3D 9 has no sampler objects.
// The renderer applies the state before each draw call.
class D3d9R3rSamplerImpl final : public R3rSampler
{
public:
	D3d9R3rSamplerImpl(const R3rSamplerInitParam& param);
	~D3d9R3rSamplerImpl() override = default;

	void* operator new(size_t size);
	void operator delete(void* ptr);

private:
	void do_update(const R3rSamplerUpdateParam& param) override;
	const R3rSamplerState& do_get_state() const noexcept override;

private:
	using MemoryPool = FixedPoolResource<D3d9R3rSamplerImpl, R3rLimits::max_samplers()>;

private:
	static MemoryPool memory_pool_;

private:
	R3rSamplerState state_{};
};

// --------------------------------------------------------------------------

D3d9R3rSamplerImpl::MemoryPool D3d9R3rSamplerImpl::memory_pool_{};

// --------------------------------------------------------------------------

D3d9R3rSamplerImpl::D3d9R3rSamplerImpl(const R3rSamplerInitParam& param)
	:
	state_(param.state)
{}

void* D3d9R3rSamplerImpl::operator new(size_t size)
try {
	return memory_pool_.allocate(static_cast<intptr_t>(size));
} BSTONE_END_FUNC_CATCH_ALL_THROW_NESTED

void D3d9R3rSamplerImpl::operator delete(void* ptr)
{
	memory_pool_.deallocate(ptr);
}

void D3d9R3rSamplerImpl::do_update(const R3rSamplerUpdateParam& param)
{
	state_ = param.state;
}

const R3rSamplerState& D3d9R3rSamplerImpl::do_get_state() const noexcept
{
	return state_;
}

} // namespace

// ==========================================================================
R3rSamplerUPtr make_d3d9_r3r_sampler(const R3rSamplerInitParam& param)
{
	return std::make_unique<D3d9R3rSamplerImpl>(param);
}

} // namespace bstone
