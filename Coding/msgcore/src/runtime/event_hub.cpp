#include "runtime/event_hub.h"

#include <algorithm>
#include <chrono>
#include <exception>

#include "junuolog/junuolog.h"

JUNUOLOG_MODULE("core.event_hub");

static constexpr std::chrono::seconds gs_detachTimeout{10};

void JEventHub::attach(IJCoreObserver *observer)
{
	if (!observer)
		return;
	std::lock_guard<std::mutex> lock(m_mutex);
	const auto existing = std::find_if(m_slots.begin(), m_slots.end(), [observer](const std::shared_ptr<JSlot> &registration)
	{
		return registration->observer == observer;
	});
	if (existing != m_slots.end())
		return;
	std::shared_ptr<JSlot> registration = std::make_shared<JSlot>();
	registration->observer = observer;
	m_slots.push_back(std::move(registration));
}

void JEventHub::detach(IJCoreObserver *observer)
{
	std::shared_ptr<JSlot> target;
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		const auto existing = std::find_if(m_slots.begin(), m_slots.end(), [observer](const std::shared_ptr<JSlot> &registration)
		{
			return registration->observer == observer;
		});
		if (existing == m_slots.end())
			return;
		target = *existing;
		m_slots.erase(existing);
	}
	std::unique_lock<std::mutex> lock(target->mutex);
	target->removed = true;
	const std::thread::id self = std::this_thread::get_id();
	if (std::find(target->executing.begin(), target->executing.end(), self) != target->executing.end())
		return;
	if (target->idle.wait_for(lock, gs_detachTimeout, [&target] { return target->active == 0; }))
		return;
	JUNUOLOG_ERROR("detach timed out after {}s; the observer still has {} callback(s) running", gs_detachTimeout.count(), target->active);
}

void JEventHub::notify(IJCoreEvent *event)
{
	if (!event)
		return;
	std::vector<std::shared_ptr<JSlot>> snapshot;
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		snapshot = m_slots;
	}
	for (const std::shared_ptr<JSlot> &registration : snapshot)
	{
		const std::thread::id self = std::this_thread::get_id();
		{
			std::lock_guard<std::mutex> lock(registration->mutex);
			if (registration->removed)
				continue;
			registration->executing.push_back(self);
			++registration->active;
		}
		bool handled = false;
		try
		{
			handled = registration->observer->onCoreEvent(event);
		}
		catch (const std::exception &error)
		{
			JUNUOLOG_ERROR("observer callback failed: {}", error.what());
		}
		catch (...)
		{
			JUNUOLOG_ERROR("observer callback failed with an unknown exception");
		}
		{
			std::lock_guard<std::mutex> lock(registration->mutex);
			const auto running = std::find(registration->executing.begin(), registration->executing.end(), self);
			if (running != registration->executing.end())
				registration->executing.erase(running);
			--registration->active;
		}
		registration->idle.notify_all();
		if (handled)
			break;
	}
}
