#include "event_pulses.h"

#include <base/math.h>
#include <base/time.h>

#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/gameclient.h>
#include <game/client/render.h>
#include <game/collision.h>
#include <game/map/render_map.h>
#include <game/mapitems.h>

#include <algorithm>

namespace
{
constexpr float PULSE_DURATION = 0.45f;
constexpr int IMPACT_VEL = 1100; // fixed-point velocity (1/256 per tick) ~215 u/s
constexpr float TEE_HALF = 28.0f;
// snapped positions are integer-quantized and a resting tee can sit 1px above the tile boundary, so the exact edge can fall in the air tile above on the contact tick; probe past the edge, still below the >4 units/tick impact travel
constexpr float TILE_PROBE = 2.0f;

// do not use ccollision::getmapindex() here: it returns -1 for plain solid/nohook tiles (only special tiles via tileexists() get an index)
int TileAt(const CCollision *pCollision, int TileX, int TileY)
{
	if(pCollision == nullptr)
		return TILE_AIR;
	const int Width = pCollision->GetWidth();
	const int Height = pCollision->GetHeight();
	if(TileX < 0 || TileY < 0 || TileX >= Width || TileY >= Height)
		return TILE_AIR;
	return pCollision->GetTileIndex(TileY * Width + TileX);
}

bool IsPulseTile(const CCollision *pCollision, int TileX, int TileY)
{
	const int Index = TileAt(pCollision, TileX, TileY);
	return Index == TILE_SOLID || Index == TILE_NOHOOK;
}

unsigned char PulseTileIndex(const CCollision *pCollision, int TileX, int TileY)
{
	const int Index = TileAt(pCollision, TileX, TileY);
	if(Index != TILE_SOLID && Index != TILE_NOHOOK)
		return TILE_SOLID;
	return (unsigned char)Index;
}
} // namespace

void CEventPulses::SampleClient(int Dummy, int ClientId, float Now)
{
	if(ClientId < 0 || ClientId >= MAX_CLIENTS)
		return;
	SClientState &State = m_aStates[Dummy];
	const bool Active = GameClient()->m_Snap.m_aCharacters[ClientId].m_Active;
	if(!Active)
	{
		State.m_WasActive = false;
		State.m_WasGrounded = false;
		return;
	}

	const CNetObj_Character &Char = GameClient()->m_aClients[ClientId].m_Snapped;
	const vec2 Pos((float)Char.m_X, (float)Char.m_Y);
	const vec2 Vel((float)Char.m_VelX, (float)Char.m_VelY);
	const CCollision *pCollision = GameClient()->Collision();

	const bool Frozen = GameClient()->m_aClients[ClientId].m_DeepFrozen || GameClient()->m_aClients[ClientId].m_LiveFrozen;

	// grounded: collision tile under the tees bottom edge
	bool Grounded = false;
	if(pCollision != nullptr)
	{
		const int TileY = (int)floor((Pos.y + TEE_HALF + TILE_PROBE) / 32.0f);
		const int TileX0 = (int)floor((Pos.x - TEE_HALF) / 32.0f);
		const int TileX1 = (int)floor((Pos.x + TEE_HALF) / 32.0f);
		for(int TileX = TileX0; TileX <= TileX1 && !Grounded; TileX++)
			Grounded = IsPulseTile(pCollision, TileX, TileY);
	}

	const bool CooldownReady = State.m_LastPulseTime < 0.0f || Now - State.m_LastPulseTime >= 0.25f;

	// landing: was falling fast, now grounded
	if(g_Config.m_FcEventPulses && g_Config.m_FcEventPulseLanding && State.m_WasActive && !State.m_WasGrounded && Grounded && State.m_PrevVel.y > IMPACT_VEL && !Frozen && CooldownReady && pCollision != nullptr)
	{
		const int TileY = (int)floor((Pos.y + TEE_HALF + TILE_PROBE) / 32.0f);
		const int TileX0 = (int)floor((Pos.x - TEE_HALF) / 32.0f);
		const int TileX1 = (int)floor((Pos.x + TEE_HALF) / 32.0f);
		for(int TileX = TileX0; TileX <= TileX1; TileX++)
		{
			if(IsPulseTile(pCollision, TileX, TileY))
				m_vPulses.push_back({TileX, TileY, PulseTileIndex(pCollision, TileX, TileY), Now, vec2(0.0f, -9.0f)});
		}
		State.m_LastPulseTime = Now;
	}
	// wall crash: was moving horizontally fast, now nearly stopped against a wall
	else if(g_Config.m_FcEventPulses && g_Config.m_FcEventPulseWall && State.m_WasActive && !Frozen && CooldownReady && pCollision != nullptr)
	{
		const float PrevVx = State.m_PrevVel.x;
		const float CrashDir = PrevVx > 0 ? 1.0f : -1.0f;
		if(abs(PrevVx) > IMPACT_VEL && abs(Vel.x) < abs(PrevVx) * 0.35f)
		{
			const int TileX = (int)floor((Pos.x + CrashDir * (TEE_HALF + TILE_PROBE)) / 32.0f);
			const int TileY0 = (int)floor((Pos.y - TEE_HALF) / 32.0f);
			const int TileY1 = (int)floor((Pos.y + TEE_HALF) / 32.0f);
			bool AnyTile = false;
			for(int TileY = TileY0; TileY <= TileY1; TileY++)
				AnyTile = AnyTile || IsPulseTile(pCollision, TileX, TileY);
			if(AnyTile)
			{
				for(int TileY = TileY0; TileY <= TileY1; TileY++)
				{
					if(IsPulseTile(pCollision, TileX, TileY))
						m_vPulses.push_back({TileX, TileY, PulseTileIndex(pCollision, TileX, TileY), Now, vec2(-CrashDir * 8.0f, 0.0f)});
				}
				State.m_LastPulseTime = Now;
			}
		}
	}

	State.m_PrevPos = Pos;
	State.m_PrevVel = Vel;
	State.m_WasGrounded = Grounded;
	State.m_WasActive = true;
}

void CEventPulses::OnNewSnapshot()
{
	if(!g_Config.m_FcEventPulses || (!g_Config.m_FcEventPulseLanding && !g_Config.m_FcEventPulseWall))
		return;
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;
	const float Now = (float)(time_get() / (double)time_freq());
	for(int Dummy = 0; Dummy < NUM_DUMMIES; Dummy++)
		SampleClient(Dummy, GameClient()->m_aLocalIds[Dummy], Now);
}

void CEventPulses::OnRender()
{
	if(m_vPulses.empty())
		return;
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;

	const float Now = (float)(time_get() / (double)time_freq());
	std::erase_if(m_vPulses, [Now](const SPulse &Pulse) { return Now - Pulse.m_Time >= PULSE_DURATION; });
	if(m_vPulses.empty())
		return;

	const CScreenRect PrevScreen = Graphics()->GetScreen();
	const CScreenRect ScreenRect = Graphics()->MapScreenToWorld(GameClient()->m_Camera.m_Center.x, GameClient()->m_Camera.m_Center.y, 100.0f, 100.0f, 100.0f, 0.0f, 0.0f, Graphics()->WorldAspect(), GameClient()->m_Camera.m_RenderZoom);
	Graphics()->MapScreen(ScreenRect);
	Graphics()->BlendNormal();
	Graphics()->TextureSet(GameClient()->m_MapImages.GetEntities(MAP_IMAGE_ENTITY_LAYER_TYPE_ALL_EXCEPT_SWITCH));

	for(const SPulse &Pulse : m_vPulses)
	{
		const float Age = Now - Pulse.m_Time;
		const float T = std::clamp(Age / PULSE_DURATION, 0.0f, 1.0f);
		const float Wave = sinf(pi * T);
		const vec2 Offset = Pulse.m_Offset * Wave;
		const float Alpha = (1.0f - T) * 0.85f;
		const int X = (int)lround(Pulse.m_TileX * 32.0f + Offset.x);
		const int Y = (int)lround(Pulse.m_TileY * 32.0f + Offset.y);
		// rendertile ignores its color parameter; the quad color comes from setcolor()
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, Alpha);
		RenderMap()->RenderTile(X, Y, Pulse.m_Index, 32.0f, ColorRGBA(1.0f, 1.0f, 1.0f, Alpha));
	}
	Graphics()->TextureClear();
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	Graphics()->MapScreen(PrevScreen);
}
