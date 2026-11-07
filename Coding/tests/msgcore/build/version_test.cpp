#include <gtest/gtest.h>

#include <string>

#include "build/version.h"

TEST(BuildVersionTest, ReportsNonEmptyVersion)
{
	EXPECT_FALSE(std::string(build::Version()).empty());
}
