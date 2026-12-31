/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include "particles.h"

#include <base/dbg.h>
#include <base/math.h>
#include <base/time.h>

#include <engine/demo.h>
#include <engine/shared/config.h>
#include <engine/graphics.h>

#include <generated/client_data.h>

#include <game/client/gameclient.h>

CParticles::CParticles()
{
	CParticles::OnReset();
	m_RenderTrail.m_pParts = this;
	m_RenderTrailExtra.m_pParts = this;
	m_RenderExplosions.m_pParts = this;
	m_RenderExtra.m_pParts = this;
	m_RenderGeneral.m_pParts = this;
}

void CParticles::OnReset()
{
	m_NumBursts = 0;
	// reset particles
	for(int i = 0; i < MAX_PARTICLES; i++)
	{
		m_aParticles[i].m_PrevPart = i - 1;
		m_aParticles[i].m_NextPart = i + 1;
	}

	m_aParticles[0].m_PrevPart = 0;
	m_aParticles[MAX_PARTICLES - 1].m_NextPart = -1;
	m_FirstFree = 0;

	for(int &FirstPart : m_aFirstPart)
		FirstPart = -1;
}

void CParticles::Add(int Group, CParticle *pPart, float TimePassed)
{
	if(GameClient()->IsWorldPaused() || GameClient()->IsDemoPlaybackPaused())
	{
		return;
	}

	if(m_FirstFree == -1)
		return;

	// Only sparkle trails and power-up shine. GROUP_EXTRA contains freeze flakes.
	if(g_Config.m_EroCrowdDust && (Group == GROUP_TRAIL_EXTRA || (Group == GROUP_GENERAL && pPart->m_Spr == SPRITE_PART_SLICE)))
	{
		m_DecorationCredit += m_DecorationRate;
		if(m_DecorationCredit < 1.f)
			return;
		m_DecorationCredit -= 1.f;
	}

	// remove from the free list
	int Id = m_FirstFree;
	m_FirstFree = m_aParticles[Id].m_NextPart;
	if(m_FirstFree != -1)
		m_aParticles[m_FirstFree].m_PrevPart = -1;

	// copy data
	m_aParticles[Id] = *pPart;

	// insert to the group list
	m_aParticles[Id].m_PrevPart = -1;
	m_aParticles[Id].m_NextPart = m_aFirstPart[Group];
	if(m_aFirstPart[Group] != -1)
		m_aParticles[m_aFirstPart[Group]].m_PrevPart = Id;
	m_aFirstPart[Group] = Id;

	// set some parameters
	m_aParticles[Id].m_Life = TimePassed;
}

void CParticles::Update(float TimePassed)
{
	if(TimePassed <= 0.0f)
		return;

	for(int i = m_NumBursts - 1; i >= 0; --i)
	{
		m_aBursts[i].m_Age += TimePassed * 1000.f / g_Config.m_EroDissolveMs;
		if(!g_Config.m_EroDissolve || m_aBursts[i].m_Age >= 1.f)
			m_aBursts[i] = m_aBursts[--m_NumBursts];
	}
	m_FrictionFraction += TimePassed;

	if(m_FrictionFraction > 2.0f) // safety measure
		m_FrictionFraction = 0;

	int FrictionCount = 0;
	while(m_FrictionFraction > 0.05f)
	{
		FrictionCount++;
		m_FrictionFraction -= 0.05f;
	}

	for(int &FirstPart : m_aFirstPart)
	{
		int i = FirstPart;
		while(i != -1)
		{
			int Next = m_aParticles[i].m_NextPart;
			m_aParticles[i].m_Vel.y += m_aParticles[i].m_Gravity * TimePassed;

			for(int f = 0; f < FrictionCount; f++) // apply friction
				m_aParticles[i].m_Vel *= m_aParticles[i].m_Friction;

			// move the point
			vec2 Vel = m_aParticles[i].m_Vel * TimePassed;
			if(m_aParticles[i].m_Collides)
			{
				Collision()->MovePoint(&m_aParticles[i].m_Pos, &Vel, random_float(0.1f, 1.0f), nullptr);
			}
			else
			{
				m_aParticles[i].m_Pos += Vel;
			}
			m_aParticles[i].m_Vel = Vel * (1.0f / TimePassed);

			m_aParticles[i].m_Life += TimePassed;
			m_aParticles[i].m_Rot += TimePassed * m_aParticles[i].m_Rotspeed;

			// check particle death
			if(m_aParticles[i].m_Life > m_aParticles[i].m_LifeSpan)
			{
				// remove it from the group list
				if(m_aParticles[i].m_PrevPart != -1)
					m_aParticles[m_aParticles[i].m_PrevPart].m_NextPart = m_aParticles[i].m_NextPart;
				else
					FirstPart = m_aParticles[i].m_NextPart;

				if(m_aParticles[i].m_NextPart != -1)
					m_aParticles[m_aParticles[i].m_NextPart].m_PrevPart = m_aParticles[i].m_PrevPart;

				// insert to the free list
				if(m_FirstFree != -1)
					m_aParticles[m_FirstFree].m_PrevPart = i;
				m_aParticles[i].m_PrevPart = -1;
				m_aParticles[i].m_NextPart = m_FirstFree;
				m_FirstFree = i;
			}

			i = Next;
		}
	}
}

void CParticles::OnRender()
{
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;

	if(g_Config.m_EroCrowdDust)
	{
		const auto Screen = Graphics()->GetScreen();
		int Count = 0;
		for(int i = 0; i < MAX_CLIENTS; ++i)
			if(GameClient()->m_Snap.m_aCharacters[i].m_Active && Screen.Inside(GameClient()->m_aClients[i].m_RenderPos))
				++Count;
		const float Target = std::clamp(8.f / std::max(1, Count), 0.25f, 1.f);
		m_DecorationRate += (Target - m_DecorationRate) * (1.f - std::exp(-4.f * Client()->RenderFrameTime()));
	}
	else
		m_DecorationRate = 1.f;
	set_new_tick();
	const int64_t Now = time();
	Update((float)((Now - m_LastRenderTime) / (double)time_freq()) * GameClient()->GetAnimationPlaybackSpeed());
	m_LastRenderTime = Now;
}

void CParticles::OnInit()
{
	Graphics()->QuadsSetRotation(0);
	Graphics()->SetColor(1.f, 1.f, 1.f, 1.f);

	m_ParticleQuadContainerIndex = Graphics()->CreateQuadContainer(false);

	for(int i = 0; i <= (SPRITE_PART9 - SPRITE_PART_SLICE); ++i)
	{
		Graphics()->QuadsSetSubset(0, 0, 1, 1);
		Graphics()->QuadContainerAddSprite(m_ParticleQuadContainerIndex, 1.f);
	}
	Graphics()->QuadContainerUpload(m_ParticleQuadContainerIndex);

	m_ExtraParticleQuadContainerIndex = Graphics()->CreateQuadContainer(false);

	for(int i = 0; i <= (SPRITE_PART_SPARKLE - SPRITE_PART_SNOWFLAKE); ++i)
	{
		Graphics()->QuadsSetSubset(0, 0, 1, 1);
		Graphics()->QuadContainerAddSprite(m_ExtraParticleQuadContainerIndex, 1.f);
	}

	Graphics()->QuadContainerUpload(m_ExtraParticleQuadContainerIndex);
}

static bool ParticleIsVisibleOnScreen(CScreenRect ScreenRect, const vec2 &CurPos, float CurSize)
{
	// for simplicity assume the worst case rotation, that increases the bounding box around the particle by its diagonal
	const float SqrtOf2 = std::sqrt(2);
	CurSize = SqrtOf2 * CurSize;

	// always uses the mid of the particle
	float SizeHalf = CurSize / 2;
	ScreenRect.Expand(SizeHalf);

	return ScreenRect.Inside(CurPos);
}

void CParticles::AddDissolve(vec2 Pos, float Alpha)
{
	if(Alpha > 0.f && g_Config.m_EroDissolvePower && m_NumBursts < int(std::size(m_aBursts)))
		m_aBursts[m_NumBursts++] = {Pos, Alpha, 0.f};
}

// The same deterministic shapes run in the world and in the settings preview.
// They use the existing particle clock and never consume gameplay randomness.
void CParticles::DrawDissolve(vec2 Pos, float Age, float Alpha, float Scale)
{
	const int Mode = g_Config.m_EroDissolve;
	const int Count = (24 * g_Config.m_EroDissolvePower + 99) / 100;
	if(!Mode || Count == 0 || Age >= 1.f)
		return;
	const float Hue = g_Config.m_EroDissolveHue / 360.f;
	const ColorRGBA Tint = color_cast<ColorRGBA>(ColorHSLA(Hue, .8f, .69f));
	const float Ease = Age * (2.f - Age);
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	for(int i = 0; i < Count; ++i)
	{
		const float A = i * 2.399963f;
		const float Seed = ((i * 13 + 5) % 23) / 23.f;
		const vec2 Dir(std::cos(A), std::sin(A));
		vec2 Offset = Dir * (6.f + 16.f * Seed);
		float W = 4.f + 4.f * Seed, H = W, Rotation = 0.f;
		switch(Mode)
		{
		case 1:
			Offset += vec2(10.f * std::sin(A + Age * 3.f), -42.f * (Seed + .35f)) * Age;
			W = H = W * (1.f - Age);
			Rotation = A + Age;
			break;
		case 2:
			Offset += vec2(22.f * std::sin(A + Age * 5.f), 55.f * Age * Age - 24.f * Age);
			W *= .48f + .28f * std::sin(8.f * Age + A);
			H *= 1.6f;
			Rotation = A + 4.f * Age;
			break;
		case 3:
			Offset += Dir * (40.f * Ease * (.5f + Seed));
			Rotation = A;
			W *= 2.1f * (1.f - Age);
			H *= .42f;
			break;
		case 4:
			Offset += Dir * (31.f * Ease);
			Offset.x = std::round(Offset.x / 6.f) * 6.f;
			Offset.y = std::round(Offset.y / 6.f) * 6.f;
			W = H = 6.f;
			break;
		}
		Graphics()->QuadsSetRotation(Rotation);
		Graphics()->SetColor(Tint.WithAlpha(Alpha * (1.f - Age * Age) * (.62f + .38f * Seed)));
		const vec2 P = Pos + Offset * Scale;
		IGraphics::CQuadItem Quad(P.x, P.y, W * Scale, H * Scale);
		Graphics()->QuadsDraw(&Quad, 1);
	}
	Graphics()->QuadsSetRotation(0.f);
	Graphics()->SetColor(1.f, 1.f, 1.f, 1.f);
	Graphics()->QuadsEnd();
}

void CParticles::RenderGroup(int Group)
{
	if(Group == GROUP_GENERAL && m_NumBursts)
	{
		auto Screen = Graphics()->GetScreen();
		Screen.Expand(96.f);
		for(int i = 0; i < m_NumBursts; ++i)
		{
			const auto &B = m_aBursts[i];
			if(Screen.Inside(B.m_Pos))
				DrawDissolve(B.m_Pos, B.m_Age, B.m_Alpha, 1.f);
		}
	}
	if(m_aFirstPart[Group] == -1)
		return;
	const CScreenRect ScreenRect = Graphics()->GetScreen();
	Graphics()->SetClarity(vec4(0, 0, (g_Config.m_EroDustSat - 100) * 0.01f, 0));
	IGraphics::CTextureHandle *aParticles = GameClient()->m_ParticlesSkin.m_aSpriteParticles;
	int FirstParticleOffset = SPRITE_PART_SLICE;
	int ParticleQuadContainerIndex = m_ParticleQuadContainerIndex;
	if(Group == GROUP_EXTRA || Group == GROUP_TRAIL_EXTRA)
	{
		aParticles = GameClient()->m_ExtrasSkin.m_aSpriteParticles;
		FirstParticleOffset = SPRITE_PART_SNOWFLAKE;
		ParticleQuadContainerIndex = m_ExtraParticleQuadContainerIndex;
	}

	// don't use the buffer methods here, else the old renderer gets many draw calls
	if(Graphics()->IsQuadContainerBufferingEnabled())
	{
		int i = m_aFirstPart[Group];

		static IGraphics::SRenderSpriteInfo s_aParticleRenderInfo[MAX_PARTICLES];

		int CurParticleRenderCount = 0;

		// batching makes sense for stuff like ninja particles
		ColorRGBA LastColor;
		int LastQuadOffset = 0;

		while(i != -1)
		{
			int QuadOffset = m_aParticles[i].m_Spr;
			float a = m_aParticles[i].m_Life / m_aParticles[i].m_LifeSpan;
			vec2 p = m_aParticles[i].m_Pos;
			float Size = mix(m_aParticles[i].m_StartSize, m_aParticles[i].m_EndSize, a);
			float Alpha = m_aParticles[i].m_Color.a;
			if(m_aParticles[i].m_UseAlphaFading)
			{
				Alpha = mix(m_aParticles[i].m_StartAlpha, m_aParticles[i].m_EndAlpha, a);
			}

			// the current position, respecting the size, is inside the viewport, render it, else ignore
			if(ParticleIsVisibleOnScreen(ScreenRect, p, Size))
			{
				if(!CurParticleRenderCount || (size_t)CurParticleRenderCount == GRAPHICS_MAX_PARTICLES_RENDER_COUNT || LastColor.r != m_aParticles[i].m_Color.r || LastColor.g != m_aParticles[i].m_Color.g || LastColor.b != m_aParticles[i].m_Color.b || LastColor.a != Alpha || LastQuadOffset != QuadOffset)
				{
					if(CurParticleRenderCount)
					{
						dbg_assert(LastQuadOffset >= FirstParticleOffset, "Invalid particle offsets: %d < %d", LastQuadOffset, FirstParticleOffset);
						Graphics()->TextureSet(aParticles[LastQuadOffset - FirstParticleOffset]);
						Graphics()->RenderQuadContainerAsSpriteMultiple(ParticleQuadContainerIndex, LastQuadOffset - FirstParticleOffset, CurParticleRenderCount, s_aParticleRenderInfo);
					}
					CurParticleRenderCount = 0;
					LastQuadOffset = QuadOffset;

					Graphics()->SetColor(
						m_aParticles[i].m_Color.r,
						m_aParticles[i].m_Color.g,
						m_aParticles[i].m_Color.b,
						Alpha);

					LastColor.r = m_aParticles[i].m_Color.r;
					LastColor.g = m_aParticles[i].m_Color.g;
					LastColor.b = m_aParticles[i].m_Color.b;
					LastColor.a = Alpha;
				}

				s_aParticleRenderInfo[CurParticleRenderCount].m_Pos[0] = p.x;
				s_aParticleRenderInfo[CurParticleRenderCount].m_Pos[1] = p.y;
				s_aParticleRenderInfo[CurParticleRenderCount].m_Scale = Size;
				s_aParticleRenderInfo[CurParticleRenderCount].m_Rotation = m_aParticles[i].m_Rot;

				++CurParticleRenderCount;
			}

			i = m_aParticles[i].m_NextPart;
		}

		if(CurParticleRenderCount > 0)
		{
			dbg_assert(LastQuadOffset >= FirstParticleOffset, "Invalid particle offsets: %d < %d", LastQuadOffset, FirstParticleOffset);
			Graphics()->TextureSet(aParticles[LastQuadOffset - FirstParticleOffset]);
			Graphics()->RenderQuadContainerAsSpriteMultiple(ParticleQuadContainerIndex, LastQuadOffset - FirstParticleOffset, CurParticleRenderCount, s_aParticleRenderInfo);
		}
	}
	else
	{
		int i = m_aFirstPart[Group];

		Graphics()->WrapClamp();

		while(i != -1)
		{
			float a = m_aParticles[i].m_Life / m_aParticles[i].m_LifeSpan;
			vec2 p = m_aParticles[i].m_Pos;
			float Size = mix(m_aParticles[i].m_StartSize, m_aParticles[i].m_EndSize, a);
			float Alpha = m_aParticles[i].m_Color.a;
			if(m_aParticles[i].m_UseAlphaFading)
			{
				Alpha = mix(m_aParticles[i].m_StartAlpha, m_aParticles[i].m_EndAlpha, a);
			}

			// the current position, respecting the size, is inside the viewport, render it, else ignore
			if(ParticleIsVisibleOnScreen(ScreenRect, p, Size))
			{
				Graphics()->TextureSet(aParticles[m_aParticles[i].m_Spr - FirstParticleOffset]);
				Graphics()->QuadsBegin();

				Graphics()->QuadsSetRotation(m_aParticles[i].m_Rot);

				Graphics()->SetColor(
					m_aParticles[i].m_Color.r,
					m_aParticles[i].m_Color.g,
					m_aParticles[i].m_Color.b,
					Alpha);

				IGraphics::CQuadItem QuadItem(p.x, p.y, Size, Size);
				Graphics()->QuadsDraw(&QuadItem, 1);
				Graphics()->QuadsEnd();
			}

			i = m_aParticles[i].m_NextPart;
		}
		Graphics()->WrapNormal();
	}
	Graphics()->SetClarity({});
}
