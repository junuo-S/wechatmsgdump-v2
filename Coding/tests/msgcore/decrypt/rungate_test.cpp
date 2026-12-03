#include <gtest/gtest.h>

#include "decrypt/pipeline/rungate.h"

TEST(RunGateTest, CancelsTheRunThatIsCurrentWhenCancelWasRequested)
{
	JRunGate gate;
	const std::uint64_t first = gate.begin();
	gate.cancel();
	EXPECT_TRUE(gate.cancelled(first));
}

TEST(RunGateTest, KeepsTheNextRunAliveAfterThePreviousWasCancelled)
{
	JRunGate gate;
	const std::uint64_t first = gate.begin();
	gate.cancel();
	const std::uint64_t second = gate.begin();
	EXPECT_FALSE(gate.cancelled(second));
	EXPECT_TRUE(gate.cancelled(first));
}

TEST(RunGateTest, CancelsOnlyTheLatestRun)
{
	JRunGate gate;
	const std::uint64_t first = gate.begin();
	const std::uint64_t second = gate.begin();
	gate.cancel();
	EXPECT_TRUE(gate.cancelled(second));
	EXPECT_FALSE(gate.cancelled(first));
}

TEST(RunGateTest, IgnoresRunsThatWereNeverStarted)
{
	JRunGate gate;
	EXPECT_FALSE(gate.cancelled(0));
	EXPECT_FALSE(gate.cancelled(7));
	gate.cancel();
	EXPECT_FALSE(gate.cancelled(0));
	EXPECT_FALSE(gate.cancelled(7));
}
