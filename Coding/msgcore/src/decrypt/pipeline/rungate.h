#pragma once

#include <atomic>
#include <cstdint>

class JRunGate
{
public:
	std::uint64_t begin()
	{
		return m_generation.fetch_add(1, std::memory_order_acq_rel) + 1;
	}
	void cancel()
	{
		m_cancelled.store(m_generation.load(std::memory_order_acquire), std::memory_order_release);
	}
	bool cancelled(std::uint64_t generation) const
	{
		return generation != 0 && m_cancelled.load(std::memory_order_acquire) == generation;
	}

private:
	std::atomic<std::uint64_t> m_generation{0};
	std::atomic<std::uint64_t> m_cancelled{0};
};
