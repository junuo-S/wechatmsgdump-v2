#include <gtest/gtest.h>
#include <QSemaphore>
#include <atomic>
#include <stdexcept>
#include <thread>

#include "core_events.h"
#include "runtime/event_hub.h"

namespace eventhubtest
{

class JBlockingObserver final : public IJCoreObserver
{
public:
	bool onCoreEvent(IJCoreEvent *) override
	{
		m_entered.release();
		m_release.acquire();
		m_handled.fetch_add(1);
		return false;
	}

	QSemaphore m_entered;
	QSemaphore m_release;
	std::atomic<int> m_handled{0};
};

class JCountingObserver final : public IJCoreObserver
{
public:
	explicit JCountingObserver(bool handled)
	    : m_handled(handled)
	{
	}
	bool onCoreEvent(IJCoreEvent *) override
	{
		m_count.fetch_add(1);
		return m_handled;
	}
	std::atomic<int> count() const
	{
		return m_count.load();
	}

private:
	std::atomic<int> m_count{0};
	bool m_handled = false;
};

class JThrowingObserver final : public IJCoreObserver
{
public:
	bool onCoreEvent(IJCoreEvent *) override
	{
		throw std::runtime_error("observer failure");
	}
};

class JSelfDetachingObserver final : public IJCoreObserver
{
public:
	explicit JSelfDetachingObserver(JEventHub *hub)
	    : m_hub(hub)
	{
	}
	bool onCoreEvent(IJCoreEvent *) override
	{
		m_hub->detach(this);
		m_count.fetch_add(1);
		return false;
	}
	std::atomic<int> count() const
	{
		return m_count.load();
	}

private:
	JEventHub *m_hub = nullptr;
	std::atomic<int> m_count{0};
};

TEST(EventHubTest, DetachWaitsForInFlightNotification)
{
	JEventHub hub;
	JBlockingObserver observer;
	hub.attach(&observer);
	JStageEvent event;
	std::thread notifier([&hub, &event]() { hub.notify(&event); });
	ASSERT_TRUE(observer.m_entered.tryAcquire(1, 5000));
	QSemaphore detached;
	std::thread detacher([&hub, &observer, &detached]()
	{
		hub.detach(&observer);
		detached.release();
	});
	EXPECT_FALSE(detached.tryAcquire(1, 100));
	observer.m_release.release();
	EXPECT_TRUE(detached.tryAcquire(1, 5000));
	notifier.join();
	detacher.join();
	EXPECT_EQ(observer.m_handled.load(), 1);
	hub.notify(&event);
	EXPECT_EQ(observer.m_handled.load(), 1);
}

TEST(EventHubTest, StopsPropagationWhenHandled)
{
	JEventHub hub;
	JCountingObserver first(false);
	JCountingObserver second(true);
	JCountingObserver third(false);
	hub.attach(&first);
	hub.attach(&second);
	hub.attach(&third);
	JStageEvent event;
	hub.notify(&event);
	EXPECT_EQ(first.count(), 1);
	EXPECT_EQ(second.count(), 1);
	EXPECT_EQ(third.count(), 0);
}

TEST(EventHubTest, IgnoresDuplicateAttach)
{
	JEventHub hub;
	JCountingObserver observer(false);
	hub.attach(&observer);
	hub.attach(&observer);
	JStageEvent event;
	hub.notify(&event);
	EXPECT_EQ(observer.count(), 1);
}

TEST(EventHubTest, DetachFromCallbackDoesNotDeadlock)
{
	JEventHub hub;
	JSelfDetachingObserver observer(&hub);
	hub.attach(&observer);
	JStageEvent event;
	hub.notify(&event);
	EXPECT_EQ(observer.count(), 1);
	hub.notify(&event);
	EXPECT_EQ(observer.count(), 1);
}

TEST(EventHubTest, SurvivesThrowingObserver)
{
	JEventHub hub;
	JThrowingObserver thrower;
	JCountingObserver counter(false);
	hub.attach(&thrower);
	hub.attach(&counter);
	JStageEvent event;
	hub.notify(&event);
	EXPECT_EQ(counter.count(), 1);
	QSemaphore detached;
	std::thread detacher([&hub, &thrower, &detached]()
	{
		hub.detach(&thrower);
		detached.release();
	});
	EXPECT_TRUE(detached.tryAcquire(1, 5000));
	detacher.join();
}
}
