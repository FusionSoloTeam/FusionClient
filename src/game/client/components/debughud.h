/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#ifndef GAME_CLIENT_COMPONENTS_DEBUGHUD_H
#define GAME_CLIENT_COMPONENTS_DEBUGHUD_H
#include <engine/client/client.h>
#include <engine/client/graph.h>

#include <game/client/component.h>

class CDebugHud : public CComponent
{
	void RenderNetCorrections();
	void RenderTuning();
	void RenderHint();
	void RenderFrametimeGraph();

	CGraph m_RampGraph;
	CGraph m_ZoomedInGraph;
	CGraph m_FrameGraph;
	float m_aFrameTimes[240] = {};
	int m_FrameTimeIndex = 0;
	int m_FrameTimeCount = 0;
	float m_SpeedTurningPoint;
	float m_MiddleOfZoomedInGraph;
	float m_OldVelrampStart;
	float m_OldVelrampRange;
	float m_OldVelrampCurvature;

public:
	CDebugHud();
	int Sizeof() const override { return sizeof(*this); }
	void OnRender() override;
};

#endif
