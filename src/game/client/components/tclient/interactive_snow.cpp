#include "interactive_snow.h"

#include <base/math.h>
#include <base/time.h>

#include <engine/image.h>
#include <engine/shared/config.h>

#include <game/client/components/tclient/fx/fgf_weather.h>
#include <game/client/gameclient.h>
#include <game/collision.h>
#include <game/mapitems.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
	constexpr float TEE_HALF = 28.0f;
	constexpr float COL_WIDTH = 32.0f / INTERACTIVE_SNOW_COLS;
	// render-side smoothing: repeated [1,2,1] blur passes over global columns (1px each)
	constexpr int SNOW_SMOOTH_PASSES = 6;
	constexpr int SNOW_PACKED_PASSES = 3;
	constexpr int SNOW_SMOOTH_RADIUS = SNOW_SMOOTH_PASSES;
	// exponential refill towards full depth while it keeps snowing
	constexpr float REFILL_RATE = 0.07f;
	// compacted/icy snow slowly relaxes back to fluffy snow
	constexpr float PACKED_DECAY_RATE = 0.055f;
	// how fast a moving tee compacts the snow. the cut per frame is multiplied by the distance travelled, so a single pass packs the centre of the rut while the edges stay partially fluffy.
	constexpr float TRAMPLE_RATE = 0.022f;
	// gentle settling under a stationary tee, down to rest_height
	constexpr float STAND_RATE = 0.18f;
	constexpr float REST_HEIGHT = 0.5f;
	constexpr float MIN_HEIGHT = 0.18f;
	constexpr float LANDING_TARGET = 0.12f;
	constexpr float MAX_PILE = 1.38f;
	constexpr float PACKED_GAIN_REMOVED = 1.8f;
	// fraction of displaced snow pushed into each side berm, spread over a smooth kernel so moving footprints leave continuous banks.
	constexpr float RIM_SIDE_TRANSFER = 0.14f;
	constexpr float RIM_KERNEL[12] = {0.200f, 0.192f, 0.170f, 0.138f, 0.104f, 0.072f, 0.046f, 0.026f, 0.014f, 0.007f, 0.003f, 0.0014f};
	constexpr float LANDING_VEL_Y = 650.0f;
	constexpr float GRAVITY = 340.0f;
	constexpr size_t MAX_PARTICLES = 512;
	constexpr size_t MAX_DEPTH_ENTRIES = 16384;
	constexpr float PRUNE_DISTANCE = 6000.0f;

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

	bool IsSnowSurfaceTile(const CCollision *pCollision, int TileX, int TileY)
	{
		const int Tile = TileAt(pCollision, TileX, TileY);
		return (Tile == TILE_SOLID || Tile == TILE_NOHOOK) && TileAt(pCollision, TileX, TileY - 1) == TILE_AIR;
	}

	int FloorDiv(int Value, int Divisor)
	{
		int Quotient = Value / Divisor;
		if((Value % Divisor) < 0)
			Quotient--;
		return Quotient;
	}

	void ColumnLocation(int GlobalCol, int &TileX, int &Col)
	{
		TileX = FloorDiv(GlobalCol, INTERACTIVE_SNOW_COLS);
		Col = GlobalCol - TileX * INTERACTIVE_SNOW_COLS;
	}

	IGraphics::CTextureHandle CreateSnowTexture(IGraphics *pGraphics)
	{
		constexpr int NUM_CELLS = 4;
		constexpr int CELL_W = 32;
		constexpr int CELL_H = 32;

		CImageInfo Image;
		Image.m_Width = NUM_CELLS * CELL_W;
		Image.m_Height = CELL_H;
		Image.m_Format = CImageInfo::FORMAT_RGBA;
		Image.m_pData = (uint8_t *)malloc((size_t)Image.m_Width * Image.m_Height * 4);
		memset(Image.m_pData, 0, (size_t)Image.m_Width * Image.m_Height * 4);

		for(int Cell = 0; Cell < NUM_CELLS; Cell++)
		{
			for(int y = 0; y < CELL_H; y++)
			{
				const float T = (float)y / (float)(CELL_H - 1);
				for(int x = 0; x < CELL_W; x++)
				{
					uint32_t Hash = (uint32_t)(Cell * 7919 + x * 104729 + y * 15485863);
					Hash = (Hash ^ (Hash >> 13)) * 1274126177u;
					Hash ^= Hash >> 16;
					int Noise = (int)(Hash % 9) - 4;
					if(Hash % 131 == 0)
						Noise += 16; // tiny snow sparkle
					const int R = std::clamp((int)mix(255.0f, 208.0f, T) + Noise, 0, 255);
					const int G = std::clamp((int)mix(255.0f, 224.0f, T) + Noise, 0, 255);
					const int B = std::clamp((int)mix(255.0f, 246.0f, T) + Noise, 0, 255);
					const int Alpha = y == 0 ? 150 : (y == 1 ? 225 : 255);
					uint8_t *pPixel = &Image.m_pData[((size_t)y * Image.m_Width + Cell * CELL_W + x) * 4];
					pPixel[0] = (uint8_t)R;
					pPixel[1] = (uint8_t)G;
					pPixel[2] = (uint8_t)B;
					pPixel[3] = (uint8_t)Alpha;
				}
			}
		}
		return pGraphics->LoadTextureRawMove(Image, 0, "interactive_snow");
	}
} // namespace

void CInteractiveSnow::OnInit()
{
	m_SnowTexture = CreateSnowTexture(Graphics());
}

float CInteractiveSnow::TileHash(int TileX, int TileY, int Half)
{
	uint32_t Hash = (uint32_t)(TileX + 100000) * 374761393u + (uint32_t)(TileY + 100000) * 668265263u + (uint32_t)(Half + 1) * 2246822519u;
	Hash = (Hash ^ (Hash >> 13)) * 1274126177u;
	Hash ^= Hash >> 16;
	return (Hash % 1000) / 1000.0f;
}

float CInteractiveSnow::BaseShape(int TileX, int TileY, int Col)
{
	// continuous across tile borders so the heightfield never gets tile seams.
	const float WorldX = TileX * 32.0f + (Col + 0.5f) * COL_WIDTH;
	const float RowPhase = TileHash(0, TileY, 1) * 2.0f * pi;
	float Shape = 0.93f +
		      0.075f * std::sin(WorldX * 0.115f + RowPhase) +
		      0.038f * std::sin(WorldX * 0.29f + RowPhase * 1.7f) +
		      0.015f * std::sin(WorldX * 0.83f + RowPhase * 2.3f);
	Shape *= 0.94f + 0.10f * std::sin(WorldX * 0.021f + RowPhase * 0.6f);
	return std::clamp(Shape, 0.62f, 1.25f);
}

CInteractiveSnow::SSnowTile *CInteractiveSnow::FindOrCreateTile(const CCollision *pCollision, int TileX, int TileY)
{
	if(!IsSnowSurfaceTile(pCollision, TileX, TileY))
		return nullptr;
	auto [It, Inserted] = m_aTiles.try_emplace(TileKey(TileX, TileY));
	if(Inserted)
	{
		It->second.m_aHeight.fill(1.0f);
		It->second.m_aPacked.fill(0.0f);
	}
	return &It->second;
}

void CInteractiveSnow::AddSnow(const CCollision *pCollision, int TileY, int GlobalCol, float Amount)
{
	if(Amount <= 0.0f)
		return;
	int TileX, Col;
	ColumnLocation(GlobalCol, TileX, Col);
	SSnowTile *pTile = FindOrCreateTile(pCollision, TileX, TileY);
	if(pTile == nullptr)
		return;
	// soft ceiling: piles grow smoothly instead of clipping into flat walls.
	float &Height = pTile->m_aHeight[Col];
	const float Room = MAX_PILE - Height;
	if(Room > 0.001f)
		Height += Room * (1.0f - std::exp(-Amount / Room));
	pTile->m_aPacked[Col] = std::max(0.0f, pTile->m_aPacked[Col] - Amount * 0.4f);
}

void CInteractiveSnow::CompactFootprint(const CCollision *pCollision, int TileY, float CenterX, bool Landing, bool Running, float Distance, float Dt, bool DepositRims)
{
	const float Radius = TEE_HALF * 1.04f;
	const float RadiusSq = Radius * Radius;
	auto WeightAt = [&](int GlobalCol) -> float {
		const float X = (GlobalCol + 0.5f) * COL_WIDTH - CenterX;
		const float DistSq = X * X;
		if(DistSq >= RadiusSq)
			return 0.0f;
		const float Dist = std::sqrt(DistSq) / Radius;
		const float T = std::clamp((Dist - 0.16f) / 0.84f, 0.0f, 1.0f);
		const float Edge = T * T * (3.0f - 2.0f * T);
		return 1.0f - Edge;
	};

	struct SColumn
	{
		int64_t m_Key;
		int m_Col;
		float m_Weight;
	};
	// footprint is ~60 columns wide at this resolution.
	SColumn aColumns[96];
	int NumColumns = 0;

	const int G0 = (int)std::floor((CenterX - Radius) / COL_WIDTH);
	const int G1 = (int)std::floor((CenterX + Radius) / COL_WIDTH);
	int FirstCol = G1 + 1;
	int LastCol = G0 - 1;
	for(int G = G0; G <= G1 && NumColumns < (int)std::size(aColumns); G++)
	{
		const float Weight = WeightAt(G);
		if(Weight <= 0.0f)
			continue;
		int TileX, Col;
		ColumnLocation(G, TileX, Col);
		if(FindOrCreateTile(pCollision, TileX, TileY) == nullptr)
			continue;
		aColumns[NumColumns++] = {TileKey(TileX, TileY), Col, Weight};
		FirstCol = std::min(FirstCol, G);
		LastCol = std::max(LastCol, G);
	}
	if(NumColumns == 0)
		return;

	float TotalRemoved = 0.0f;
	for(int i = 0; i < NumColumns; i++)
	{
		const auto It = m_aTiles.find(aColumns[i].m_Key);
		if(It == m_aTiles.end())
			continue;
		SSnowTile &Tile = It->second;
		const int Col = aColumns[i].m_Col;
		const float Weight = aColumns[i].m_Weight;
		float &Height = Tile.m_aHeight[Col];
		const float OldHeight = Height;

		if(Landing)
		{
			const float Target = mix(OldHeight, LANDING_TARGET, std::min(1.0f, Weight * 0.92f));
			Height = std::min(Height, Target);
		}
		else if(Running)
		{
			// compaction scales with current height^2: loose pre-existing piles collapse faster than flat snow, and already packed snow resists further compression. this prevents old berms from poking through the trail as spikes.
			const float Cut = Distance * TRAMPLE_RATE * Weight * Height * Height;
			Height = std::max(MIN_HEIGHT, Height - Cut);
		}
		else
		{
			// settle towards a smooth bowl whose depth follows the footprint weight, instead of clamping a flat plateau into the snow.
			const float Target = 1.0f - (1.0f - REST_HEIGHT) * Weight;
			if(Height > Target)
				Height = std::max(Target, Height - STAND_RATE * Dt * Weight);
		}

		const float Removed = std::max(0.0f, OldHeight - Height);
		TotalRemoved += Removed;

		float PackedGain;
		if(Landing)
			PackedGain = Weight * 0.85f;
		else if(Running)
			PackedGain = std::max(Removed * PACKED_GAIN_REMOVED, Weight * Distance * 0.05f);
		else
			PackedGain = Weight * Dt * 0.6f;
		Tile.m_aPacked[Col] = std::clamp(Tile.m_aPacked[Col] + PackedGain, 0.0f, 1.0f);
	}

	if(DepositRims && TotalRemoved > 0.0f)
	{
		// displaced snow spreads into soft berms just outside a stationary or landing footprint. a moving tee leaves a clean compressed trail and ejects the loosened snow as spray instead.
		const float RimFactor = Landing ? 0.5f : 1.0f;
		for(int Step = 0; Step < (int)std::size(RIM_KERNEL); Step++)
		{
			const float Amount = TotalRemoved * RIM_SIDE_TRANSFER * RimFactor * RIM_KERNEL[Step];
			AddSnow(pCollision, TileY, FirstCol - 1 - Step, Amount);
			AddSnow(pCollision, TileY, LastCol + 1 + Step, Amount);
		}
	}
}

CInteractiveSnow::SParticle *CInteractiveSnow::NewParticle()
{
	if(m_vParticles.size() >= MAX_PARTICLES)
		return nullptr;
	m_vParticles.emplace_back();
	return &m_vParticles.back();
}

void CInteractiveSnow::EmitSnow(vec2 Pos, vec2 Vel, float Size, float LifeSpan)
{
	SParticle *pParticle = NewParticle();
	if(!pParticle)
		return;
	pParticle->m_Pos = Pos;
	pParticle->m_Vel = Vel;
	pParticle->m_Life = 0.0f;
	pParticle->m_LifeSpan = LifeSpan;
	pParticle->m_Size = Size;
}

void CInteractiveSnow::OnReset()
{
	m_aTiles.clear();
	m_vParticles.clear();
	std::fill(std::begin(m_aStates), std::end(m_aStates), SClientState{});
	m_LastTime = 0.0f;
}

void CInteractiveSnow::OnRender()
{
	if(!g_Config.m_FcInteractiveSnow || !g_Config.m_FcAtmosphere || g_Config.m_FcWeather != FGF_WEATHER_SNOW)
		return;
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;

	const float Now = LocalTime();
	float Dt = std::clamp(Now - m_LastTime, 0.0f, 0.1f);
	m_LastTime = Now;

	const CCollision *pCollision = GameClient()->Collision();
	if(pCollision == nullptr)
		return;

	const vec2 CameraCenter = GameClient()->m_Camera.m_Center;
	const CScreenRect ScreenRect = Graphics()->MapScreenToWorld(CameraCenter.x, CameraCenter.y, 100.0f, 100.0f, 100.0f, 0.0f, 0.0f, Graphics()->WorldAspect(), GameClient()->m_Camera.m_RenderZoom);
	const int TileX0 = (int)std::floor(ScreenRect.m_TopLeft.x / 32.0f) - 1;
	const int TileX1 = (int)std::floor(ScreenRect.m_BottomRight.x / 32.0f) + 1;
	const int TileY0 = (int)std::floor(ScreenRect.m_TopLeft.y / 32.0f) - 1;
	const int TileY1 = (int)std::floor(ScreenRect.m_BottomRight.y / 32.0f) + 1;

	// seed + refill snow on visible surface tiles
	const float Refill = 1.0f - std::exp(-REFILL_RATE * Dt);
	const float PackedDecay = std::exp(-PACKED_DECAY_RATE * Dt);
	for(int TileY = TileY0; TileY <= TileY1; TileY++)
	{
		for(int TileX = TileX0; TileX <= TileX1; TileX++)
		{
			SSnowTile *pTile = FindOrCreateTile(pCollision, TileX, TileY);
			if(pTile == nullptr)
				continue;
			for(int Col = 0; Col < INTERACTIVE_SNOW_COLS; Col++)
			{
				pTile->m_aHeight[Col] += (1.0f - pTile->m_aHeight[Col]) * Refill;
				pTile->m_aPacked[Col] *= PackedDecay;
			}
		}
	}

	// bound the stored area: forget tiles far away from the camera
	if(m_aTiles.size() > MAX_DEPTH_ENTRIES)
	{
		for(auto It = m_aTiles.begin(); It != m_aTiles.end();)
		{
			const int TileX = (int)(uint32_t)(It->first >> 32);
			const int TileY = (int)(uint32_t)It->first;
			const float Dist = distance(vec2(TileX * 32.0f + 16.0f, TileY * 32.0f + 16.0f), CameraCenter);
			if(Dist > PRUNE_DISTANCE)
				It = m_aTiles.erase(It);
			else
				++It;
		}
	}

	// movement interaction: carve + pack snow under every rendered tee
	if(Dt > 0.0f)
	{
		for(int ClientId = 0; ClientId < MAX_CLIENTS; ClientId++)
		{
			SClientState &State = m_aStates[ClientId];
			const bool Active = GameClient()->m_Snap.m_aCharacters[ClientId].m_Active;
			const vec2 Pos = GameClient()->m_aClients[ClientId].m_RenderPos;
			if(!Active)
			{
				State.m_WasActive = false;
				State.m_WasGrounded = false;
				continue;
			}

			const vec2 Vel = State.m_WasActive ? (Pos - State.m_PrevPos) / Dt : vec2(0.0f, 0.0f);
			const float Speed = length(Vel);

			const int TileY = (int)std::floor((Pos.y + TEE_HALF) / 32.0f);
			const int FootX0 = (int)std::floor((Pos.x - TEE_HALF) / 32.0f);
			const int FootX1 = (int)std::floor((Pos.x + TEE_HALF) / 32.0f);
			bool Grounded = false;
			for(int TileX = FootX0; TileX <= FootX1 && !Grounded; TileX++)
				Grounded = IsSnowSurfaceTile(pCollision, TileX, TileY);

			if(Grounded && State.m_WasActive)
			{
				const bool Landing = !State.m_WasGrounded && State.m_PrevVelY > LANDING_VEL_Y;
				if(Landing)
				{
					CompactFootprint(pCollision, TileY, Pos.x, true, false, 0.0f, Dt, true);
					for(int i = 0; i < 16; i++)
					{
						const float Angle = random_float(0.0f, 2.0f * pi);
						const float Out = random_float(45.0f, 190.0f);
						EmitSnow(Pos + vec2(random_float(-TEE_HALF, TEE_HALF), TEE_HALF - random_float(3.0f, 14.0f)),
							vec2(std::cos(Angle) * Out, -std::abs(std::sin(Angle)) * Out - 90.0f),
							random_float(2.0f, 4.5f), random_float(0.4f, 0.8f));
					}
				}
				else if(Speed > 40.0f)
				{
					// sweep the footprint along the frames horizontal movement in small steps so fast tees dont leave comb-like aliasing.
					const float MoveX = Pos.x - State.m_PrevPos.x;
					const float Travel = std::fabs(MoveX);
					if(Travel > 0.001f)
					{
						const int Steps = std::clamp((int)std::ceil(Travel / (COL_WIDTH * 1.5f)), 1, 16);
						for(int Step = 1; Step <= Steps; Step++)
						{
							const float CenterX = State.m_PrevPos.x + MoveX * ((float)Step / (float)Steps);
							CompactFootprint(pCollision, TileY, CenterX, false, true, Travel / Steps, Dt / Steps, false);
						}
					}
					// kicked-up spray behind the movement direction
					State.m_EmitAccumulator += Dt * Speed * 0.22f;
					while(State.m_EmitAccumulator >= 1.0f)
					{
						State.m_EmitAccumulator -= 1.0f;
						const vec2 Dir = normalize(Vel);
						const vec2 Back = -Dir * random_float(70.0f, 190.0f);
						EmitSnow(Pos + vec2(random_float(-TEE_HALF * 0.7f, TEE_HALF * 0.7f) - Dir.x * TEE_HALF * 0.5f, TEE_HALF - random_float(2.0f, 12.0f)),
							Back + vec2(0.0f, random_float(-190.0f, -90.0f)),
							random_float(2.2f, 4.6f), random_float(0.32f, 0.65f));
					}
				}
				else
				{
					CompactFootprint(pCollision, TileY, Pos.x, false, false, 0.0f, Dt, true);
					State.m_EmitAccumulator = 0.0f;
				}
			}
			else
			{
				State.m_EmitAccumulator = 0.0f;
			}

			State.m_PrevPos = Pos;
			State.m_PrevVelY = Vel.y;
			State.m_WasGrounded = Grounded;
			State.m_WasActive = true;
		}
	}

	// update spray particles
	for(size_t i = 0; i < m_vParticles.size();)
	{
		SParticle &Particle = m_vParticles[i];
		Particle.m_Life += Dt;
		if(Particle.m_Life >= Particle.m_LifeSpan)
		{
			m_vParticles[i] = m_vParticles.back();
			m_vParticles.pop_back();
			continue;
		}
		Particle.m_Vel.y += GRAVITY * Dt;
		Particle.m_Pos += Particle.m_Vel * Dt;
		i++;
	}

	// draw the snow heightfield on visible surface tiles
	Graphics()->MapScreen(ScreenRect);
	Graphics()->BlendNormal();
	const ColorRGBA SnowColor = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_FcWeatherSnowColor));

	const float MaxDepth = (float)g_Config.m_FcInteractiveSnowDepth;
	if(m_SnowTexture.IsValid())
	{
		constexpr int NUM_CELLS = 4;
		Graphics()->TextureSet(m_SnowTexture);
		Graphics()->QuadsBegin();

		// blur heights over global columns incl. zero outside patches, so steps flatten and patch ends feather down to the tile surface
		const int G0 = TileX0 * INTERACTIVE_SNOW_COLS - SNOW_SMOOTH_RADIUS;
		const int G1 = (TileX1 + 1) * INTERACTIVE_SNOW_COLS - 1 + SNOW_SMOOTH_RADIUS;
		const int NumCols = G1 - G0 + 1;
		std::vector<float> aHeight(NumCols), aHeightTmp(NumCols), aPacked(NumCols), aPackedTmp(NumCols);
		auto BlurPasses = [](std::vector<float> &Values, std::vector<float> &Tmp, int Passes) {
			for(int Pass = 0; Pass < Passes; Pass++)
			{
				for(size_t i = 0; i < Values.size(); i++)
				{
					const float Left = Values[i > 0 ? i - 1 : i];
					const float Right = Values[i + 1 < Values.size() ? i + 1 : i];
					Tmp[i] = (Left + 2.0f * Values[i] + Right) * 0.25f;
				}
				Values.swap(Tmp);
			}
		};

		for(int TileY = TileY0; TileY <= TileY1; TileY++)
		{
			std::fill(aHeight.begin(), aHeight.end(), 0.0f);
			std::fill(aPacked.begin(), aPacked.end(), 0.0f);
			const int Gx0 = FloorDiv(G0, INTERACTIVE_SNOW_COLS);
			const int Gx1 = FloorDiv(G1, INTERACTIVE_SNOW_COLS);
			for(int TileX = Gx0; TileX <= Gx1; TileX++)
			{
				const auto It = m_aTiles.find(TileKey(TileX, TileY));
				if(It == m_aTiles.end())
					continue;
				const SSnowTile &Tile = It->second;
				for(int Col = 0; Col < INTERACTIVE_SNOW_COLS; Col++)
				{
					const int Idx = TileX * INTERACTIVE_SNOW_COLS + Col - G0;
					if(Idx < 0 || Idx >= NumCols)
						continue; // halo tile columns outside the sampled range
					aHeight[Idx] = Tile.m_aHeight[Col] * MaxDepth * BaseShape(TileX, TileY, Col);
					aPacked[Idx] = Tile.m_aPacked[Col];
				}
			}
			BlurPasses(aHeight, aHeightTmp, SNOW_SMOOTH_PASSES);
			BlurPasses(aPacked, aPackedTmp, SNOW_PACKED_PASSES);

			for(int TileX = TileX0; TileX <= TileX1; TileX++)
			{
				// only draw on tiles that actually have snow, so the blur feather cannot overhang into the air next to the surface tile
				if(m_aTiles.find(TileKey(TileX, TileY)) == m_aTiles.end())
					continue;
				const bool LeftSnow = m_aTiles.find(TileKey(TileX - 1, TileY)) != m_aTiles.end();
				const bool RightSnow = m_aTiles.find(TileKey(TileX + 1, TileY)) != m_aTiles.end();
				const int BaseCell = std::min(NUM_CELLS - 1, (int)(TileHash(TileX, TileY, 3) * NUM_CELLS));
				const float YBase = TileY * 32.0f;
				for(int Col = 0; Col < INTERACTIVE_SNOW_COLS; Col++)
				{
					const int Idx = TileX * INTERACTIVE_SNOW_COLS + Col - G0;
					// taper inside the edge tile when the neighbouring tile has no snow, so the layer ends flush at the edge
					float Taper = 1.0f;
					if(!LeftSnow)
					{
						const float T = std::clamp((Col + 1) / (float)(SNOW_SMOOTH_RADIUS + 1), 0.0f, 1.0f);
						Taper *= T * T * (3.0f - 2.0f * T);
					}
					if(!RightSnow)
					{
						const float T = std::clamp((INTERACTIVE_SNOW_COLS - Col) / (float)(SNOW_SMOOTH_RADIUS + 1), 0.0f, 1.0f);
						Taper *= T * T * (3.0f - 2.0f * T);
					}
					const float RenderHeight = aHeight[Idx] * Taper;
					if(RenderHeight < 0.6f)
						continue;

					const float Icy = aPacked[Idx] * 0.7f;
					const float R = mix(SnowColor.r, 0.55f, Icy);
					const float G = mix(SnowColor.g, 0.70f, Icy);
					const float B = mix(SnowColor.b, 0.90f, Icy);
					Graphics()->SetColor(R, G, B, 1.0f);

					const float U0 = (BaseCell + (float)Col / INTERACTIVE_SNOW_COLS) / NUM_CELLS;
					const float U1 = (BaseCell + (float)(Col + 1) / INTERACTIVE_SNOW_COLS) / NUM_CELLS;
					Graphics()->QuadsSetSubset(U0, 0.0f, U1, 1.0f);
					IGraphics::CQuadItem Quad(TileX * 32.0f + Col * COL_WIDTH, YBase - RenderHeight, COL_WIDTH, RenderHeight);
					Graphics()->QuadsDrawTL(&Quad, 1);
				}
			}
		}
		Graphics()->QuadsEnd();
	}

	// kicked-up snow spray
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	for(const SParticle &Particle : m_vParticles)
	{
		const float T = std::clamp(Particle.m_Life / Particle.m_LifeSpan, 0.0f, 1.0f);
		Graphics()->SetColor(SnowColor.r, SnowColor.g, SnowColor.b, (1.0f - T) * 0.9f);
		IGraphics::CQuadItem Quad(Particle.m_Pos.x, Particle.m_Pos.y, Particle.m_Size, Particle.m_Size);
		Graphics()->QuadsDraw(&Quad, 1);
	}
	Graphics()->QuadsEnd();
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
}
