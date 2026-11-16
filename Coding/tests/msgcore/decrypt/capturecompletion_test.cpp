#include <gtest/gtest.h>

#include "decrypt/hook/capturecompletion.h"

TEST(CaptureCompletionPolicyTest, WaitsForSettleAfterMinimumReached)
{
	JCaptureCompletionPolicy policy(1, 3000);
	EXPECT_FALSE(policy.observe(0, 45, 0));
	EXPECT_FALSE(policy.observe(1, 45, 1000));
	EXPECT_FALSE(policy.observe(1, 45, 3999));
	EXPECT_TRUE(policy.observe(1, 45, 4000));
}

TEST(CaptureCompletionPolicyTest, MinimumMatchCountBlocksEarlyCompletion)
{
	JCaptureCompletionPolicy policy(37, 2000);
	EXPECT_FALSE(policy.observe(36, 45, 1000));
	EXPECT_FALSE(policy.observe(37, 45, 2000));
	EXPECT_FALSE(policy.observe(37, 45, 3999));
	EXPECT_TRUE(policy.observe(37, 45, 4000));
}

TEST(CaptureCompletionPolicyTest, NewMatchRestartsSettleWindow)
{
	JCaptureCompletionPolicy policy(1, 3000);
	EXPECT_FALSE(policy.observe(1, 45, 0));
	EXPECT_FALSE(policy.observe(37, 45, 2000));
	EXPECT_FALSE(policy.observe(37, 45, 4999));
	EXPECT_TRUE(policy.observe(37, 45, 5000));
}

TEST(CaptureCompletionPolicyTest, ZeroSettleCompletesImmediately)
{
	JCaptureCompletionPolicy policy(1, 0);
	EXPECT_TRUE(policy.observe(1, 45, 1000));
}
