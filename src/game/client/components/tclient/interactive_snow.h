#ifndef GAME_CLIENT_COMPONENTS_TCLIENT_INTERACTIVE_SNOW_H
#define GAME_CLIENT_COMPONENTS_TCLIENT_INTERACTIVE_SNOW_H

#include <engine/graphics.h>
#include <engine/shared/protocol.h>

#include <game/client/component.h>

#include <array>
#include <unordered_map>
#include <vector>

class CCollision;

constexpr int INTERACTIVE_SNOW_COLS = 32;

// draw-only interactive snow layer: snow accumulates on the top surfaces of solid tiles as a per-tile heightfield. moving tees carve a local rut under their footprint, pack the snow into a compressed icy layer and push the displaced snow out into side berms; undisturbed snow slowly refills. purely visual — it never touches physics, prediction or the server state.
class CInteractiveSnow : public CComponent
{
	struct SSnowTile
	{
		std::array<float, INTERACTIVE_SNOW_COLS> m_aHeight;
		std::array<float, INTERACTIVE_SNOW_COLS> m_aPacked;
	};

	struct SParticle
	{
		vec2 m_Pos = vec2(0.0f, 0.0f);
		vec2 m_Vel = vec2(0.0f, 0.0f);
		float m_Life = 0.0f;
		float m_LifeSpan = 1.0f;
		float m_Size = 3.0f;
	};

	struct SClientState
	{
		vec2 m_PrevPos = vec2(0.0f, 0.0f);
		float m_PrevVelY = 0.0f;
		bool m_WasGrounded = false;
		bool m_WasActive = false;
		float m_EmitAccumulator = 0.0f;
	};

	// per-tile snow heightfield and compaction state, keyed by (tilex, tiley).
	std::unordered_map<int64_t, SSnowTile> m_aTiles;
	std::vector<SParticle> m_vParticles;
	SClientState m_aStates[MAX_CLIENTS]{};
	float m_LastTime = 0.0f;

	static int64_t TileKey(int TileX, int TileY) { return ((int64_t)(uint32_t)TileX << 32) | (uint32_t)TileY; }
	static float TileHash(int TileX, int TileY, int Half);
	static float BaseShape(int TileX, int TileY, int Col);

	SSnowTile *FindOrCreateTile(const CCollision *pCollision, int TileX, int TileY);
	void AddSnow(const CCollision *pCollision, int TileY, int GlobalCol, float Amount);
	void CompactFootprint(const CCollision *pCollision, int TileY, float CenterX, bool Landing, bool Running, float Distance, float Dt, bool DepositRims);

	SParticle *NewParticle();
	void EmitSnow(vec2 Pos, vec2 Vel, float Size, float LifeSpan);

	IGraphics::CTextureHandle m_SnowTexture;

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnReset() override;
	void OnRender() override;
};

#endif
