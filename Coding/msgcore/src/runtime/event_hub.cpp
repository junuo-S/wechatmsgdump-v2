#include "runtime/event_hub.h"

#include <algorithm>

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
	target->idle.wait(lock, [&target] { return target->active == 0; });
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
		{
			std::unique_lock<std::mutex> lock(registration->mutex);
			if (registration->removed)
				continue;
			++registration->active;
		}
		const bool handled = registration->observer->onCoreEvent(event);
		{
			std::lock_guard<std::mutex> lock(registration->mutex);
			--registration->active;
		}
		registration->idle.notify_all();
		if (handled)
			break;
	}
}