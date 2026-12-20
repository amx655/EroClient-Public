#include <game/client/components/ero_frame_window.h>

#include <gtest/gtest.h>

#include <memory>

TEST(EroPerformance, RollingWindow)
{
	auto pWindow = std::make_unique<CEroFrameWindow>();
	for(int i = 0; i < 300000; i++)
		pWindow->Push(1, 1);
	EXPECT_EQ(pWindow->Count(), 60000);
	EXPECT_FLOAT_EQ(pWindow->Low(), 1000);
	EXPECT_EQ(pWindow->Spikes(), 0);
	pWindow->Push(50, 1);
	EXPECT_EQ(pWindow->Count(), 59951);
	EXPECT_EQ(pWindow->Spikes(), 1);
	pWindow->Push(1, 50);
	EXPECT_EQ(pWindow->Spikes(), 0);
	pWindow->Clear();
	EXPECT_EQ(pWindow->Count(), 0);
	EXPECT_EQ(pWindow->Low(), 0);
}

TEST(EroPerformance, SlowestPercent)
{
	auto pWindow = std::make_unique<CEroFrameWindow>();
	for(int i = 0; i < 1000; i++)
		pWindow->Push(i < 10 ? 40 : 5, 25);
	EXPECT_FLOAT_EQ(pWindow->Average(), 5.35f);
	EXPECT_FLOAT_EQ(pWindow->Low(), 25);
	EXPECT_EQ(pWindow->Spikes(), 10);
	pWindow->Clear();
	for(int i = 0; i < 101; i++)
		pWindow->Push(i < 3 ? float(100 + i * 100) : 5.f, 25);
	EXPECT_FLOAT_EQ(pWindow->Low(), 4);
	pWindow->Push(65000, 25);
	EXPECT_EQ(pWindow->Count(), 1);
	EXPECT_EQ(pWindow->Spikes(), 1);
}
