/* Copyright © 2026 Fusion Team */
#include "interactive_pet.h"

#include "own_tee.h"

#include <base/math.h>

#include <engine/client.h>
#include <engine/graphics.h>
#include <engine/input.h>
#include <engine/keys.h>
#include <engine/shared/config.h>
#include <engine/storage.h>
#include <engine/textrender.h>

#include <game/client/gameclient.h>
#include <game/client/prediction/entities/character.h>
#include <game/collision.h>
#include <game/gamecore.h>
#include <game/mapitems.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace
{
	constexpr float PET_BASE_SIZE = 18.0f;
	constexpr float PET_COLLISION_SCALE = 0.42f; // half extent used for tile collision, relative to the visual side
	constexpr float PET_MAX_SPEED = 320.0f;
	constexpr float PET_RANGE = 190.0f;
	constexpr float PET_BOUNCE = 0.72f;
	constexpr float PET_JELLY_SPRING = 320.0f;
	constexpr float PET_JELLY_DAMPING = 8.0f;
	constexpr float PET_JELLY_IMPULSE = 1.0f / 300.0f;
	constexpr float PET_JELLY_MAX = 0.55f;
	// underdamped spring used while the cursor holds the pet, so it bounces in instead of snapping
	constexpr float PET_GRAB_SPRING = 95.0f;
	constexpr float PET_GRAB_DAMPING = 6.5f;
	constexpr float PET_GRAB_MAX_SPEED = 2400.0f;
	constexpr float PET_GRAB_RELEASE_KICK = 0.9f;

	float Hash01(float Seed)
	{
		const float Value = std::sin(Seed * 12.9898f + 78.233f) * 43758.5453f;
		return Value - std::floor(Value);
	}

	// minimal binary heap over A* entries with lazy deletion of stale entries. The grid can
	// be large, so a linear open list would be far too expensive.
	struct SFindPathEntry
	{
		float m_F;
		float m_Cost;
		int m_Index;
	};

	class CFindPathHeap
	{
	public:
		std::vector<SFindPathEntry> m_v;
		void Push(float F, float Cost, int Index)
		{
			m_v.push_back({F, Cost, Index});
			int i = (int)m_v.size() - 1;
			while(i > 0)
			{
				const int Parent = (i - 1) / 2;
				if(m_v[Parent].m_F <= m_v[i].m_F)
					break;
				std::swap(m_v[Parent], m_v[i]);
				i = Parent;
			}
		}
		bool Empty() const { return m_v.empty(); }
		SFindPathEntry Top() const { return m_v.front(); }
		void Pop()
		{
			m_v[0] = m_v.back();
			m_v.pop_back();
			int i = 0;
			const int N = (int)m_v.size();
			while(true)
			{
				const int L = i * 2 + 1;
				const int R = L + 1;
				int Best = i;
				if(L < N && m_v[L].m_F < m_v[Best].m_F)
					Best = L;
				if(R < N && m_v[R].m_F < m_v[Best].m_F)
					Best = R;
				if(Best == i)
					break;
				std::swap(m_v[i], m_v[Best]);
				i = Best;
			}
		}
	};

	// source rectangles in data/tclient/interactive_pet.png (2048x2048)
	struct SSpriteRect
	{
		float m_X, m_Y, m_W, m_H;
	};
	constexpr float PET_SHEET_SIZE = 2048.0f;
	constexpr float PET_VISUAL_SCALE = 2.2f; // sprite height relative to the collision side
	constexpr SSpriteRect PET_BODY_RECT = {720.0f, 0.0f, 624.0f, 864.0f};
	constexpr SSpriteRect s_aFaceRects[8] = {
		{144.0f, 1008.0f, 240.0f, 176.0f},
		{624.0f, 1008.0f, 240.0f, 176.0f},
		{1152.0f, 1008.0f, 240.0f, 176.0f},
		{1632.0f, 1008.0f, 240.0f, 176.0f},
		{144.0f, 1312.0f, 240.0f, 176.0f},
		{624.0f, 1312.0f, 240.0f, 176.0f},
		{1152.0f, 1312.0f, 240.0f, 176.0f},
		{1632.0f, 1312.0f, 240.0f, 176.0f},
	};

	constexpr const char *s_apIdlePhrases[] = {
		"hehe~", "wheee!", "catch me!", "boing!", "tee hee", "I'm bored...",
		"let's play!", "zoom zoom", "nya~", "I like it here", "boop!"};
	constexpr const char *s_apHitPhrases[] = {
		"oof!", "ow ow ow!", "hey!!", "that hurt!", "rude!", "why?!", "ouchies!", "nooo!"};
	constexpr const char *s_apBouncePhrases[] = {
		"bonk!", "boing!", "ow!", "watch it!", "eep!", "ouch!", "bwomp!"};
	constexpr const char *s_apBumpPhrases[] = {
		"eek!", "excuse me!", "personal space!", "hey!", "bump!", "eep eep!"};
	constexpr const char *s_apTeleportPhrases[] = {
		"wheee!", "where am I?", "zap!", "teleport go brrr", "again?!"};
	constexpr const char *s_apGrabPhrases[] = {
		"wheee!", "up up!", "put me down!", "hehe!", "weee!"};
}

void CInteractivePet::StartFragmentBurst(vec2 To, float Dur, int Mode)
{
	if(m_BurstActive)
		return;
	const vec2 From = m_Pos;
	const int Count = Mode == 0 ? 20 : 15;
	m_vFragments.clear();
	for(int i = 0; i < Count; i++)
	{
		SFragment F{};
		const float Angle = random_angle();
		F.m_From = From + direction(Angle) * random_float(10.0f, 40.0f);
		if(Mode == 0)
			F.m_To = To + direction(random_angle()) * random_float(0.0f, 14.0f);
		else
			F.m_To = From + direction(random_angle()) * random_float(0.0f, 3.0f);
		F.m_Mid = (F.m_From + F.m_To) * 0.5f + vec2(random_float(-90.0f, 90.0f), -random_float(25.0f, 85.0f));
		F.m_Size = random_float(2.4f, 5.6f);
		F.m_Rot = random_angle();
		F.m_RotSpeed = random_float(-9.0f, 9.0f);
		F.m_Delay = random_float(0.0f, 0.13f);
		F.m_Dur = std::max(0.25f, random_float(0.55f, Dur));
		F.m_Warm = Mode == 1;
		m_vFragments.push_back(F);
	}
	m_BurstTo = To;
	m_BurstMode = Mode;
	m_BurstT = 0.0f;
	m_BurstDur = Dur + 0.2f;
	m_BurstActive = true;
}

void CInteractivePet::DrawFragments()
{
	if(m_vFragments.empty())
		return;
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->QuadsSetRotation(0.0f);
	const float Fade = std::clamp((m_BurstDur - m_BurstT) / 0.15f, 0.0f, 1.0f);
	for(const SFragment &F : m_vFragments)
	{
		float T = (m_BurstT - F.m_Delay) / F.m_Dur;
		if(T <= 0.0f || T >= 1.0f)
			continue;
		T = T * T * (3.0f - 2.0f * T);
		const float U = 1.0f - T;
		const vec2 Pos = F.m_From * (U * U) + F.m_Mid * (2.0f * U * T) + F.m_To * (T * T);
		const float Rot = F.m_Rot + F.m_RotSpeed * m_BurstT;
		const float Alpha = std::min(1.0f, T * 4.0f) * Fade;
		if(F.m_Warm)
			Graphics()->SetColor(1.0f, 0.85f, 0.52f, Alpha * 0.95f);
		else
			Graphics()->SetColor(0.70f, 0.92f, 1.0f, Alpha * 0.95f);
		const float C = std::cos(Rot), Sn = std::sin(Rot);
		auto RotatePoint = [&](vec2 P) { return Pos + vec2(P.x * C - P.y * Sn, P.x * Sn + P.y * C); };
		const vec2 P0 = RotatePoint(vec2(F.m_Size, 0.0f));
		const vec2 P1 = RotatePoint(vec2(0.0f, F.m_Size * 0.42f));
		const vec2 P2 = RotatePoint(vec2(-F.m_Size, 0.0f));
		const vec2 P3 = RotatePoint(vec2(0.0f, -F.m_Size * 0.42f));
		IGraphics::CFreeformItem Quad(P0, P1, P2, P3);
		Graphics()->QuadsDrawFreeform(&Quad, 1);
	}
	Graphics()->QuadsEnd();
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
}

void CInteractivePet::OnInit()
{
	m_Texture = Graphics()->LoadTexture("tclient/interactive_pet.png", IStorage::TYPE_ALL);
}

void CInteractivePet::OnReset()
{
	m_Pos = vec2(0.0f, 0.0f);
	m_Vel = vec2(0.0f, 0.0f);
	m_Target = vec2(0.0f, 0.0f);
	m_Squash = vec2(0.0f, 0.0f);
	m_SquashVel = vec2(0.0f, 0.0f);
	m_DragTarget = vec2(0.0f, 0.0f);
	m_PathCount = 0;
	m_PathIndex = 0;
	m_PathTarget = vec2(0.0f, 0.0f);
	m_PathTimer = 0.0f;
	m_StuckCheckPos = vec2(0.0f, 0.0f);
	m_StuckTimer = 0.0f;
	m_StuckCount = 0;
	m_HasTeleportRoute = false;
	m_TeleportIn = vec2(0.0f, 0.0f);
	m_TeleportOut = vec2(0.0f, 0.0f);
	m_LastTeleportOut = vec2(0.0f, 0.0f);
	m_TeleportCooldown = 0.0f;
	m_Angle = 0.0f;
	m_WanderTimer = 0.0f;
	m_Seed = 0.0f;
	m_Alpha = 0.0f;
	m_LastTime = 0.0f;
	m_Side = PET_BASE_SIZE;
	m_Grab = 0.0f;
	m_HadTee = false;
	m_Dragging = false;
	m_WasDragging = false;
	m_MouseDownLast = false;
	m_Facing = 1;
	m_Expression = EXPR_SMILE;
	m_ExpressionTimer = 0.0f;
	m_ExpressionPop = 1.0f;
	m_pPhrase = nullptr;
	m_PhraseTimer = 0.0f;
	m_PhraseCooldown = 0.0f;
	m_BubbleOffset = 0.0f;
	m_BubbleVel = 0.0f;
	m_BounceCooldown = 0.0f;
	m_PlayerCooldown = 0.0f;
	m_HitFlash = 0.0f;
	m_LastAttackTick = -1;
	m_FarTimer = 0.0f;
	m_BurstActive = false;
	m_BurstMode = 0;
	m_BurstT = 0.0f;
	m_BurstDur = 1.0f;
	m_BurstTo = vec2(0.0f, 0.0f);
	m_vFragments.clear();
	BuildTeleportCache();
}

// The map does not expose a list of teleporter numbers, so collect the in/out pairs once per map.
// Every entrance is paired with every exit of the same number, which is exactly how the game
// resolves a teleport tile.
void CInteractivePet::BuildTeleportCache()
{
	m_vTeleports.clear();
	CCollision *pCollision = Collision();
	if(pCollision == nullptr)
		return;
	const int Width = pCollision->GetWidth();
	const int Height = pCollision->GetHeight();
	if(Width <= 0 || Height <= 0)
		return;

	for(int y = 0; y < Height; y++)
	{
		for(int x = 0; x < Width; x++)
		{
			const int Index = y * Width + x;
			int Number = pCollision->IsTeleport(Index);
			if(Number <= 0)
				Number = pCollision->IsEvilTeleport(Index);
			if(Number <= 0)
				continue;
			const std::vector<vec2> &Outs = pCollision->TeleOuts(Number - 1);
			if(Outs.empty())
				continue;
			const vec2 In(x * 32.0f + 16.0f, y * 32.0f + 16.0f);
			for(const vec2 &Out : Outs)
				m_vTeleports.push_back({In, Out});
		}
	}
}

// only the walls the hook cares about: hookable, unhookable and hookthrough tiles.
// Everything else (death, freeze, teleporters, ...) is ignored by the pet.
bool CInteractivePet::SolidAt(vec2 Pos) const
{
	const CCollision *pCollision = Collision();
	if(pCollision == nullptr)
		return false;

	const int MapIndex = pCollision->GetPureMapIndex(Pos);
	const int Tile = pCollision->GetTileIndex(MapIndex);
	if(Tile == TILE_SOLID || Tile == TILE_NOHOOK)
		return true;
	// game-layer hookthrough markers, used by older maps
	if(Tile == TILE_THROUGH || Tile == TILE_THROUGH_ALL || Tile == TILE_THROUGH_DIR || Tile == TILE_THROUGH_CUT)
		return true;
	// front-layer hookthrough is always paired with a solid/nohook game tile, caught above
	return false;
}

bool CInteractivePet::SolidBox(vec2 Center, float Half) const
{
	if(SolidAt(Center))
		return true;
	return SolidAt(Center + vec2(-Half, -Half)) || SolidAt(Center + vec2(Half, -Half)) ||
	       SolidAt(Center + vec2(-Half, Half)) || SolidAt(Center + vec2(Half, Half));
}

// Does a straight move of the pet's whole box stay out of geometry? Used both to decide whether
// the pet can fly straight at its target and to pull the A* path taut.
bool CInteractivePet::LineClear(vec2 From, vec2 To, float Half) const
{
	const vec2 Delta = To - From;
	const float Dist = length(Delta);
	if(Dist < 1.0f)
		return !SolidBox(From, Half);
	const int Steps = std::clamp((int)std::ceil(Dist / 8.0f), 1, 512);
	for(int i = 0; i <= Steps; i++)
	{
		if(SolidBox(From + Delta * (i / (float)Steps), Half))
			return false;
	}
	return true;
}

// A* over the tile grid with the same tile set the pet collides with, then a string pull so the
// pet only turns where it has to. Without this the pet would fly straight into a wall, bounce and
// dither in place whenever its random target was on the other side of one.
int CInteractivePet::FindPath(vec2 From, vec2 To, float Half, vec2 *pOut, int MaxPoints) const
{
	enum
	{
		GRID_MAX = 128,
	};
	static constexpr int s_aDirX[8] = {1, -1, 0, 0, 1, 1, -1, -1};
	static constexpr int s_aDirY[8] = {0, 0, 1, -1, 1, -1, 1, -1};

	auto TileFree = [this, Half](int Tx, int Ty) {
		return !SolidBox(vec2((Tx + 0.5f) * 32.0f, (Ty + 0.5f) * 32.0f), Half);
	};

	// A small cost for hugging a wall. Without it A* happily returns the shortest route that
	// grazes every corner, and the pet then has to bounce off each one. Penalising wall-adjacent
	// cells keeps the route in the middle of a corridor, which is also visually smoother.
	auto TilePenalty = [&](int Tx, int Ty) {
		int Walls = 0;
		for(int Dir = 0; Dir < 8; Dir++)
		{
			if(!TileFree(Tx + s_aDirX[Dir], Ty + s_aDirY[Dir]))
				Walls++;
		}
		return 0.45f * (float)Walls;
	};

	const int StartX = (int)std::floor(From.x / 32.0f);
	const int StartY = (int)std::floor(From.y / 32.0f);
	int GoalX = (int)std::floor(To.x / 32.0f);
	int GoalY = (int)std::floor(To.y / 32.0f);

	// the target can sit in a tile the pet's box does not fit into; use the closest free tile
	if(!TileFree(GoalX, GoalY))
	{
		float BestDist = -1.0f;
		int BestX = GoalX, BestY = GoalY;
		for(int Dx = -2; Dx <= 2; Dx++)
		{
			for(int Dy = -2; Dy <= 2; Dy++)
			{
				if(!TileFree(GoalX + Dx, GoalY + Dy))
					continue;
				const float Dist = distance(vec2((GoalX + Dx + 0.5f) * 32.0f, (GoalY + Dy + 0.5f) * 32.0f), From);
				if(BestDist < 0.0f || Dist < BestDist)
				{
					BestDist = Dist;
					BestX = GoalX + Dx;
					BestY = GoalY + Dy;
				}
			}
		}
		if(BestDist < 0.0f)
			return 0;
		GoalX = BestX;
		GoalY = BestY;
	}
	if(StartX == GoalX && StartY == GoalY)
		return 0;

	const int Margin = 6;
	const int MinX = std::min(StartX, GoalX) - Margin;
	const int MaxX = std::max(StartX, GoalX) + Margin;
	const int MinY = std::min(StartY, GoalY) - Margin;
	const int MaxY = std::max(StartY, GoalY) + Margin;
	const int Width = MaxX - MinX + 1;
	const int Height = MaxY - MinY + 1;
	if(Width > GRID_MAX || Height > GRID_MAX)
		return 0;

	auto Index = [Width](int X, int Y) { return Y * Width + X; };
	const int Start = Index(StartX - MinX, StartY - MinY);
	const int Goal = Index(GoalX - MinX, GoalY - MinY);

	static float s_aCost[GRID_MAX * GRID_MAX];
	static int s_aParent[GRID_MAX * GRID_MAX];
	static bool s_aClosed[GRID_MAX * GRID_MAX];
	const int Cells = Width * Height;
	for(int i = 0; i < Cells; i++)
	{
		s_aCost[i] = 1e9f;
		s_aParent[i] = -1;
		s_aClosed[i] = false;
	}

	auto Heuristic = [&](int X, int Y) {
		const int Dx = std::abs(X - (GoalX - MinX));
		const int Dy = std::abs(Y - (GoalY - MinY));
		return (float)std::max(Dx, Dy) + 0.414f * (float)std::min(Dx, Dy);
	};

	CFindPathHeap Open;
	s_aCost[Start] = 0.0f;
	Open.Push(Heuristic(StartX - MinX, StartY - MinY), 0.0f, Start);

	bool Found = false;
	while(!Open.Empty())
	{
		const SFindPathEntry Best = Open.Top();
		Open.Pop();
		if(s_aClosed[Best.m_Index])
			continue;
		// stale entry, a cheaper cost was found after this one was pushed
		if(Best.m_Cost != s_aCost[Best.m_Index])
			continue;
		s_aClosed[Best.m_Index] = true;

		const int Current = Best.m_Index;
		if(Current == Goal)
		{
			Found = true;
			break;
		}

		const int Cx = Current % Width;
		const int Cy = Current / Width;
		for(int Dir = 0; Dir < 8; Dir++)
		{
			const int Nx = Cx + s_aDirX[Dir];
			const int Ny = Cy + s_aDirY[Dir];
			if(Nx < 0 || Nx >= Width || Ny < 0 || Ny >= Height)
				continue;
			if(!TileFree(Nx + MinX, Ny + MinY))
				continue;
			// refuse a diagonal when either orthogonal neighbour is solid, otherwise the pet
			// tries to cut a corner it cannot physically fit through
			if(s_aDirX[Dir] != 0 && s_aDirY[Dir] != 0)
			{
				if(!TileFree(Nx + MinX, Cy + MinY) || !TileFree(Cx + MinX, Ny + MinY))
					continue;
			}
			const int Next = Index(Nx, Ny);
			if(s_aClosed[Next])
				continue;
			const float StepCost = (s_aDirX[Dir] != 0 && s_aDirY[Dir] != 0) ? 1.414f : 1.0f;
			const float NewCost = s_aCost[Current] + StepCost + TilePenalty(Nx + MinX, Ny + MinY);
			if(NewCost >= s_aCost[Next])
				continue;
			s_aCost[Next] = NewCost;
			s_aParent[Next] = Current;
			Open.Push(NewCost + Heuristic(Nx, Ny), NewCost, Next);
		}
	}
	if(!Found)
		return 0;

	// walk back to the start, then pull the string so only real corners remain
	static int s_aPath[GRID_MAX * GRID_MAX];
	int PathLen = 0;
	for(int Cell = Goal; Cell != -1 && PathLen < (int)(sizeof(s_aPath) / sizeof(s_aPath[0])); Cell = s_aParent[Cell])
		s_aPath[PathLen++] = Cell;

	auto PullPath = [&](float PullClearance) {
		int OutCount = 0;
		vec2 Cur = From;
		int Last = PathLen - 1; // s_aPath is Goal -> Start
		while(Last >= 0 && OutCount < MaxPoints)
		{
			int Best = -1;
			vec2 BestNode = vec2(0.0f, 0.0f);
			for(int i = 0; i <= Last; i++)
			{
				const int Cell = s_aPath[i];
				const vec2 Node = vec2((Cell % Width + MinX + 0.5f) * 32.0f, (Cell / Width + MinY + 0.5f) * 32.0f);
				if(distance(Node, Cur) < 8.0f)
					continue;
				// keep a little clearance while pulling the string taut, so the shortcut does not
				// graze the very corner the detour was meant to avoid
				if(!LineClear(Cur, Node, PullClearance))
					continue;
				Best = i;
				BestNode = Node;
				break;
			}
			if(Best < 0)
				break;
			pOut[OutCount++] = BestNode;
			Cur = BestNode;
			Last = Best - 1;
		}

		// finish at the real target when the last corner can see it
		if(OutCount < MaxPoints && distance(Cur, To) >= 1.0f && LineClear(Cur, To, Half))
			pOut[OutCount++] = To;
		return OutCount;
	};

	// prefer a path with breathing room, but fall back to the exact clearance so a narrow
	// corridor can never make the detour vanish
	const int OutCount = PullPath(Half + 2.0f);
	return OutCount > 0 ? OutCount : PullPath(Half);
}

// When the target is walled off, pick the teleporter entrance the pet can reach that lands
// closest to the target. The pet walks to the entrance, then HandleTeleport() takes it across.
bool CInteractivePet::FindTeleportRoute(const vec2 &Target, float Half)
{
	if(m_vTeleports.empty())
		return false;

	float BestCost = 1e9f;
	vec2 BestIn(0.0f, 0.0f);
	vec2 BestOut(0.0f, 0.0f);
	int PathProbes = 0;
	for(const STeleportLink &Link : m_vTeleports)
	{
		// do not sprint across the whole map for a teleporter; the pet belongs near the tee
		if(distance(m_Pos, Link.m_In) > 1600.0f)
			continue;
		// after using one, ignore the same exit for a moment so it cannot ping-pong
		if(m_TeleportCooldown > 0.0f && distance(Link.m_Out, m_LastTeleportOut) < 32.0f)
			continue;

		float PathToIn = distance(m_Pos, Link.m_In);
		if(!LineClear(m_Pos, Link.m_In, Half))
		{
			// cap the A* probes so a map full of teleporters cannot stall a frame
			if(PathProbes >= 6)
				continue;
			PathProbes++;
			vec2 aTemp[32];
			const int Num = FindPath(m_Pos, Link.m_In, Half, aTemp, (int)(sizeof(aTemp) / sizeof(aTemp[0])));
			if(Num <= 0)
				continue;
			PathToIn = 0.0f;
			vec2 Prev = m_Pos;
			for(int i = 0; i < Num; i++)
			{
				PathToIn += distance(Prev, aTemp[i]);
				Prev = aTemp[i];
			}
		}

		const float Cost = PathToIn + distance(Link.m_Out, Target);
		if(Cost < BestCost)
		{
			BestCost = Cost;
			BestIn = Link.m_In;
			BestOut = Link.m_Out;
		}
	}

	if(BestCost >= 1e9f)
		return false;

	m_TeleportIn = BestIn;
	m_TeleportOut = BestOut;
	m_HasTeleportRoute = true;
	m_PathTimer = 0.0f;
	return true;
}

// Called after the pet has moved: if its center is on a teleport tile, move it to the exit.
// The preferred exit is the one picked by FindTeleportRoute(), otherwise the one nearest the
// current target, so an incidental touch still sends it somewhere useful.
void CInteractivePet::HandleTeleport(const vec2 &Target)
{
	if(m_TeleportCooldown > 0.0f)
		return;

	CCollision *pCollision = Collision();
	if(pCollision == nullptr)
		return;

	const int Index = pCollision->GetPureMapIndex(m_Pos);
	int Number = pCollision->IsTeleport(Index);
	bool Evil = false;
	if(Number <= 0)
	{
		Number = pCollision->IsEvilTeleport(Index);
		Evil = Number > 0;
	}
	if(Number <= 0)
		return;

	const std::vector<vec2> &Outs = pCollision->TeleOuts(Number - 1);
	if(Outs.empty())
		return;

	vec2 Dest = Outs[0];
	bool UsedRoute = false;
	if(m_HasTeleportRoute)
	{
		// only use the planned exit if it belongs to the teleporter actually entered
		for(const vec2 &Out : Outs)
		{
			if(distance(Out, m_TeleportOut) < 0.5f)
			{
				Dest = Out;
				UsedRoute = true;
				break;
			}
		}
	}
	if(!UsedRoute)
	{
		float BestDist = 1e9f;
		for(const vec2 &Out : Outs)
		{
			const float Dist = distance(Out, Target);
			if(Dist < BestDist)
			{
				BestDist = Dist;
				Dest = Out;
			}
		}
	}

	m_Pos = Dest;
	if(Evil)
		m_Vel = vec2(0.0f, 0.0f);
	else
		m_Vel *= 0.65f;
	m_SquashVel += vec2(random_float(-0.25f, 0.25f), random_float(-0.25f, 0.25f));
	SetExpression(EXPR_SURPRISED, 1.0f);
	if(m_pPhrase == nullptr && g_Config.m_FcInteractivePetSpeak)
		SayPhrase(s_apTeleportPhrases, (int)(sizeof(s_apTeleportPhrases) / sizeof(s_apTeleportPhrases[0])), 1.4f);

	m_TeleportCooldown = 0.9f;
	m_FarTimer = 0.0f;
	m_LastTeleportOut = Dest;
	m_HasTeleportRoute = false;
	m_PathCount = 0;
	m_PathIndex = 0;
	m_PathTimer = 0.0f;
	m_StuckCheckPos = m_Pos;
	m_StuckTimer = 0.0f;
	m_StuckCount = 0;
}

void CInteractivePet::PickTarget(const vec2 &TeePos, float Range, float Half)
{
	for(int Attempt = 0; Attempt < 12; Attempt++)
	{
		const vec2 Candidate = TeePos + direction(random_angle()) * random_float(Range * 0.3f, Range);
		if(!SolidBox(Candidate, Half))
		{
			m_Target = Candidate;
			return;
		}
	}
	m_Target = TeePos;
}

void CInteractivePet::Unstick(const vec2 &TeePos, float Half)
{
	for(int Ring = 1; Ring <= 6; Ring++)
	{
		const float Radius = Ring * 16.0f;
		for(int i = 0; i < 16; i++)
		{
			const vec2 Candidate = TeePos + direction(i / 16.0f * 2.0f * pi) * Radius;
			if(!SolidBox(Candidate, Half))
			{
				m_Pos = Candidate;
				m_Vel = vec2(0.0f, 0.0f);
				return;
			}
		}
	}
	m_Pos = TeePos;
	m_Vel = vec2(0.0f, 0.0f);
}

void CInteractivePet::SetExpression(int Expression, float Duration)
{
	m_Expression = std::clamp(Expression, 0, 7);
	m_ExpressionTimer = std::max(m_ExpressionTimer, Duration);
	m_ExpressionPop = 0.35f;
}

void CInteractivePet::SayPhrase(const char *const *pPhrases, int NumPhrases, float Duration)
{
	if(NumPhrases <= 0)
		return;
	const int Index = std::clamp((int)random_float(0.0f, (float)NumPhrases), 0, NumPhrases - 1);
	m_pPhrase = pPhrases[Index];
	m_PhraseTimer = Duration;
	// a fresh line kicks the bubble up, the spring below brings it back with a little bounce
	m_BubbleVel = -150.0f;
	m_ExpressionPop = 0.35f;
}

// The local tee's hammer is a very short range melee hit, so this only triggers when the pet is
// hovering right next to the player. It has no gameplay effect: it just flings the pet away and
// shows a surprised face.
void CInteractivePet::HandleHammer(const vec2 &TeePos, const vec2 &Cursor, int LocalId)
{
	const CGameClient::CSnapState::CCharacterInfo &CharInfo = GameClient()->m_Snap.m_aCharacters[LocalId];
	CCharacter *pPredicted = GameClient()->Predict() ? GameClient()->m_PredictedWorld.GetCharacterById(LocalId) : nullptr;
	const int AttackTick = pPredicted ? pPredicted->GetAttackTick() : CharInfo.m_Cur.m_AttackTick;
	const int Weapon = pPredicted ? pPredicted->GetActiveWeapon() : CharInfo.m_Cur.m_Weapon;
	const bool Swung = m_LastAttackTick >= 0 && AttackTick != m_LastAttackTick;
	m_LastAttackTick = AttackTick;
	if(!Swung || Weapon != WEAPON_HAMMER || m_Dragging)
		return;
	// prediction and the snapshot can report the same swing on consecutive frames; ignore the
	// duplicate while the previous reaction is still on screen
	if(m_HitFlash > 0.0f)
		return;

	vec2 Aim = Cursor - TeePos;
	Aim = length(Aim) > 1.0f ? normalize(Aim) : vec2(0.0f, -1.0f);
	// the hammer hit circle sits in front of the tee; add the pet radius so a glancing swing counts
	const vec2 ProjStart = TeePos + Aim * 21.0f;
	if(distance(ProjStart, m_Pos) > 30.0f + Radius())
		return;

	const vec2 Dir = length(m_Pos - TeePos) > 0.1f ? normalize(m_Pos - TeePos) : Aim;
	m_Vel += Dir * (PET_MAX_SPEED * 1.3f) + vec2(0.0f, -PET_MAX_SPEED * 0.40f);
	m_SquashVel += vec2(random_float(-0.55f, 0.55f), random_float(-0.55f, 0.55f));
	SetExpression(EXPR_SURPRISED, 1.5f);
	m_HitFlash = 1.0f;
	StartFragmentBurst(m_Pos, 0.38f, 1);
	if(g_Config.m_FcInteractivePetSpeak)
		SayPhrase(s_apHitPhrases, (int)(sizeof(s_apHitPhrases) / sizeof(s_apHitPhrases[0])), 1.6f);
	m_WanderTimer = 0.0f;
	m_PathTimer = 0.0f;
	m_HasTeleportRoute = false;
}

// Other tees are not known to the server's pet (there is no pet), so this is a purely local
// soft collision: push the pet out of a player's body and give it a small reaction kick.
void CInteractivePet::HandlePlayerCollisions(int LocalId, float Half)
{
	if(g_Config.m_FcInteractivePetHitbox <= 0 || m_Dragging)
		return;
	const float MinDist = Radius() + 15.0f;
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(i == LocalId)
			continue;
		const CGameClient::CClientData &Client = GameClient()->m_aClients[i];
		if(!Client.m_Active || Client.m_Team == TEAM_SPECTATORS)
			continue;
		const vec2 Delta = m_Pos - Client.m_RenderPos;
		const float Dist = length(Delta);
		if(Dist >= MinDist)
			continue;
		const vec2 Dir = Dist > 0.01f ? Delta / Dist : vec2(0.0f, -1.0f);
		const vec2 PushPos = Client.m_RenderPos + Dir * MinDist;
		if(!SolidBox(PushPos, Half))
			m_Pos = PushPos;
		m_Vel += Dir * (PET_MAX_SPEED * 0.55f);
		if(m_PlayerCooldown <= 0.0f)
		{
			m_PlayerCooldown = 2.0f;
			StartFragmentBurst(m_Pos, 0.36f, 1);
			m_SquashVel += vec2(random_float(-0.40f, 0.40f), random_float(-0.40f, 0.40f));
			SetExpression(EXPR_SURPRISED, 1.2f);
			if(g_Config.m_FcInteractivePetSpeak)
				SayPhrase(s_apBumpPhrases, (int)(sizeof(s_apBumpPhrases) / sizeof(s_apBumpPhrases[0])), 1.3f);
		}
	}
}

void CInteractivePet::UpdateReactions(const vec2 &TeePos, const vec2 &Cursor, int LocalId, float Dt)
{
	m_ExpressionTimer = std::max(0.0f, m_ExpressionTimer - Dt);
	m_PhraseTimer = std::max(0.0f, m_PhraseTimer - Dt);
	m_PhraseCooldown = std::max(0.0f, m_PhraseCooldown - Dt);
	m_BounceCooldown = std::max(0.0f, m_BounceCooldown - Dt);
	m_PlayerCooldown = std::max(0.0f, m_PlayerCooldown - Dt);
	m_HitFlash = std::max(0.0f, m_HitFlash - Dt * 2.5f);
	if(m_PhraseTimer <= 0.0f)
		m_pPhrase = nullptr;

	// bouncy bubble spring; slightly underdamped so it visibly settles
	m_BubbleVel += (-300.0f * m_BubbleOffset - 16.0f * m_BubbleVel) * Dt;
	m_BubbleOffset += m_BubbleVel * Dt;
	m_BubbleOffset = std::clamp(m_BubbleOffset, -18.0f, 12.0f);
	m_ExpressionPop = mix(m_ExpressionPop, 1.0f, 1.0f - std::exp(-Dt * 14.0f));

	if(g_Config.m_FcInteractivePetSpeak && m_pPhrase == nullptr && m_PhraseCooldown <= 0.0f)
	{
		static constexpr int s_aIdleExpressions[] = {EXPR_SMILE, EXPR_HAPPY, EXPR_EXCITED, EXPR_SLEEPY, EXPR_ANNOYED};
		const int PhraseCount = (int)(sizeof(s_apIdlePhrases) / sizeof(s_apIdlePhrases[0]));
		SayPhrase(s_apIdlePhrases, PhraseCount, random_float(2.2f, 3.4f));
		m_PhraseCooldown = random_float(9.0f, 17.0f);
		m_Expression = s_aIdleExpressions[std::clamp((int)random_float(0.0f, 5.0f), 0, 4)];
		m_ExpressionTimer = m_PhraseTimer + 0.4f;
	}

	HandleHammer(TeePos, Cursor, LocalId);
}

void CInteractivePet::DrawPet(float Time, float Alpha)
{
	if(Alpha <= 0.0f)
		return;
	if(!m_Texture.IsValid())
	{
		// asset missing: keep the old plain square so the pet is still visible and draggable
		const float ScaleX = std::clamp(1.0f + m_Squash.x, 0.5f, 1.5f);
		const float ScaleY = std::clamp(1.0f + m_Squash.y, 0.5f, 1.5f);
		Graphics()->TextureClear();
		Graphics()->BlendNormal();
		Graphics()->QuadsBegin();
		Graphics()->QuadsSetRotation(m_Angle);
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, Alpha);
		IGraphics::CQuadItem Item(m_Pos.x, m_Pos.y, m_Side * ScaleX, m_Side * ScaleY);
		Graphics()->QuadsDraw(&Item, 1);
		Graphics()->QuadsEnd();
		Graphics()->QuadsSetRotation(0.0f);
		return;
	}

	const float ScaleX = std::clamp(1.0f + m_Squash.x, 0.5f, 1.5f);
	const float ScaleY = std::clamp(1.0f + m_Squash.y, 0.5f, 1.5f);
	// a held pet puffs up a little, so the grab reads even before it starts moving
	const float GrabScale = 1.0f + 0.10f * m_Grab;
	const float VisualH = m_Side * PET_VISUAL_SCALE * GrabScale * ScaleY;
	const float VisualW = VisualH * (PET_BODY_RECT.m_W / PET_BODY_RECT.m_H) * ScaleX;
	const float Bob = std::sin(Time * 2.1f + m_Seed * 3.0f) * 1.4f;
	const float Flash = std::min(m_HitFlash, 1.0f);

	Graphics()->WrapClamp();
	Graphics()->BlendNormal();
	Graphics()->TextureSet(m_Texture);
	Graphics()->QuadsBegin();
	Graphics()->QuadsSetRotation(m_Angle);
	Graphics()->SetColor(1.0f + Flash * 0.45f, 1.0f + Flash * 0.45f, 1.0f + Flash * 0.45f, Alpha);
	const float U0 = PET_BODY_RECT.m_X / PET_SHEET_SIZE;
	const float V0 = PET_BODY_RECT.m_Y / PET_SHEET_SIZE;
	const float U1 = (PET_BODY_RECT.m_X + PET_BODY_RECT.m_W) / PET_SHEET_SIZE;
	const float V1 = (PET_BODY_RECT.m_Y + PET_BODY_RECT.m_H) / PET_SHEET_SIZE;
	if(m_Facing < 0)
		Graphics()->QuadsSetSubset(U1, V0, U0, V1);
	else
		Graphics()->QuadsSetSubset(U0, V0, U1, V1);
	IGraphics::CQuadItem Item(m_Pos.x, m_Pos.y + Bob, VisualW, VisualH);
	Graphics()->QuadsDraw(&Item, 1);
	Graphics()->QuadsSetSubset(0.0f, 0.0f, 1.0f, 1.0f);
	Graphics()->QuadsSetRotation(0.0f);
	Graphics()->QuadsEnd();
	Graphics()->WrapNormal();
}

void CInteractivePet::DrawBubble(float Time, float Alpha)
{
	if(g_Config.m_FcInteractivePetSpeak <= 0)
		return;
	const bool HasPhrase = m_pPhrase != nullptr && m_PhraseTimer > 0.0f;
	const bool HasExpression = m_ExpressionTimer > 0.0f;
	if(!HasPhrase && !HasExpression)
		return;

	const float Remaining = HasPhrase ? m_PhraseTimer : m_ExpressionTimer;
	const float Fade = Alpha * std::clamp(Remaining / 0.25f, 0.0f, 1.0f);
	if(Fade <= 0.0f)
		return;

	static constexpr float s_FontSize = 12.0f;
	const float Pad = 5.0f;
	const float FaceH = 22.0f * std::max(m_ExpressionPop, 0.30f);
	const float FaceW = FaceH * (240.0f / 176.0f);
	const STextBoundingBox TextBox = HasPhrase ? TextRender()->TextBoundingBox(s_FontSize, m_pPhrase) : STextBoundingBox();
	const float AvatarW = HasExpression ? FaceW : 0.0f;
	const float Gap = (HasExpression && HasPhrase) ? 5.0f : 0.0f;
	const float TextW = HasPhrase ? TextBox.m_W : 0.0f;
	const float TextH = HasPhrase ? TextBox.m_H : 0.0f;
	const float Width = Pad * 2.0f + AvatarW + Gap + TextW;
	const float Height = std::max(FaceH, TextH) + Pad * 2.0f;
	const float VisualH = m_Side * PET_VISUAL_SCALE;
	const float Bob = std::sin(Time * 2.1f + m_Seed * 3.0f) * 1.4f;
	const float PetTop = m_Pos.y + Bob - VisualH * 0.5f;
	const float Bottom = PetTop - 7.0f + m_BubbleOffset;
	const float Left = m_Pos.x - Width * 0.5f;
	const float Top = Bottom - Height;

	const ColorRGBA Edge(0.55f, 0.86f, 0.95f, 0.55f * Fade);
	const ColorRGBA Fill(0.035f, 0.05f, 0.08f, 0.80f * Fade);

	Graphics()->BlendNormal();
	Graphics()->DrawRect(Left - 1.5f, Top - 1.5f, Width + 3.0f, Height + 3.0f, Edge, IGraphics::CORNER_ALL, 7.0f);
	Graphics()->DrawRect(Left, Top, Width, Height, Fill, IGraphics::CORNER_ALL, 6.0f);

	// small tail pointing down at the pet
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(Fill);
	const float TailX = m_Pos.x;
	IGraphics::CFreeformItem Tail(TailX - 4.5f, Bottom - 1.0f, TailX + 4.5f, Bottom - 1.0f, TailX + 0.5f, PetTop + 1.0f, TailX - 0.5f, PetTop + 1.0f);
	Graphics()->QuadsDrawFreeform(&Tail, 1);
	Graphics()->QuadsEnd();

	if(HasExpression && m_Texture.IsValid())
	{
		const SSpriteRect &Rect = s_aFaceRects[std::clamp(m_Expression, 0, 7)];
		const float FaceCenterX = Left + Pad + FaceW * 0.5f;
		const float FaceCenterY = Top + Height * 0.5f;
		Graphics()->WrapClamp();
		Graphics()->BlendNormal();
		Graphics()->TextureSet(m_Texture);
		Graphics()->QuadsBegin();
		Graphics()->QuadsSetRotation(0.0f);
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, Fade);
		Graphics()->QuadsSetSubset(
			Rect.m_X / PET_SHEET_SIZE,
			Rect.m_Y / PET_SHEET_SIZE,
			(Rect.m_X + Rect.m_W) / PET_SHEET_SIZE,
			(Rect.m_Y + Rect.m_H) / PET_SHEET_SIZE);
		IGraphics::CQuadItem Face(FaceCenterX, FaceCenterY, FaceW, FaceH);
		Graphics()->QuadsDraw(&Face, 1);
		Graphics()->QuadsSetSubset(0.0f, 0.0f, 1.0f, 1.0f);
		Graphics()->QuadsEnd();
		Graphics()->WrapNormal();
	}

	if(HasPhrase)
	{
		const float TextLeft = Left + Pad + AvatarW + Gap;
		const float TextTop = Top + (Height - TextH) * 0.5f;
		TextRender()->TextColor(0.96f, 0.98f, 1.0f, Fade);
		TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.45f * Fade);
		TextRender()->Text(TextLeft - TextBox.m_X, TextTop - TextBox.m_Y, s_FontSize, m_pPhrase, -1.0f);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
		TextRender()->TextOutlineColor(TextRender()->DefaultTextOutlineColor());
	}
}

void CInteractivePet::OnRender()
{
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
	{
		m_Dragging = false;
		return;
	}
	if(g_Config.m_FcInteractivePet <= 0)
	{
		m_Dragging = false;
		return;
	}
	if(BcFxSuppressed(GameClient()))
	{
		m_Dragging = false;
		return;
	}

	const float Time = LocalTime();
	const float Dt = std::clamp(Time - m_LastTime, 0.0005f, 0.05f);
	m_LastTime = Time;

	const int LocalId = GameClient()->m_aLocalIds[g_Config.m_ClDummy];
	const bool TeeVisible = in_range(LocalId, MAX_CLIENTS - 1) && GameClient()->m_aClients[LocalId].m_Active &&
				GameClient()->m_aClients[LocalId].m_Team != TEAM_SPECTATORS;

	const float SizeScale = g_Config.m_FcInteractivePetSize / 100.0f;
	const float SpeedScale = g_Config.m_FcInteractivePetSpeed / 100.0f;
	const float Jelly = g_Config.m_FcInteractivePetJelly / 100.0f;
	const float Side = PET_BASE_SIZE * SizeScale;
	const float Half = Side * PET_COLLISION_SCALE;
	const float MaxSpeed = PET_MAX_SPEED * SpeedScale;
	m_Side = Side;

	// grab: hold Ctrl and press the left mouse button while the cursor is over the pet,
	// then keep the button held to drag it around. The pet is released on mouse up.
	// m_aTargetPos is in unzoomed aim space, so compensate for camera zoom/tilt to get the
	// world position that is actually under the mouse.
	const vec2 CameraCenter = GameClient()->m_Camera.m_Center;
	const vec2 Cursor = CameraCenter + rotate_radians((GameClient()->m_Controls.m_aTargetPos[g_Config.m_ClDummy] - CameraCenter) * GameClient()->m_Camera.m_RenderZoom, -GameClient()->m_Camera.TiltAngle());
	const bool MouseDown = Input()->KeyIsPressed(KEY_MOUSE_1);
	const bool CtrlHeld = Input()->KeyIsPressed(KEY_LCTRL) || Input()->KeyIsPressed(KEY_RCTRL);
	const bool UiBlocking = GameClient()->m_Menus.IsActive() || GameClient()->m_GameConsole.IsActive() || GameClient()->m_Chat.IsActive();
	if(TeeVisible && !UiBlocking && MouseDown && !m_MouseDownLast && CtrlHeld &&
		distance(Cursor, m_Pos) <= Side * 0.9f + 10.0f)
	{
		m_Dragging = true;
		m_DragTarget = m_Pos;
	}
	if(!TeeVisible || !MouseDown || UiBlocking)
		m_Dragging = false;
	m_MouseDownLast = MouseDown;
	const bool StartedDrag = !m_WasDragging && m_Dragging;
	const bool ReleasedThisFrame = m_WasDragging && !m_Dragging;
	m_WasDragging = m_Dragging;

	if(!TeeVisible)
	{
		m_Alpha = std::max(0.0f, m_Alpha - Dt * 4.0f);
		if(m_Alpha <= 0.0f)
		{
			m_HadTee = false;
			return;
		}
	}
	else
	{
		const vec2 TeePos = GameClient()->m_aClients[LocalId].m_RenderPos;
		if(!m_HadTee)
		{
			m_HadTee = true;
			m_Seed = random_float(0.0f, 1000.0f);
			m_Pos = TeePos + direction(random_angle()) * (60.0f * SizeScale);
			if(SolidBox(m_Pos, Half))
				m_Pos = TeePos;
			m_Vel = direction(random_angle()) * (MaxSpeed * 0.55f);
			m_Squash = vec2(0.0f, 0.0f);
			m_SquashVel = vec2(0.0f, 0.0f);
			m_Angle = 0.0f;
			PickTarget(TeePos, PET_RANGE * SizeScale, Half);
			m_WanderTimer = random_float(0.4f, 1.2f);
			m_PathCount = 0;
			m_PathTimer = 0.0f;
			m_StuckCheckPos = m_Pos;
			m_StuckTimer = 0.0f;
			m_StuckCount = 0;
		}
		m_Alpha = std::min(1.0f, m_Alpha + Dt * 4.0f);

		if(m_BurstActive)
		{
			m_BurstT += Dt;
			if(m_BurstT >= m_BurstDur)
			{
				m_BurstActive = false;
				if(m_BurstMode == 0)
				{
					m_Pos = m_BurstTo;
					m_Vel = direction(random_angle()) * (MaxSpeed * 0.55f);
					m_StuckCheckPos = m_Pos;
					m_StuckTimer = 0.0f;
					m_StuckCount = 0;
					m_PathCount = 0;
					m_PathTimer = 0.0f;
					m_HasTeleportRoute = false;
					m_WanderTimer = random_float(0.4f, 1.2f);
					m_FarTimer = 0.0f;
					PickTarget(TeePos, PET_RANGE * SizeScale, Half);
				}
			}
			DrawFragments();
			return;
		}

		// far away: give the pet a 5 second grace window to come back on its own; if it is
		// heading toward a teleporter (or the tee never comes back) it crumbles and gathers at the tee
		if(!m_Dragging && distance(m_Pos, TeePos) > 32.0f * 32.0f)
		{
			if(m_HasTeleportRoute)
				m_FarTimer = 0.0f;
			else
			{
				m_FarTimer += Dt;
				if(m_FarTimer >= 5.0f)
				{
					vec2 Dest = TeePos + direction(random_angle()) * (60.0f * SizeScale);
					if(SolidBox(Dest, Half))
						Dest = TeePos;
					StartFragmentBurst(Dest, 1.1f, 0);
					m_FarTimer = 0.0f;
				}
			}
		}
		else
			m_FarTimer = 0.0f;

		// release pop: fling the pet out of the hold so it visibly springs away
		if(StartedDrag)
		{
			SetExpression(EXPR_EXCITED, 1.3f);
			if(g_Config.m_FcInteractivePetSpeak && m_pPhrase == nullptr)
				SayPhrase(s_apGrabPhrases, (int)(sizeof(s_apGrabPhrases) / sizeof(s_apGrabPhrases[0])), 1.2f);
		}
		if(ReleasedThisFrame)
		{
			m_Vel += direction(random_angle()) * (MaxSpeed * PET_GRAB_RELEASE_KICK);
			m_SquashVel += vec2(random_float(-0.35f, 0.35f), random_float(-0.35f, 0.35f)) * (0.6f + 0.4f * Jelly);
			m_WanderTimer = 0.0f;
			SetExpression(EXPR_HAPPY, 1.0f);
		}
		m_Grab = mix(m_Grab, m_Dragging ? 1.0f : 0.0f, 1.0f - std::exp(-Dt * 12.0f));

		// recover if a map change or a teleport left the pet inside geometry. While dragging,
		// pop it out locally instead of snapping all the way back to the tee.
		if(SolidBox(m_Pos, Half))
			Unstick(m_Dragging ? m_Pos : TeePos, Half);

		const vec2 OldVel = m_Vel;
		if(m_Dragging)
		{
			// Pull toward the real crosshair position. This already includes mouse sensitivity,
			// camera zoom/tilt and dyncam compensation, so the pet stays under the visible cursor
			// and stops when the cursor stops at its max aim distance.
			m_DragTarget = Cursor;
			const vec2 ToCursor = m_DragTarget - m_Pos;
			m_Vel += ToCursor * (PET_GRAB_SPRING * Dt);
			m_Vel *= 1.0f / (1.0f + PET_GRAB_DAMPING * Dt);
			const float GrabSpeed = length(m_Vel);
			const float GrabMax = PET_GRAB_MAX_SPEED * SpeedScale;
			if(GrabSpeed > GrabMax)
				m_Vel *= GrabMax / GrabSpeed;
		}
		else
		{
			const float DistTee = distance(m_Pos, TeePos);
			m_WanderTimer -= Dt;
			m_TeleportCooldown = std::max(0.0f, m_TeleportCooldown - Dt);

			// anti-stuck: if the pet barely moved for two windows it is pressed into geometry.
			// Pick a new target and kick it sideways instead of letting it dither on the wall.
			m_StuckTimer += Dt;
			if(m_StuckTimer >= 0.6f)
			{
				const float Moved = distance(m_Pos, m_StuckCheckPos);
				if(Moved < std::max(6.0f, MaxSpeed * 0.25f))
				{
					m_StuckCount++;
					if(m_StuckCount >= 2)
					{
						PickTarget(TeePos, PET_RANGE * SizeScale, Half);
						m_WanderTimer = random_float(0.5f, 1.0f);
						m_PathTimer = 0.0f;
						m_HasTeleportRoute = false;
						m_Vel += direction(random_angle()) * (MaxSpeed * 0.8f);
						m_StuckCount = 0;
					}
				}
				else
					m_StuckCount = 0;
				m_StuckCheckPos = m_Pos;
				m_StuckTimer = 0.0f;
			}

			if(m_WanderTimer <= 0.0f || distance(m_Pos, m_Target) < 22.0f * SizeScale || DistTee > PET_RANGE * 2.0f * SizeScale)
			{
				PickTarget(TeePos, PET_RANGE * SizeScale, Half);
				m_WanderTimer = random_float(0.45f, 1.30f);
				m_PathTimer = 0.0f;
				// a route planned for the old target is meaningless now
				m_HasTeleportRoute = false;
			}

			// A direct line is the nicest path. If the target is walled off, A* either walks
			// around the wall or, when the target is in another room, routes through a teleporter.
			const bool Direct = LineClear(m_Pos, m_Target, Half);
			if(Direct)
				m_HasTeleportRoute = false;

			m_PathTimer -= Dt;
			const vec2 PathGoal = m_HasTeleportRoute ? m_TeleportIn : m_Target;
			const bool GoalClear = m_HasTeleportRoute ? LineClear(m_Pos, m_TeleportIn, Half) : Direct;
			if(GoalClear)
			{
				m_PathCount = 0;
				m_PathIndex = 0;
				// rebuild instantly the moment a wall gets in the way
				m_PathTimer = 0.0f;
			}
			else if(m_PathTimer <= 0.0f || distance(PathGoal, m_PathTarget) > 24.0f * SizeScale)
			{
				m_PathCount = FindPath(m_Pos, PathGoal, Half, m_aPath, (int)(sizeof(m_aPath) / sizeof(m_aPath[0])));
				m_PathIndex = 0;
				m_PathTarget = PathGoal;
				m_PathTimer = 0.30f;
				if(m_PathCount == 0)
				{
					if(m_HasTeleportRoute)
					{
						// the entrance turned out to be unreachable
						m_HasTeleportRoute = false;
					}
					else
					{
						// the target is walled off: look for a teleporter that lands near it
						FindTeleportRoute(m_Target, Half);
					}
				}
			}

			vec2 SteerPos = m_HasTeleportRoute ? m_TeleportIn : m_Target;
			if(m_PathCount > 0)
			{
				const float Reach = 14.0f * SizeScale + Half;
				while(m_PathIndex < m_PathCount && distance(m_Pos, m_aPath[m_PathIndex]) < Reach)
					m_PathIndex++;
				if(m_PathIndex < m_PathCount)
					SteerPos = m_aPath[m_PathIndex];
				// a corner may have opened a straight line to the goal, so cut the detour short
				if(LineClear(m_Pos, PathGoal, Half))
					SteerPos = PathGoal;
			}
			else if(m_HasTeleportRoute)
			{
				SteerPos = m_TeleportIn;
			}

			// steer toward a point that keeps changing, with a swirl so the path curves
			// instead of running straight at the target like a homing missile
			const vec2 ToTarget = SteerPos - m_Pos;
			const float TargetDist = length(ToTarget);
			vec2 Desired = TargetDist > 1.0f ? ToTarget / TargetDist * MaxSpeed : vec2(0.0f, 0.0f);
			// keep the swirl in open space; while threading a detour it would push the pet into walls
			const float SwirlScale = Direct ? 0.55f : 0.16f;
			const float Swirl = std::sin(Time * (1.1f + Hash01(m_Seed) * 1.7f) + m_Seed) +
					    std::sin(Time * (0.43f + Hash01(m_Seed + 3.1f)) + m_Seed * 1.7f) * 0.5f;
			Desired = rotate_radians(Desired, Swirl * SwirlScale);

			// gentle tether so it never wanders away from the tee
			const vec2 ToTee = TeePos - m_Pos;
			if(DistTee > PET_RANGE * SizeScale)
			{
				const float Pull = std::min(1.0f, (DistTee - PET_RANGE * SizeScale) / (PET_RANGE * SizeScale));
				Desired += ToTee / std::max(DistTee, 1.0f) * (MaxSpeed * Pull);
			}

			m_Vel = mix(m_Vel, Desired, 1.0f - std::exp(-Dt * 3.0f));
			const float Speed = length(m_Vel);
			if(Speed > MaxSpeed * 1.6f)
				m_Vel *= MaxSpeed * 1.6f / Speed;
		}

		// substep the movement so a fast pet cannot tunnel through a one-tile wall
		const bool FollowingPath = !m_Dragging && m_PathCount > 0 && m_PathIndex < m_PathCount;
		const int Steps = std::clamp((int)std::ceil(length(m_Vel) * Dt / 6.0f), 1, 10);
		const float StepDt = Dt / Steps;
		float BounceImpact = 0.0f;
		for(int Step = 0; Step < Steps; Step++)
		{
			vec2 Next = m_Pos + vec2(m_Vel.x * StepDt, 0.0f);
			if(SolidBox(Next, Half))
			{
				BounceImpact = std::max(BounceImpact, std::abs(m_Vel.x));
				m_Vel.x = -m_Vel.x * PET_BOUNCE;
				// while threading a detour a graze must not abort the route with a new target
				if(!FollowingPath)
					m_WanderTimer = std::min(m_WanderTimer, random_float(0.05f, 0.25f));
			}
			else
				m_Pos.x = Next.x;

			Next = m_Pos + vec2(0.0f, m_Vel.y * StepDt);
			if(SolidBox(Next, Half))
			{
				BounceImpact = std::max(BounceImpact, std::abs(m_Vel.y));
				m_Vel.y = -m_Vel.y * PET_BOUNCE;
				if(!FollowingPath)
					m_WanderTimer = std::min(m_WanderTimer, random_float(0.05f, 0.25f));
			}
			else
				m_Pos.y = Next.y;
		}

		// a good wall hit gets a surprised face, but only occasionally so skimming a wall does
		// not turn into a permanent expression
		if(!m_Dragging && BounceImpact > MaxSpeed * 0.45f && m_BounceCooldown <= 0.0f)
		{
			m_BounceCooldown = 2.4f;
			m_SquashVel += vec2(random_float(-0.35f, 0.35f), random_float(-0.35f, 0.35f));
			SetExpression(EXPR_SURPRISED, 1.0f);
			if(g_Config.m_FcInteractivePetSpeak)
				SayPhrase(s_apBouncePhrases, (int)(sizeof(s_apBouncePhrases) / sizeof(s_apBouncePhrases[0])), 1.2f);
		}

		// a teleporter moves the pet the same way it moves the tee
		if(!m_Dragging)
			HandleTeleport(m_Target);

		// local-only soft collision against other players
		HandlePlayerCollisions(LocalId, Half);

		// keep the sprite looking the way it is flying, with a small dead zone so it does not
		// flicker when the velocity crosses zero
		if(m_Vel.x > 20.0f)
			m_Facing = 1;
		else if(m_Vel.x < -20.0f)
			m_Facing = -1;

		// jelly: the square lags behind velocity changes, then springs back to its shape.
		// A wall bounce is a large velocity change, so it squashes on impact.
		const vec2 DeltaVel = m_Vel - OldVel;
		vec2 TargetSquash(std::clamp(DeltaVel.x * PET_JELLY_IMPULSE * Jelly, -PET_JELLY_MAX, PET_JELLY_MAX),
			std::clamp(DeltaVel.y * PET_JELLY_IMPULSE * Jelly, -PET_JELLY_MAX, PET_JELLY_MAX));
		// stretch along the direction of travel, like the jelly tee leans into its motion
		const float CurSpeed = length(m_Vel);
		const vec2 VelDir = CurSpeed > 1.0f ? m_Vel / CurSpeed : vec2(0.0f, 0.0f);
		const float Speed01 = std::min(CurSpeed / std::max(MaxSpeed, 1.0f), 1.0f);
		const float AxisX = VelDir.x * VelDir.x;
		const float AxisY = VelDir.y * VelDir.y;
		TargetSquash += vec2(AxisX - 0.5f * AxisY, AxisY - 0.5f * AxisX) * (0.22f * Speed01 * Jelly);
		const float TargetLen = length(TargetSquash);
		if(TargetLen > PET_JELLY_MAX)
			TargetSquash *= PET_JELLY_MAX / TargetLen;
		m_SquashVel += (TargetSquash - m_Squash) * (PET_JELLY_SPRING * Dt);
		m_SquashVel *= 1.0f / (1.0f + PET_JELLY_DAMPING * Dt);
		m_Squash += m_SquashVel * Dt;
		const float SquashLen = length(m_Squash);
		if(SquashLen > PET_JELLY_MAX)
			m_Squash *= PET_JELLY_MAX / SquashLen;

		const float TargetAngle = std::clamp(m_Squash.x * 0.30f - m_Vel.x / std::max(MaxSpeed, 1.0f) * 0.10f, -0.35f, 0.35f);
		m_Angle = mix(m_Angle, TargetAngle, 1.0f - std::exp(-Dt * 7.0f));

		UpdateReactions(TeePos, Cursor, LocalId, Dt);
	}

	if(m_Alpha <= 0.0f)
		return;

	// bubble first so its tail disappears behind the pet sprite, then the pet on top
	DrawBubble(Time, m_Alpha);
	DrawPet(Time, m_Alpha);
}
