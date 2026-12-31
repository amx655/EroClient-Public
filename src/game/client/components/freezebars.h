#ifndef GAME_CLIENT_COMPONENTS_FREEZEBARS_H
#define GAME_CLIENT_COMPONENTS_FREEZEBARS_H
#include <game/client/component.h>
#include <engine/shared/protocol.h>

class CFreezeBars : public CComponent
{
	struct CLabel
	{
		float m_X, m_Y, m_W, m_H;
	};
	CLabel m_aLabels[MAX_CLIENTS];
	int m_LabelCount = 0;
	void RenderFreezeBar(int ClientId);
	void DrawDigits(float X, float Y, float Seconds, float Progress, float Alpha, bool Preview);
	void RenderFreezeBarPos(float x, float y, float Width, float Height, float Progress, float Alpha = 1.0f);
	bool IsPlayerInfoAvailable(int ClientId) const;

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnRender() override;
	void Preview(float X, float Y, float Progress);
};

#endif
