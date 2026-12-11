#include "duphunter/version.h"
#include <gtest/gtest.h>

TEST(Smoke, VersionIsSet) { EXPECT_EQ(duphunter::version(), "0.5.0"); }

TEST(Smoke, VersionNotEmpty) { EXPECT_FALSE(duphunter::version().empty()); }