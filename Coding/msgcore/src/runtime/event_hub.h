#pragma once

#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "core_interface.h"

class JEventHub final
{
public:
	void attach(IJCoreObserver *observer);
	// 等待在途回调结束后返回；在回调内部调用时立即返回，观察者生命周期由调用方保证。
	void detach(IJCoreObserver *observer);
	void notify(IJCoreEvent *event);

private:
	struct JSlot
	{
		IJCoreObserver *observer = nullptr;
		std::mutex mutex;
		std::condition_variable idle;
		std::vector<std::thread::id> executing;
		int active = 0;
		bool removed = false;
	};

	std::mutex m_mutex;
	std::vector<std::shared_ptr<JSlot>> m_slots;
};