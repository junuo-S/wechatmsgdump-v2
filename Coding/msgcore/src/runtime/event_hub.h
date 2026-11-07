#pragma once

#include <mutex>
#include <vector>

#include "core_interface.h"

class JEventHub final
{
public:
	void attach(IJCoreObserver *observer);
	void detach(IJCoreObserver *observer);
	void notify(IJCoreEvent *event);

private:
	std::mutex m_mutex;
	std::vector<IJCoreObserver *> m_observers;
};
