#include "runtime/event_hub.h"

#include <algorithm>

void JEventHub::attach(IJCoreObserver *observer)
{
	if (!observer)
		return;
	std::lock_guard<std::mutex> lock(m_mutex);
	if (std::find(m_observers.begin(), m_observers.end(), observer) == m_observers.end())
		m_observers.push_back(observer);
}

void JEventHub::detach(IJCoreObserver *observer)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	auto iterator = std::find(m_observers.begin(), m_observers.end(), observer);
	if (iterator != m_observers.end())
		m_observers.erase(iterator);
}

void JEventHub::notify(IJCoreEvent *event)
{
	if (!event)
		return;
	std::vector<IJCoreObserver *> observers;
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		observers = m_observers;
	}
	for (IJCoreObserver *observer : observers)
	{
		if (observer && observer->onCoreEvent(event))
			break;
	}
}
