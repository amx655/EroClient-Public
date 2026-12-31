#include "freezebars.h"

#include <game/client/gameclient.h>

namespace
{
ColorRGBA IndicatorColor(float Progress, float Alpha)
{
	if(g_Config.m_EroTimerGradient && Progress >= 0.f)
	{
		const ColorRGBA Cold(.34f, .82f, 1.f, Alpha), Warm(1.f, .85f, .22f, Alpha), Ready(.32f, 1.f, .52f, Alpha);
		const auto &A = Progress > .5f ? Warm : Ready;
		const auto &B = Progress > .5f ? Cold : Warm;
		const float T = Progress > .5f ? 2.f * Progress - 1.f : 2.f * Progress;
		return ColorRGBA(mix(A.r, B.r, T), mix(A.g, B.g, T), mix(A.b, B.b, T), Alpha);
	}
	if(g_Config.m_EroTimerHue < 0)
		return ColorRGBA(1.f, 1.f, 1.f, Alpha);
	return color_cast<ColorRGBA>(ColorHSLA(g_Config.m_EroTimerHue / 360.f, .86f, .68f)).WithAlpha(Alpha);
}
}

void CFreezeBars::DrawDigits(float X, float Y, float Seconds, float Progress, float Alpha, bool Preview)
{
	char aText[24];
	if(Seconds < 0.f)
		str_copy(aText, "∞");
	else
		str_format(aText, sizeof(aText), "%.1f", std::ceil(Seconds * 10.f) / 10.f);

	const float Size = (Preview ? 14.f : 20.f) * g_Config.m_EroTimerSize * .01f;
	auto *pText = TextRender();
	const float Width = pText->TextWidth(Size, aText);
	CLabel Box{X - Width * .5f - Size * .25f, Y, Width + Size * .5f, Size * 1.35f};
	if(!Preview)
	{
		// Self first, then stable client order. Advance past all colliding rows.
		for(int Pass = 0; Pass < m_LabelCount; ++Pass)
		{
			const float OldY = Box.m_Y;
			for(int i = 0; i < m_LabelCount; ++i)
			{
				const auto &B = m_aLabels[i];
				if(Box.m_X < B.m_X + B.m_W && B.m_X < Box.m_X + Box.m_W &&
					Box.m_Y < B.m_Y + B.m_H && B.m_Y < Box.m_Y + Box.m_H)
					Box.m_Y = B.m_Y + B.m_H + 2.f;
			}
			if(OldY == Box.m_Y)
				break;
		}
		m_aLabels[m_LabelCount++] = Box;
	}
	if(g_Config.m_EroTimerStyle == 2)
		Graphics()->DrawRect(Box.m_X, Box.m_Y, Box.m_W, Box.m_H, ColorRGBA(.04f, .045f, .08f, Alpha * .68f), IGraphics::CORNER_ALL, Size * .28f);
	const auto OldColor = pText->GetTextColor();
	const auto OldOutline = pText->GetTextOutlineColor();
	pText->TextColor(IndicatorColor(Progress, Alpha));
	pText->TextOutlineColor(0.f, 0.f, 0.f, g_Config.m_EroTimerStyle == 1 ? .95f : 0.f);
	pText->Text(X - Width * .5f, Box.m_Y + Size * .1f, Size, aText, -1.f);
	pText->TextColor(OldColor);
	pText->TextOutlineColor(OldOutline);
}

void CFreezeBars::Preview(float X, float Y, float Progress)
{
	if(!g_Config.m_ClShowFreezeBars)
		return;
	const float Alpha = g_Config.m_EroTimerAlpha * .01f;
	const float Scale = g_Config.m_EroTimerSize * .01f;
	if(g_Config.m_EroTimerDigits)
		DrawDigits(X, Y, 3.f * Progress, Progress, Alpha, true);
	else
		RenderFreezeBarPos(X - 24.f * Scale, Y, 48.f * Scale, 12.f * Scale, Progress, Alpha);
}

void CFreezeBars::RenderFreezeBar(const int ClientId)
{
	const bool Own = ClientId == GameClient()->m_Snap.m_LocalClientId;
	const bool Other = GameClient()->IsOtherTeam(ClientId);
	if(!Own && (g_Config.m_EroTimerScope == 0 || (g_Config.m_EroTimerScope == 1 && Other)))
		return;

	const auto &Snap = GameClient()->m_Snap.m_aCharacters[ClientId];
	const auto &Core = GameClient()->m_aClients[ClientId].m_RegularPredicted;
	const vec2 Pos = GameClient()->m_aClients[ClientId].m_RenderPos;
	const int Tick = Client()->GameTick(g_Config.m_ClDummy);
	float Alpha = g_Config.m_EroTimerAlpha * .01f;
	if(Other)
		Alpha *= g_Config.m_ClShowOthersAlpha * .01f;
	if(Alpha <= 0.f)
		return;

	if(g_Config.m_EroTimerDigits)
	{
		if(!Snap.m_HasExtendedData || !Snap.m_HasExtendedDisplayInfo)
			return;
		const auto &Data = Snap.m_ExtendedData;
		if(Data.m_FreezeEnd == -1)
			DrawDigits(Pos.x, Pos.y + 30.f, -1.f, -1.f, Alpha, false);
		else if(Data.m_FreezeEnd > Tick && Data.m_FreezeEnd > 0 && Client()->GameTickSpeed() > 0)
		{
			const int64_t Left = int64_t(Data.m_FreezeEnd) - Tick;
			const int64_t Total = int64_t(Data.m_FreezeEnd) - Data.m_FreezeStart;
			const float Progress = Data.m_FreezeStart > 0 && Total >= Left ? float(Left) / Total : -1.f;
			DrawDigits(Pos.x, Pos.y + 30.f, float(Left) / Client()->GameTickSpeed(), Progress, Alpha, false);
		}
		return;
	}

	if(Core.m_FreezeEnd <= 0 || Core.m_FreezeStart == 0 || Core.m_FreezeEnd <= Core.m_FreezeStart || !Snap.m_HasExtendedDisplayInfo)
		return;
	if(Core.m_IsInFreeze)
		Alpha *= g_Config.m_ClFreezeBarsAlphaInsideFreeze * .01f;
	const int64_t Max = int64_t(Core.m_FreezeEnd) - Core.m_FreezeStart;
	const float Progress = std::clamp<int64_t>(int64_t(Core.m_FreezeEnd) - Tick, 0, Max) / float(Max);
	const float Scale = g_Config.m_EroTimerSize * .01f;
	if(Progress > 0.f && Alpha > 0.f)
		RenderFreezeBarPos(Pos.x - 32.f * Scale, Pos.y + 32.f, 64.f * Scale, 16.f * Scale, Progress, Alpha);
}

void CFreezeBars::RenderFreezeBarPos(float x, const float y, const float Width, const float Height, float Progress, const float Alpha)
{
	Progress = std::clamp(Progress, 0.0f, 1.0f);
	const ColorRGBA Tint = IndicatorColor(Progress, Alpha);

	// what percentage of the end pieces is used for the progress indicator and how much is the rest
	// half of the ends are used for the progress display
	const float RestPct = 0.5f;
	const float ProgPct = 0.5f;

	const float EndWidth = Height; // to keep the correct scale - the height of the sprite is as long as the width
	const float BarHeight = Height;
	const float WholeBarWidth = Width;
	const float MiddleBarWidth = WholeBarWidth - (EndWidth * 2.0f);
	const float EndProgressWidth = EndWidth * ProgPct;
	const float EndRestWidth = EndWidth * RestPct;
	const float ProgressBarWidth = WholeBarWidth - (EndProgressWidth * 2.0f);
	const float EndProgressProportion = EndProgressWidth / ProgressBarWidth;
	const float MiddleProgressProportion = MiddleBarWidth / ProgressBarWidth;

	// beginning piece
	float BeginningPieceProgress = 1;
	if(Progress <= EndProgressProportion)
	{
		BeginningPieceProgress = Progress / EndProgressProportion;
	}

	// full
	Graphics()->WrapClamp();
	Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudFreezeBarFullLeft);
	Graphics()->QuadsBegin();
	Graphics()->SetColor(Tint);
	// Subset: top_l, top_m, btm_m, btm_l
	Graphics()->QuadsSetSubsetFree(0, 0, RestPct + ProgPct * BeginningPieceProgress, 0, RestPct + ProgPct * BeginningPieceProgress, 1, 0, 1);
	IGraphics::CQuadItem QuadFullBeginning(x, y, EndRestWidth + EndProgressWidth * BeginningPieceProgress, BarHeight);
	Graphics()->QuadsDrawTL(&QuadFullBeginning, 1);
	Graphics()->QuadsEnd();

	// empty
	if(BeginningPieceProgress < 1.0f)
	{
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudFreezeBarEmptyRight);
		Graphics()->QuadsBegin();
		Graphics()->SetColor(Tint);
		// Subset: top_m, top_l, btm_l, btm_m | it is mirrored on the horizontal axe and rotated 180 degrees
		Graphics()->QuadsSetSubsetFree(ProgPct - ProgPct * BeginningPieceProgress, 0, 0, 0, 0, 1, ProgPct - ProgPct * BeginningPieceProgress, 1);
		IGraphics::CQuadItem QuadEmptyBeginning(x + EndRestWidth + EndProgressWidth * BeginningPieceProgress, y, EndProgressWidth * (1.0f - BeginningPieceProgress), BarHeight);
		Graphics()->QuadsDrawTL(&QuadEmptyBeginning, 1);
		Graphics()->QuadsEnd();
	}

	// middle piece
	x += EndWidth;

	float MiddlePieceProgress = 1;
	if(Progress <= EndProgressProportion + MiddleProgressProportion)
	{
		if(Progress <= EndProgressProportion)
		{
			MiddlePieceProgress = 0;
		}
		else
		{
			MiddlePieceProgress = (Progress - EndProgressProportion) / MiddleProgressProportion;
		}
	}

	const float FullMiddleBarWidth = MiddleBarWidth * MiddlePieceProgress;
	const float EmptyMiddleBarWidth = MiddleBarWidth - FullMiddleBarWidth;

	// full freeze bar
	Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudFreezeBarFull);
	Graphics()->QuadsBegin();
	Graphics()->SetColor(Tint);
	// select the middle portion of the sprite so we don't get edge bleeding
	if(FullMiddleBarWidth <= EndWidth)
	{
		// prevent pixel puree, select only a small slice
		// Subset: top_l, top_m, btm_m, btm_l
		Graphics()->QuadsSetSubsetFree(0, 0, FullMiddleBarWidth / EndWidth, 0, FullMiddleBarWidth / EndWidth, 1, 0, 1);
	}
	else
	{
		// Subset: top_l, top_r, btm_r, btm_l
		Graphics()->QuadsSetSubsetFree(0, 0, 1, 0, 1, 1, 0, 1);
	}
	IGraphics::CQuadItem QuadFull(x, y, FullMiddleBarWidth, BarHeight);
	Graphics()->QuadsDrawTL(&QuadFull, 1);
	Graphics()->QuadsEnd();

	// empty freeze bar
	Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudFreezeBarEmpty);
	Graphics()->QuadsBegin();
	Graphics()->SetColor(Tint);
	// select the middle portion of the sprite so we don't get edge bleeding
	if(EmptyMiddleBarWidth <= EndWidth)
	{
		// prevent pixel puree, select only a small slice
		// Subset: top_m, top_l, btm_l, btm_m | it is mirrored on the horizontal axe and rotated 180 degrees
		Graphics()->QuadsSetSubsetFree(EmptyMiddleBarWidth / EndWidth, 0, 0, 0, 0, 1, EmptyMiddleBarWidth / EndWidth, 1);
	}
	else
	{
		// Subset: top_r, top_l, btm_l, btm_r | it is mirrored on the horizontal axe and rotated 180 degrees
		Graphics()->QuadsSetSubsetFree(1, 0, 0, 0, 0, 1, 1, 1);
	}

	IGraphics::CQuadItem QuadEmpty(x + FullMiddleBarWidth, y, EmptyMiddleBarWidth, BarHeight);
	Graphics()->QuadsDrawTL(&QuadEmpty, 1);
	Graphics()->QuadsEnd();

	// end piece
	x += MiddleBarWidth;
	float EndingPieceProgress = 1;
	if(Progress <= 1)
	{
		if(Progress <= (EndProgressProportion + MiddleProgressProportion))
		{
			EndingPieceProgress = 0;
		}
		else
		{
			EndingPieceProgress = (Progress - EndProgressProportion - MiddleProgressProportion) / EndProgressProportion;
		}
	}
	if(EndingPieceProgress > 0.0f)
	{
		// full
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudFreezeBarFullLeft);
		Graphics()->QuadsBegin();
		Graphics()->SetColor(Tint);
		// Subset: top_r, top_m, btm_m, btm_r | it is mirrored on the horizontal axe and rotated 180 degrees
		Graphics()->QuadsSetSubsetFree(1, 0, 1.0f - ProgPct * EndingPieceProgress, 0, 1.0f - ProgPct * EndingPieceProgress, 1, 1, 1);
		IGraphics::CQuadItem QuadFullEnding(x, y, EndProgressWidth * EndingPieceProgress, BarHeight);
		Graphics()->QuadsDrawTL(&QuadFullEnding, 1);
		Graphics()->QuadsEnd();
	}
	// empty
	Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudFreezeBarEmptyRight);
	Graphics()->QuadsBegin();
	Graphics()->SetColor(Tint);
	// Subset: top_m, top_r, btm_r, btm_m
	Graphics()->QuadsSetSubsetFree(ProgPct - ProgPct * (1.0f - EndingPieceProgress), 0, 1, 0, 1, 1, ProgPct - ProgPct * (1.0f - EndingPieceProgress), 1);
	IGraphics::CQuadItem QuadEmptyEnding(x + EndProgressWidth * EndingPieceProgress, y, EndProgressWidth * (1.0f - EndingPieceProgress) + EndRestWidth, BarHeight);
	Graphics()->QuadsDrawTL(&QuadEmptyEnding, 1);
	Graphics()->QuadsEnd();

	Graphics()->QuadsSetSubset(0, 0, 1, 1);
	Graphics()->SetColor(1.f, 1.f, 1.f, 1.f);
	Graphics()->WrapNormal();
}

inline bool CFreezeBars::IsPlayerInfoAvailable(int ClientId) const
{
	return GameClient()->m_Snap.m_aCharacters[ClientId].m_Active &&
	       GameClient()->m_Snap.m_apPrevPlayerInfos[ClientId] != nullptr &&
	       GameClient()->m_Snap.m_apPlayerInfos[ClientId] != nullptr;
}

void CFreezeBars::OnRender()
{
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;

	if(!g_Config.m_ClShowFreezeBars)
	{
		return;
	}
	// get screen edges to avoid rendering offscreen
	CScreenRect ScreenRect = Graphics()->GetScreen();
	// expand the edges to prevent popping in/out onscreen
	//
	// it is assumed that the tee with the freeze bar fit into a 240x240 box centered on the tee
	// this may need to be changed or calculated differently in the future
	constexpr float BorderBuffer = 120.0f;
	ScreenRect.Expand(BorderBuffer);

	int LocalClientId = GameClient()->m_Snap.m_LocalClientId;

	m_LabelCount = 0;
	if(g_Config.m_EroTimerDigits && LocalClientId >= 0 && IsPlayerInfoAvailable(LocalClientId))
		RenderFreezeBar(LocalClientId);
	for(int ClientId = 0; ClientId < MAX_CLIENTS; ClientId++)
	{
		if(ClientId == LocalClientId || !IsPlayerInfoAvailable(ClientId))
		{
			continue;
		}

		//don't render if the tee is offscreen
		if(!ScreenRect.Inside(GameClient()->m_aClients[ClientId].m_RenderPos))
		{
			continue;
		}

		RenderFreezeBar(ClientId);
	}
	if(!g_Config.m_EroTimerDigits && LocalClientId != -1 && IsPlayerInfoAvailable(LocalClientId))
	{
		RenderFreezeBar(LocalClientId);
	}
}
