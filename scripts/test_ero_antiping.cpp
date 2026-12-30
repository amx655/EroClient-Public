#include <engine/shared/ero_antiping.h>

#include <cassert>
#include <cstdio>

using namespace EroAntiPing;

// Classic is the default player prediction with both optional smoothers off.
// Replay identical corrections at the same tick, subtracting steady motion.
static void Replay(bool Unstable)
{
	CNetwork Net;
	CAutoMargin Auto;
	Auto.Enable(true);
	CCorrection Correction;
	float Previous = 0, PreviousClassic = 0, ClassicPeak = 0, Peak = 0, Error = 0;
	int MaxMargin = 10;
	for(int Ms = 0; Ms <= 4000; Ms += 10)
	{
		const bool Burst = Unstable && Ms >= 600 && Ms < 1600;
		const int Before = Auto.Value(10, true);
		Net.Sample(Ms, Burst ? 180 : 18, Burst ? 26 : 2);
		Auto.Update(Ms, true, Net.m_Extra);
		assert(std::abs(Auto.Value(10, true) - Before) <= 1);
		MaxMargin = std::max(MaxMargin, Auto.Value(10, true));
		const float Classic = Burst ? ((Ms / 100) % 2 ? 12.f : -12.f) : 0.f;
		Correction.Correct(Ms, PreviousClassic - Classic, 0, Net.m_Pressure);
		const float Display = Classic + Correction.m_X * Correction.Weight(Ms);
		ClassicPeak = std::max(ClassicPeak, std::abs(Classic - PreviousClassic));
		Peak = std::max(Peak, std::abs(Display - Previous));
		Error = std::max(Error, std::abs(Display - Classic));
		if(Ms >= 1700)
			assert(Display == Classic);
		PreviousClassic = Classic;
		Previous = Display;
	}
	assert(Unstable ? Peak < ClassicPeak && MaxMargin > 10 : Peak == 0 && MaxMargin == 10);
	assert(Error <= 24 && Auto.Value(10, true) == 10);
	std::printf("%s: peak correction per 10 ms %.2f -> %.2f, max deviation %.2f, margin 10 -> %d -> %d ms\n",
		Unstable ? "burst" : "stable", ClassicPeak, Peak, Error, MaxMargin, Auto.Value(10, true));
}

// Optional comparison: supply the renamed alpha.4 header using -include.
// git show fe5b64538:src/engine/shared/ero_antiping.h | sed 's/ERO_ANTIPING/OLD_ANTIPING/g;s/EroAntiPing/OldAntiPing/g' > /tmp/oldap.h
template<typename Network, typename Correction, typename Margin>
static void Compare(int Scenario, int Profile, const char *pName)
{
	Network Net;
	Correction C;
	Margin Auto;
	Auto.Enable(true);
	float PrevTarget = 0, PrevDisplay = 0, Peak = 0, Error = 0;
	int LastChange = 0, LastError = -1, MaxMargin = 10;
	for(int Ms = 0; Ms <= 6000; ++Ms)
	{
		const bool Burst = Ms >= 600 && Ms < (Scenario == 1 ? 700 : 2600) && Scenario != 0;
		Net.Sample(Ms, Burst ? 180 : 18, Burst ? 26 : 2);
		Auto.Update(Ms, true, Net.m_Extra);
		MaxMargin = std::max(MaxMargin, Auto.Value(10, true));
		const float Target = !Burst ? 0.f : Scenario == 3 ? 18.f : ((Ms / 100) % 2 ? 12.f : -12.f);
		if(Target != PrevTarget)
		{
			LastChange = Ms;
			if constexpr(requires { C.Correct(Ms, 0, 0, 0, Profile); })
				C.Correct(Ms, PrevTarget - Target, 0, Net.m_Pressure, Profile);
			else
				C.Correct(Ms, PrevTarget - Target, 0, Net.m_Pressure);
			PrevTarget = Target;
		}
		const float Offset = C.m_X * C.Weight(Ms);
		if(std::abs(Offset) > .001f)
			LastError = Ms;
		if(Scenario != 3 || Ms >= 2600)
		{
			Error = std::max(Error, std::abs(Offset));
			if(Ms % 10 == 0)
				Peak = std::max(Peak, std::abs(Target + Offset - PrevDisplay));
		}
		if(Ms % 10 == 0)
			PrevDisplay = Target + Offset;
	}
	const int Recovery = std::max(0, LastError + 1 - LastChange);
	assert(Auto.Value(10, true) == 10);
	if(Profile >= 0)
	{
		assert(Error <= (Profile == RESPONSIVE ? 16.001f : 20.001f));
		assert(Recovery <= (Profile == RESPONSIVE ? 40 : 65));
		assert(Scenario > 1 ? MaxMargin > 10 : MaxMargin == 10);
	}
	std::printf("%d %s step=%.2f error=%.2f recovery=%d margin=%d\n", Scenario, pName, Peak, Error, Recovery, MaxMargin);
}

int main()
{
	for(int Scenario = 0; Scenario < 4; ++Scenario)
	{
#ifdef ENGINE_SHARED_OLD_ANTIPING_H
		Compare<OldAntiPing::CNetwork, OldAntiPing::CCorrection, OldAntiPing::CAutoMargin>(Scenario, -1, "alpha.4");
#endif
		Compare<CNetwork, CCorrection, CAutoMargin>(Scenario, RESPONSIVE, "responsive");
		Compare<CNetwork, CCorrection, CAutoMargin>(Scenario, ADAPTIVE, "adaptive");
	}
	CAutoMargin Margin;
	assert(!Margin.m_Enabled);
	const int Manual = 37;
	Margin.Update(0, true, 8);
	assert(Margin.Value(Manual, true) == Manual);
	Margin.Enable(true);
	Margin.Update(0, true, 8);
	Margin.Update(199, true, 8);
	assert(Margin.Value(Manual, true) == Manual);
	Margin.Update(200, true, 8);
	assert(Margin.Value(Manual, true) == 38);
	Margin.Update(5000, true, 8);
	assert(Margin.Value(Manual, true) == 39);
	for(int I = 1; I <= 10; ++I)
		Margin.Update(5000 + I * 200, true, 100);
	assert(Margin.Value(Manual, true) == 45 && Margin.Value(299, true) == 300);
	assert(Margin.Value(Manual, false) == 10);
	Margin.Update(7200, true, 0);
	assert(Margin.Value(Manual, true) == 44);
	Margin.Enable(false);
	assert(Margin.Value(Manual, true) == Manual && Margin.Value(1, true) == 1);
	Margin.Enable(true);
	Margin.Update(7600, false, 8);
	assert(Margin.Value(Manual, false) == 10 && Margin.m_Applied == 0);
	Margin.Update(8000, true, 8);
	Margin.Update(8200, true, 8);
	Margin.Reset();
	assert(Margin.m_Enabled && Margin.Value(Manual, true) == Manual);
	Replay(false);
	Replay(true);
	CCorrection C;
	assert(C.Weight(0) == 0);
	C.Correct(10, 60, 80, 1);
	assert(C.Weight(10) == 0);
	C.Correct(10, 30, 40, 1);
	assert(std::hypot(C.m_X, C.m_Y) <= 24.001f && C.Weight(110) == 0);
	C.Correct(20, NAN, 0, 0);
	assert(C.Weight(20) == 0 && C.m_X == 0);
	CNetwork N;
	N.Sample(0, -1, -1);
	assert(N.Margin(10) == 10);
	N.Sample(200, 180, -1);
	assert(N.Margin(300) == 300 && N.Margin(10) == 10 && !N.m_Sustained);
	N.Sample(400, 180, -1);
	assert(N.m_Sustained && N.Margin(10) == 11);
	N.Sample(3000, -1, -1);
	assert(N.Margin(10) == 10);
	for(int Ms = 3200; Ms <= 4200; Ms += 200)
		N.Sample(Ms, 10, 30, 3200);
	assert(!N.m_Sustained && N.m_Extra == 0);
	// Alternating near-boundary estimates must not move the margin back and forth.
	CNetwork Band;
	for(int Ms = 0; Ms <= 3000; Ms += 200)
		Band.Sample(Ms, 110, -1);
	assert(Band.m_Extra == 4);
	for(int Ms = 3200; Ms <= 7200; Ms += 200)
	{
		Band.Sample(Ms, Ms % 400 ? 115 : 105, -1);
		assert(Band.m_Extra == 4);
	}
	C.Correct(0, 12, 0, 1, CLASSIC);
	assert(C.Weight(0) == 0);
	for(int T = 0; T <= 1000; T += 10)
		C.Correct(T, 2, 0, 1);
	assert(C.m_X <= 4 && C.Weight(1065) == 0);
	// A second correction reverses the first before it finishes. The
	// visible position must be continuous, including after a missed tick.
	for(int Delay : {10, 20, 40})
	{
		C = {};
		C.Correct(0, -8, 0, 1);
		const float Visible = 8 + C.m_X * C.Weight(Delay);
		C.Correct(Delay, 8, 0, 1);
		assert(std::abs(C.m_X * C.Weight(Delay) - Visible) < .0001f);
		assert(C.Weight(Delay + 65) == 0);
	}
}
