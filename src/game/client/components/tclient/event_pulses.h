#ifndef GAME_CLIENT_COMPONENTS_TCLIENT_EVENT_PULSES_H
#define GAME_CLIENT_COMPONENTS_TCLIENT_EVENT_PULSES_H

#include <engine/client/enums.h>
#include <engine/graphics.h>
#include <engine/shared/protocol.h>

#include <game/client/component.h>

#include <vector>

// draw-only tile impact pulses: when the local/dummy tee lands on collision tiles (solid/unhookable) or crashes into a wall, the impacted tiles briefly offset and settle back (a ghost copy of the tile sprite waves up/down and fades). past events only — no prediction, own tees only.
class CEventPulses : public CComponent
{
	struct SPulse
	{
		int m_TileX = 0;
		int m_TileY = 0;
		unsigned char m_Index = 0;
		float m_Time = 0.0f;
		vec2 m_Offset = vec2(0.0f, 0.0f); // full-amplitude offset (world units)
	};

	struct SClientState
	{
		vec2 m_PrevPos = vec2(0.0f, 0.0f);
		vec2 m_PrevVel = vec2(0.0f, 0.0f);
		bool m_WasGrounded = false;
		bool m_WasActive = false;
		float m_LastPulseTime = -1.0f;
	};

	std::vector<SPulse> m_vPulses;
	SClientState m_aStates[NUM_DUMMIES]{};

	void SampleClient(int Dummy, int ClientId, float Now);

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnNewSnapshot() override;
	void OnRender() override;
};

#endif
