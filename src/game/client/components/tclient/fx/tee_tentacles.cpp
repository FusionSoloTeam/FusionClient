/* Copyright © 2026 Fusion Team */
#include "tee_tentacles.h"

#include "fgf_glow.h"
#include "own_tee.h"

#include <base/math.h>

#include <engine/client.h>
#include <engine/shared/config.h>

#include <game/client/gameclient.h>
#include <game/collision.h>
#include <game/gamecore.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

using FgfGlow::Blend;
using FgfGlow::Whiten;

static vec2 Catmull(const vec2 &p0, const vec2 &p1, const vec2 &p2, const vec2 &p3, float t)
{
	return (p1 * 2.0f + (p2 - p0) * t + (p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3) * t * t + (p1 * 3.0f - p0 - p2 * 3.0f + p3) * (t * t * t)) * 0.5f;
}

static float Approach(float Cur, float Target, float Amount)
{
	if(Cur < Target)
		return std::min(Cur + Amount, Target);
	return std::max(Cur - Amount, Target);
}

static float ApproachAngle(float Cur, float Target, float Amount)
{
	float Diff = std::fmod(Target - Cur + pi, 2.0f * pi);
	if(Diff < 0.0f)
		Diff += 2.0f * pi;
	Diff -= pi;
	return Cur + std::clamp(Diff, -Amount, Amount);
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

// interpolated color strip: one colored quad per segment keeps the taper shaded along the arm
static ColorRGBA LerpRGBA(const ColorRGBA &A, const ColorRGBA &B, float t)
{
	return ColorRGBA(mix(A.r, B.r, t), mix(A.g, B.g, t), mix(A.b, B.b, t), mix(A.a, B.a, t));
}

// quads extended by their own half width at both ends: plain quads leave a wedge notch at every
// joint (ribbing), discs stop overlapping once the arm is long (beads), this covers both cases
static void DrawTube(IGraphics *pGraphics, const vec2 *pPoints, const float *pWidths,
	int NumPoints, const ColorRGBA &From, const ColorRGBA &To, float Alpha)
{
	if(NumPoints < 2)
		return;
	pGraphics->TextureClear();
	pGraphics->QuadsBegin();
	pGraphics->QuadsSetRotation(0.0f);

	vec2 aNormals[FgfGlow::MAX_STRIP_POINTS];
	for(int k = 0; k < NumPoints; k++)
	{
		const vec2 Tangent = pPoints[std::min(k + 1, NumPoints - 1)] - pPoints[std::max(k - 1, 0)];
		const float Len = length(Tangent);
		aNormals[k] = Len > 0.001f ? vec2(-Tangent.y, Tangent.x) / Len : vec2(0.0f, 0.0f);
	}

	for(int k = 0; k < NumPoints - 1; k++)
	{
		vec2 FromPt = pPoints[k];
		vec2 ToPt = pPoints[k + 1];
		const vec2 Dir = ToPt - FromPt;
		const float SegLen = length(Dir);
		if(SegLen > 0.001f)
		{
			const vec2 Unit = Dir / SegLen;
			FromPt -= Unit * pWidths[k];
			ToPt += Unit * pWidths[k + 1];
		}
		const vec2 &FromN = aNormals[k];
		const vec2 &ToN = aNormals[k + 1];
		const float Mix = k / (float)std::max(NumPoints - 2, 1);
		pGraphics->SetColor(LerpRGBA(From, To, Mix).WithMultipliedAlpha(Alpha));
		IGraphics::CFreeformItem Item(
			ToPt + ToN * pWidths[k + 1], ToPt - ToN * pWidths[k + 1],
			FromPt + FromN * pWidths[k], FromPt - FromN * pWidths[k]);
		pGraphics->QuadsDrawFreeform(&Item, 1);
	}
	pGraphics->QuadsEnd();
}

void CTeeTentacles::OnInit()
{
	m_GlowTexture = FgfGlow::CreateGlowTexture(Graphics());
}

void CTeeTentacles::OnReset()
{
	for(CTentacle &T : m_aTentacles)
		T = CTentacle();
	m_Grabber = -1;
	m_GrabClientId = -1;
	m_Alpha = 0.0f;
	m_HadTee = false;
	m_TeeVel = vec2(0.0f, 0.0f);
}

// roots sit at the tee's center, so the arms radiate from the body instead of sprouting from
// its lower outline like feet. A tiny ring keeps the roots from stacking into one hard point
// while staying hidden behind the tee sprite.
static vec2 RootOffset(int Index, int Count, float SizeScale, const vec2 &TeePos)
{
	if(Count <= 1)
		return TeePos;
	const float Scale = std::clamp(SizeScale, 0.6f, 2.0f);
	const float Angle = (Index / (float)Count) * 2.0f * pi;
	return TeePos + direction(Angle) * (4.0f * Scale);
}

// stable pseudo random in [0,1) from a seed, so an arm keeps its length across frames
static float Hash01(float Seed)
{
	const float Value = std::sin(Seed * 12.9898f + 78.233f) * 43758.5453f;
	return Value - std::floor(Value);
}

void CTeeTentacles::InitTentacle(CTentacle &T, int Index, int Count, const vec2 &Root, float Reach, float Angle)
{
	T.m_Active = true;
	T.m_Phase = (Count > 1 ? Index / (float)(Count - 1) : 0.5f) * 2.0f * pi;
	T.m_Seed = 3.7f + Index * 2.399f + T.m_Phase * 0.577f;
	T.m_Angle = Angle;
	T.m_Gripped = false;
	T.m_Coil = 0.0f;
	T.m_Orbit = T.m_Phase;
	// max length is the shared ceiling; the arms differ in how much of it they rest at
	T.m_Reach = Reach;
	T.m_RestFrac = 0.35f + 0.65f * Hash01(T.m_Seed);
	T.m_Length = T.m_Reach * T.m_RestFrac * 0.55f;
	// lay the chain out at its real spacing: starting collapsed made the arm pop open on spawn
	const float SegLen = T.m_Length / (float)(CHAIN_POINTS - 1);
	for(int j = 0; j < CHAIN_POINTS; j++)
	{
		T.m_aPoints[j] = Root + direction(T.m_Angle) * (SegLen * j);
		T.m_aPrev[j] = T.m_aPoints[j];
	}
}

void CTeeTentacles::OnRender()
{
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;
	if(g_Config.m_FcTentacles <= 0)
		return;
	if(BcFxSuppressed(GameClient()))
		return;

	const float Time = LocalTime();
	const float Dt = std::clamp(Time - m_LastTime, 0.0005f, 0.05f);
	m_LastTime = Time;

	const int LocalId = GameClient()->m_aLocalIds[g_Config.m_ClDummy];
	bool TeeVisible = in_range(LocalId, MAX_CLIENTS - 1) && GameClient()->m_aClients[LocalId].m_Active &&
			  GameClient()->m_aClients[LocalId].m_Team != TEAM_SPECTATORS;
	if(!TeeVisible)
	{
		m_Alpha = std::max(0.0f, m_Alpha - Dt * 4.0f);
		m_Grabber = -1;
		m_GrabClientId = -1;
		if(m_Alpha <= 0.0f)
		{
			m_HadTee = false;
			return;
		}
		// keep the last pose so the fade-out shrinks instead of popping away
		for(CTentacle &T : m_aTentacles)
		{
			if(!T.m_Active)
				continue;
			T.m_Gripped = false;
			T.m_Coil = 0.0f;
		}
	}

	const int Count = std::clamp(g_Config.m_FcTentaclesCount, 1, (int)MAX_TENTACLES);
	const float SizeScale = g_Config.m_FcTentaclesSize / 100.0f;
	const float IdleScale = g_Config.m_FcTentaclesIdleSpeed / 100.0f;

	if(TeeVisible)
	{
		auto &ClientData = GameClient()->m_aClients[LocalId];
		const vec2 Pos = ClientData.m_RenderPos;
		if(!m_HadTee)
		{
			m_HadTee = true;
			m_TeePos = Pos;
			m_TeeVel = vec2(0.0f, 0.0f);
		}
		// frame rate independent velocity smoothing; clamped so teleports do not launch the tentacles
		vec2 RawVel = (Pos - m_TeePos) / Dt;
		const float RawSpeed = length(RawVel);
		if(RawSpeed > 3200.0f)
			RawVel *= 3200.0f / RawSpeed;
		m_TeeVel = mix(m_TeeVel, RawVel, 1.0f - std::exp(-Dt * 5.5f));
		m_TeePos = Pos;
		m_Alpha = std::min(1.0f, m_Alpha + Dt * 4.0f);
		m_Color = ClientData.m_RenderInfo.m_ColorBody.WithAlpha(1.0f);

		const float SpeedScale = g_Config.m_FcTentaclesSpeed / 100.0f;
		const float Reach = g_Config.m_FcTentaclesLength > 0 ? (float)g_Config.m_FcTentaclesLength : std::max(64.0f, (float)GameClient()->m_aTuning[g_Config.m_ClDummy].m_HookLength);
		const float MaxSpeed = 520.0f * SpeedScale;

		// hook state of the controlled tee
		const CNetObj_Character &Cur = ClientData.m_RenderCur;
		const CNetObj_Character &PrevChar = ClientData.m_RenderPrev;
		const float Intra = ClientData.m_IsPredicted ? Client()->PredIntraGameTick(g_Config.m_ClDummy) : Client()->IntraGameTick(g_Config.m_ClDummy);
		const vec2 HookPos = mix(vec2(PrevChar.m_HookX, PrevChar.m_HookY), vec2(Cur.m_HookX, Cur.m_HookY), Intra);
		const int HookedId = Cur.m_HookedPlayer;
		const bool HookFlying = Cur.m_HookState == HOOK_FLYING;
		// a grabbed hook holds either a tee or a map tile; both should be seized by an arm
		const bool HookGrabbedTee = Cur.m_HookState == HOOK_GRABBED && in_range(HookedId, MAX_CLIENTS - 1) &&
					    GameClient()->m_aClients[HookedId].m_Active;
		const bool HookGrabbedTile = Cur.m_HookState == HOOK_GRABBED && !HookGrabbedTee;
		const vec2 HookTarget = HookGrabbedTee ? GameClient()->m_aClients[HookedId].m_RenderPos : HookPos;

		// choose the tentacle with the closest tip as grabber; release everything when the hook is gone
		const bool PetGrab = g_Config.m_FcInteractivePet > 0 && GameClient()->m_InteractivePet.IsDragging();
		const vec2 PetPos = GameClient()->m_InteractivePet.Pos();
		const float PetRadius = GameClient()->m_InteractivePet.Radius();
		const bool HookActive = HookFlying || HookGrabbedTee || HookGrabbedTile;
		const int GrabKey = PetGrab ? -4 : (HookGrabbedTee ? HookedId : (HookGrabbedTile ? -3 : -2));
		const vec2 GrabTarget = PetGrab ? PetPos : HookTarget;
		if((HookActive || PetGrab) && m_GrabClientId != GrabKey)
		{
			m_GrabClientId = GrabKey;
			m_Grabber = -1;
			for(int j = 0; j < Count; j++)
				m_aTentacles[j].m_Holding = false;
			float BestDist = -1.0f;
			for(int i = 0; i < Count; i++)
			{
				const CTentacle &T = m_aTentacles[i];
				if(!T.m_Active)
					continue;
				const float Dist = distance(T.m_aPoints[CHAIN_POINTS - 1], GrabTarget);
				if(m_Grabber == -1 || Dist < BestDist)
				{
					BestDist = Dist;
					m_Grabber = i;
				}
			}
			if(in_range(m_Grabber, MAX_TENTACLES - 1))
			{
				m_aTentacles[m_Grabber].m_Gripped = false;
				m_aTentacles[m_Grabber].m_Orbit = angle(GrabTarget - m_aTentacles[m_Grabber].m_aPoints[CHAIN_POINTS - 1]);
			}
		}
		else if(!HookActive && !PetGrab)
		{
			// on the transition from hooked to idle, keep every arm where it is: the hold
			// position is the tip's current spot and the idle animation carries it from there
			if(m_Grabber >= 0)
			{
				for(int i = 0; i < Count; i++)
				{
					CTentacle &T = m_aTentacles[i];
					if(!T.m_Active)
						continue;
					T.m_HoldPos = T.m_aPoints[CHAIN_POINTS - 1];
					T.m_Holding = true;
					T.m_HoldTime = 8.0f;
				}
			}
			m_Grabber = -1;
			m_GrabClientId = -1;
		}

		const bool Moving = length(m_TeeVel) > 60.0f;
		const vec2 MoveDir = Moving ? normalize(m_TeeVel) : vec2(0.0f, 0.0f);

		for(int i = 0; i < Count; i++)
		{
			CTentacle &T = m_aTentacles[i];
			if(!T.m_Active)
			{
				// spawn along the travel direction when already moving, or the arm pops open backwards
				const float Spread = (Count > 1 ? i / (float)(Count - 1) - 0.5f : 0.0f) * 0.55f;
				const float InitAngle = Moving ? angle(MoveDir) + Spread : T.m_Phase + pi * 0.5f;
				InitTentacle(T, i, Count, RootOffset(i, Count, SizeScale, Pos), Reach, InitAngle);
				T.m_MoveAngle = InitAngle;
				T.m_MoveInit = Moving;
			}
			StepTentacle(T, i, Count, Dt, Time, RootOffset(i, Count, SizeScale, Pos),
				SizeScale, SpeedScale, IdleScale, Moving, MoveDir, length(m_TeeVel),
				HookFlying, HookGrabbedTee, HookGrabbedTile, HookPos, HookTarget,
				PetGrab, PetPos, PetRadius, MaxSpeed);
		}
	}

	// draw pass outside the visibility guard so the fade-out shows the retained pose
	const bool Moving = length(m_TeeVel) > 60.0f;
	for(int i = 0; i < Count; i++)
	{
		CTentacle &T = m_aTentacles[i];
		if(!T.m_Active)
			continue;
		DrawTentacle(T, Time, SizeScale, IdleScale, Moving, m_Alpha, m_Color);
	}
}

// coarse walk along a segment; used to steer around walls instead of grinding into them
bool CTeeTentacles::IsPathClear(vec2 From, vec2 To) const
{
	const CCollision *pCollision = Collision();
	if(pCollision == nullptr)
		return true;
	const vec2 Delta = To - From;
	const float Dist = length(Delta);
	if(Dist < 1.0f)
		return true;
	const int Steps = std::clamp((int)std::ceil(Dist / 8.0f), 1, 400);
	for(int i = 1; i <= Steps; i++)
	{
		const vec2 At = From + Delta * (i / (float)Steps);
		if(pCollision->CheckPoint(At))
			return false;
	}
	return true;
}

// small A* over the tile grid followed by a string pull: the arm cannot squeeze through a wall,
// it has to walk around one. Returns world-space waypoints from From toward To (excluding From).
int CTeeTentacles::FindPathPolyline(vec2 From, vec2 To, vec2 *pOut, int MaxPoints) const
{
	const CCollision *pCollision = Collision();
	if(pCollision == nullptr)
		return 0;

	enum
	{
		GRID_MAX = 128,
	};
	static constexpr int s_aDirX[8] = {1, -1, 0, 0, 1, 1, -1, -1};
	static constexpr int s_aDirY[8] = {0, 0, 1, -1, 1, -1, 1, -1};

	auto TileSolid = [pCollision](int Tx, int Ty) {
		return pCollision->CheckPoint(vec2((Tx + 0.5f) * 32.0f, (Ty + 0.5f) * 32.0f));
	};

	const int StartX = (int)std::floor(From.x / 32.0f);
	const int StartY = (int)std::floor(From.y / 32.0f);
	int GoalX = (int)std::floor(To.x / 32.0f);
	int GoalY = (int)std::floor(To.y / 32.0f);

	// the hook may be stuck inside a tile, so aim for the closest free tile next to it.
	// A moving arm's target can also sit a few tiles inside a wall; search a slightly wider
	// ring there so it still gets a real detour instead of falling back to the straight arc.
	if(TileSolid(GoalX, GoalY))
	{
		float BestDist = -1.0f;
		int BestX = GoalX, BestY = GoalY;
		for(int Dx = -3; Dx <= 3; Dx++)
		{
			for(int Dy = -3; Dy <= 3; Dy++)
			{
				if(TileSolid(GoalX + Dx, GoalY + Dy))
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
			if(TileSolid(Nx + MinX, Ny + MinY))
				continue;
			if(s_aDirX[Dir] != 0 && s_aDirY[Dir] != 0)
			{
				if(TileSolid(Nx + MinX, Cy + MinY) || TileSolid(Cx + MinX, Ny + MinY))
					continue;
			}
			const int Next = Index(Nx, Ny);
			if(s_aClosed[Next])
				continue;
			const float NewCost = s_aCost[Current] + ((s_aDirX[Dir] != 0 && s_aDirY[Dir] != 0) ? 1.414f : 1.0f);
			if(NewCost >= s_aCost[Next])
				continue;
			s_aCost[Next] = NewCost;
			s_aParent[Next] = Current;
			Open.Push(NewCost + Heuristic(Nx, Ny), NewCost, Next);
		}
	}
	if(!Found)
		return 0;

	// walk back to the start, then pull the string so the arm only turns at corners it must turn at
	static int s_aPath[GRID_MAX * GRID_MAX];
	int PathLen = 0;
	for(int Cell = Goal; Cell != -1 && PathLen < (int)(sizeof(s_aPath) / sizeof(s_aPath[0])); Cell = s_aParent[Cell])
		s_aPath[PathLen++] = Cell;

	int OutCount = 0;
	vec2 Cur = From;
	int Last = PathLen - 1; // s_aPath is Goal -> Start
	while(Last >= 0 && OutCount < MaxPoints)
	{
		int Best = -1;
		vec2 BestNode = vec2(0.0f, 0.0f);
		// i = 0 is the goal, so the first reachable node is the farthest one
		for(int i = 0; i <= Last; i++)
		{
			const int Cell = s_aPath[i];
			const vec2 Node = vec2((Cell % Width + MinX + 0.5f) * 32.0f, (Cell / Width + MinY + 0.5f) * 32.0f);
			if(distance(Node, Cur) < 8.0f)
				continue;
			if(!IsPathClear(Cur, Node))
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
	if(OutCount < MaxPoints && distance(Cur, To) >= 1.0f && IsPathClear(Cur, To))
		pOut[OutCount++] = To;

	return OutCount;
}

// push a point out of a solid tile along the nearest free edge and reflect its velocity (inertia bounce)
bool CTeeTentacles::ResolveCollision(vec2 &Pos, vec2 &Prev, float Radius) const
{
	if(!Collision()->CheckPoint(Pos))
		return false;

	const int TileX = (int)std::floor(Pos.x / 32.0f);
	const int TileY = (int)std::floor(Pos.y / 32.0f);
	const vec2 Vel = Pos - Prev;

	struct CExit
	{
		vec2 m_Pos;
		vec2 m_Normal;
		float m_Dist;
	};
	CExit aExits[4] = {
		{vec2(TileX * 32.0f - Radius, Pos.y), vec2(-1.0f, 0.0f), Pos.x - (TileX * 32.0f - Radius)},
		{vec2((TileX + 1) * 32.0f + Radius, Pos.y), vec2(1.0f, 0.0f), (TileX + 1) * 32.0f + Radius - Pos.x},
		{vec2(Pos.x, TileY * 32.0f - Radius), vec2(0.0f, -1.0f), Pos.y - (TileY * 32.0f - Radius)},
		{vec2(Pos.x, (TileY + 1) * 32.0f + Radius), vec2(0.0f, 1.0f), (TileY + 1) * 32.0f + Radius - Pos.y},
	};
	for(int i = 1; i < 4; i++)
	{
		const CExit Tmp = aExits[i];
		int j = i - 1;
		while(j >= 0 && aExits[j].m_Dist > Tmp.m_Dist)
		{
			aExits[j + 1] = aExits[j];
			j--;
		}
		aExits[j + 1] = Tmp;
	}
	for(const CExit &Exit : aExits)
	{
		if(Collision()->CheckPoint(Exit.m_Pos))
			continue;
		// Slide along the wall instead of reflecting. Reflecting injected energy back into the
		// verlet chain, which made an arm bounce and jitter while it traced a corner; removing
		// only the inward component keeps the tangential motion and settles the arm on the wall.
		// Sliding scales the tangential part down too, so an arm rests on the wall instead of
		// vibrating against it.
		vec2 NewVel = Vel;
		const float Into = dot(Vel, Exit.m_Normal);
		if(Into < 0.0f)
			NewVel -= Exit.m_Normal * Into;
		NewVel *= 0.5f;
		Pos = Exit.m_Pos;
		Prev = Pos - NewVel;
		return true;
	}
	return false;
}

void CTeeTentacles::StepTentacle(CTentacle &T, int Index, int Count, float Dt, float Time, const vec2 &Root,
	float SizeScale, float SpeedScale, float IdleScale, bool Moving, const vec2 &MoveDir, float TeeSpeed,
	bool HookFlying, bool HookGrabbedTee, bool HookGrabbedTile, const vec2 &HookPos, const vec2 &HookTarget,
	bool PetGrab, const vec2 &PetPos, float PetRadius, float MaxSpeed)
{
	const int Tip = CHAIN_POINTS - 1;
	const float Damping = std::pow(0.93f, Dt * 60.0f);
	const bool Grabber = Index == m_Grabber;
	const float Reach = T.m_Reach;
	const float ReachLen = std::max(Reach, 16.0f);

	// release any hold the moment the tee moves or a grab starts; a held arm just animates
	if(T.m_Holding)
	{
		T.m_HoldTime -= Dt;
		const bool TeeMovedAway = distance(T.m_HoldPos, Root) > 240.0f;
		if(T.m_HoldTime <= 0.0f || TeeMovedAway || Moving)
			T.m_Holding = false;
	}

	vec2 Target = T.m_aPoints[Tip];
	float Cap = 140.0f * IdleScale;
	bool PinTip = false;
	vec2 PinPos = Target;

	T.m_Coil = Approach(T.m_Coil, 0.0f, Dt * 2.5f);

	// a grabbed pet is held the same way a hooked tee or tile is, just with a tighter coil
	const vec2 GrabTarget = PetGrab ? PetPos : HookTarget;
	const bool WantsGrab = Grabber && (HookGrabbedTee || HookGrabbedTile || PetGrab);
	// compact idle size: a big ceiling must not leave the arms stretched across the screen
	const float IdleCap = std::min(ReachLen * T.m_RestFrac, 115.0f * std::clamp(SizeScale, 0.55f, 1.6f));
	// one path probe per frame, reused by the grab check and the steering below
	const bool ClearToGrab = WantsGrab && IsPathClear(Root, GrabTarget);
	// an arm may stretch to a hooked point the way the rope does, so distance alone does not gate it.
	// Pinning still needs either a clear line or a tip that already walked around a corner close by,
	// and in the tip case the tip itself must see the hook, otherwise the grip forms through the wall
	const bool TipClose = distance(T.m_aPoints[Tip], GrabTarget) < 56.0f;
	const bool TipClear = TipClose && IsPathClear(T.m_aPoints[Tip], GrabTarget);
	// a grip that spans a wall is not a grip: the arm has to reach the hook the way a body can.
	// Sampling each segment catches a thin wall between two points that were both pushed outside it
	bool ChainCrossesWall = false;
	if(WantsGrab)
	{
		const CCollision *pCollision = Collision();
		for(int j = 0; j < Tip && pCollision != nullptr && !ChainCrossesWall; j++)
		{
			const vec2 Delta = T.m_aPoints[j + 1] - T.m_aPoints[j];
			for(int s = 1; s <= 3; s++)
			{
				if(pCollision->CheckPoint(T.m_aPoints[j] + Delta * (s / 4.0f)))
				{
					ChainCrossesWall = true;
					break;
				}
			}
		}
	}
	const bool InGrabRange = WantsGrab && !ChainCrossesWall && (ClearToGrab || TipClear);

	if(InGrabRange)
	{
		if(T.m_Coil > 0.001f || distance(T.m_aPoints[Tip], GrabTarget) < 40.0f * std::clamp(SizeScale, 0.5f, 2.0f))
		{
			// captured: wind around the held point until the hook is released
			T.m_Coil = Approach(T.m_Coil, 1.0f, Dt * 3.0f);
			T.m_Orbit += Dt * (HookGrabbedTile ? 2.2f : 3.2f) * SpeedScale;
			// a tile is gripped tight, a tee gets a looser coil, a pet is held close so it stays readable
			const float OrbitBase = PetGrab ? std::max(12.0f * SizeScale, PetRadius + 4.0f) : (HookGrabbedTile ? 12.0f : 30.0f);
			const float OrbitR = OrbitBase * SizeScale * (1.0f - 0.10f * T.m_Coil) +
					     std::sin(Time * 3.0f) * 1.5f;
			PinPos = GrabTarget + direction(T.m_Orbit) * OrbitR;
			// the orbit dips into the tile the hook sits on; keep the tip on the free side of it
			if(Collision() != nullptr && Collision()->CheckPoint(PinPos))
				PinPos = GrabTarget;
			PinTip = true;
			T.m_aPrev[Tip] = PinPos - direction(T.m_Orbit + pi * 0.5f) * OrbitR * 3.2f * SpeedScale * Dt;
			T.m_aPoints[Tip] = PinPos;
			T.m_Gripped = HookGrabbedTile || PetGrab;
			T.m_GripPos = GrabTarget;
		}
		else
		{
			Target = GrabTarget;
			Cap = MaxSpeed * 1.6f;
		}
	}
	else if(WantsGrab)
	{
		// out of reach: strain toward the hook point without pinning
		Target = GrabTarget;
		Cap = MaxSpeed * 1.6f;
		T.m_Gripped = false;
	}
	else if(Grabber && HookFlying)
	{
		// chase the flying hook tip
		Target = HookPos;
		Cap = MaxSpeed * 1.5f;
		T.m_Gripped = false;
	}
	else if(Moving)
	{
		// direction eases toward the travel vector: raw velocity flapped on every strafe and the arms
		// snapped from side to side with it
		const float WantAngle = angle(MoveDir);
		if(!T.m_MoveInit)
		{
			T.m_MoveAngle = WantAngle;
			T.m_MoveInit = true;
		}
		T.m_MoveAngle = ApproachAngle(T.m_MoveAngle, WantAngle, Dt * 2.2f);
		const float Spread = (Count > 1 ? Index / (float)(Count - 1) - 0.5f : 0.0f) * 0.55f;
		const float Swing = 0.10f * std::sin(Time * 0.8f + T.m_Seed * 9.0f);
		Target = Root + direction(T.m_MoveAngle + Spread + Swing) * T.m_Length;
		// outrun the tee or the arm trails behind like a rope, but never slingshot past its own reach
		Cap = std::clamp(TeeSpeed + 90.0f, MaxSpeed, MaxSpeed * 2.2f);
		T.m_Gripped = false;
	}
	else
	{
		// idle: each arm keeps to its own sector; a full sweep made them revolve around the tee
		const float Wander = T.m_Phase + std::sin(Time * 0.19f * IdleScale + T.m_Seed * 9.1f) * 0.85f +
				     std::sin(Time * 0.083f * IdleScale + T.m_Seed * 4.7f) * 0.45f;
		T.m_Angle = ApproachAngle(T.m_Angle, Wander, Dt * 0.8f * IdleScale);
		if(T.m_Holding)
		{
			// keep the arm where it was left and just let it breathe
			Target = T.m_HoldPos + direction(T.m_Angle) * std::sin(Time * 0.9f * IdleScale + T.m_Phase * 2.0f) * 4.0f;
		}
		else
		{
			const float Rest = std::min(T.m_Length, IdleCap) * (0.80f + 0.16f * std::sin(Time * 0.7f * IdleScale + T.m_Phase * 2.0f));
			Target = Root + direction(T.m_Angle) * Rest;
			// a slow Lissajous drift so the arm floats around the tee instead of pulsing in place
			Target += vec2(std::sin(Time * 0.33f * IdleScale + T.m_Seed * 6.3f) * 9.0f * std::clamp(SizeScale, 0.5f, 1.6f),
				std::cos(Time * 0.21f * IdleScale + T.m_Seed * 3.9f) * 7.0f * std::clamp(SizeScale, 0.5f, 1.6f));
		}
		// proportional homing: a tip left far behind returns quickly, a close one drifts lazily
		Cap = std::max(140.0f * IdleScale, distance(T.m_aPoints[Tip], Target) * (1.5f * IdleScale) + 60.0f);
		T.m_Gripped = false;
	}

	// When the target is not visible, build a wall-hugging polyline. The arm follows that polyline
	// instead of pointing straight at the target and grinding into the wall. The detour is cached
	// per arm, because rebuilding A* every frame made the arm snap between routes at a corner.
	// Grabbing/chasing arms always use it; moving arms use it too so they arc around a wall
	// ahead instead of bouncing off it.
	const float ToTarget = distance(Root, Target);
	const bool TargetClear = (Target == GrabTarget && WantsGrab) ? ClearToGrab : IsPathClear(Root, Target);
	vec2 aPath[48];
	int PathCount = 0;
	float PathLen = 0.0f;
	const bool WantPath = ToTarget > 1.0f && !TargetClear && (WantsGrab || (Grabber && HookFlying) || Moving);
	if(WantPath)
	{
		T.m_PathTimer -= Dt;
		if(T.m_PathTimer <= 0.0f || distance(T.m_PathGoal, Target) > 20.0f ||
			distance(T.m_PathRoot, Root) > 32.0f)
		{
			T.m_PathCount = FindPathPolyline(Root, Target, T.m_aPath, (int)(sizeof(T.m_aPath) / sizeof(T.m_aPath[0])));
			T.m_PathGoal = Target;
			T.m_PathRoot = Root;
			T.m_PathTimer = 0.12f;
		}
		PathCount = T.m_PathCount;
		for(int i = 0; i < PathCount; i++)
			aPath[i] = T.m_aPath[i];
		vec2 Prev = Root;
		for(int i = 0; i < PathCount; i++)
		{
			PathLen += distance(Prev, aPath[i]);
			Prev = aPath[i];
		}
	}
	else
	{
		T.m_PathCount = 0;
		T.m_PathTimer = 0.0f;
	}
	// live length: idle stays a compact pet near the tee and only occasionally reaches out to its own
	// resting length, otherwise a 1000 unit ceiling left the arms permanently stretched across the screen
	const float MinLen = std::max(24.0f, 16.0f * std::clamp(SizeScale, 0.5f, 2.0f));
	const float RestLen = ReachLen * T.m_RestFrac;
	float DesiredLen;
	if(PinTip)
		// slack for the coil radius, otherwise the chain cannot wrap the held point
		DesiredLen = distance(Root, GrabTarget) + 24.0f * std::clamp(SizeScale, 0.5f, 2.0f);
	else if(WantsGrab || (Grabber && HookFlying))
		// a detour around a wall is longer than the straight line, so give the arm the real path length
		DesiredLen = PathCount > 0 ? PathLen * 1.05f : distance(Root, Target) * 1.5f + 32.0f;
	else if(Moving)
		DesiredLen = std::min(RestLen, IdleCap * 1.45f) * (1.05f + 0.10f * std::sin(Time * 0.9f + T.m_Seed * 7.3f));
	else if(T.m_Holding)
		// the arm stays exactly where it was; only the length follows the distance to that spot
		DesiredLen = distance(Root, T.m_HoldPos) + 16.0f * std::clamp(SizeScale, 0.5f, 2.0f);
	else
	{
		// slow per-arm reach cycle: mostly compact, now and then stretching out toward the ceiling
		const float Rate = 0.09f + 0.06f * Hash01(T.m_Seed * 3.1f);
		const float Pulse = std::pow(0.5f + 0.5f * std::sin(Time * Rate * IdleScale + T.m_Seed * 4.1f), 8.0f);
		const float ReachOut = std::min(RestLen, 320.0f * std::clamp(SizeScale, 0.55f, 1.6f));
		DesiredLen = mix(IdleCap * (0.70f + 0.15f * std::sin(Time * 0.55f * IdleScale + T.m_Seed * 2.3f)), ReachOut, Pulse);
	}

	// the rope stretches past hook_length once something is hooked, so the arm stretches too
	float MaxLen = ReachLen;
	if(HookGrabbedTile && !PetGrab)
		// hooking a wall has no length limit: the arm stretches along the detour path,
		// which is always longer than the straight line to the wall
		MaxLen = std::max(ReachLen, PathCount > 0 ? PathLen * 1.15f : distance(Root, GrabTarget) * 2.0f + 64.0f);
	else if(WantsGrab || PinTip || (Grabber && HookFlying))
		MaxLen = std::max(ReachLen, std::min(PathCount > 0 ? PathLen : distance(Root, GrabTarget), ReachLen * 2.5f));
	T.m_Length = mix(T.m_Length, std::clamp(DesiredLen, MinLen, MaxLen), 1.0f - std::exp(-Dt * 3.5f));

	// rest arc: the arm is steered onto a curved spine, so it holds a bend instead of snapping taut
	const float CurlRange = Moving ? 0.40f : 1.15f;
	// let the bend flip slowly between arms instead of pinning a fixed side, so the arm
	// curls and undulates the way a living limb does
	const float CurlSign = (Moving || T.m_Gripped) ? ((Index % 2 == 0) ? 1.0f : -1.0f) : std::sin(Time * 0.07f * IdleScale + T.m_Seed * 6.0f);
	T.m_Curl = CurlRange * CurlSign * (0.55f + 0.45f * std::sin(Time * 0.45f * IdleScale + T.m_Seed * 2.1f)) +
		   0.18f * std::sin(Time * 0.21f * IdleScale + T.m_Seed * 5.3f);
	if(Grabber)
		T.m_Curl *= 0.35f; // a grabbing arm is pulled, not held in a pose

	// segment length follows the live arm length; using one value for the arc and the constraints
	// keeps them from fighting, and a variable length per joint folded the arm into an accordion
	const float FrameSegLen = T.m_Length / (float)Tip;
	vec2 aArc[CHAIN_POINTS];
	aArc[0] = Root;
	if(PathCount > 0)
	{
		// walk the polyline at the arm's real segment spacing, then curl past its end
		vec2 Cursor = Root;
		int Seg = 0;
		float SegAng = angle(aPath[0] - Root);
		for(int j = 1; j < CHAIN_POINTS; j++)
		{
			float Remaining = FrameSegLen;
			while(Remaining > 0.0f && Seg < PathCount)
			{
				const vec2 ToSeg = aPath[Seg] - Cursor;
				const float SegLen = length(ToSeg);
				if(SegLen < 0.0001f)
				{
					Seg++;
					continue;
				}
				SegAng = angle(ToSeg);
				if(SegLen <= Remaining)
				{
					Cursor = aPath[Seg];
					Remaining -= SegLen;
					Seg++;
				}
				else
				{
					Cursor += ToSeg / SegLen * Remaining;
					Remaining = 0.0f;
				}
			}
			if(Remaining > 0.0f)
			{
				SegAng += T.m_Curl * (2.0f * j / (float)Tip) / (float)Tip;
				Cursor += direction(SegAng) * Remaining;
			}
			aArc[j] = Cursor;
		}
	}
	else
	{
		float Ang = angle(Target - Root);
		if(length(Target - Root) < 1.0f)
			Ang = T.m_Angle;
		for(int j = 1; j < CHAIN_POINTS; j++)
		{
			// bend grows toward the tip, so the arm droops instead of curving like a banana
			Ang += T.m_Curl * (2.0f * j / (float)Tip) / (float)Tip;
			aArc[j] = aArc[j - 1] + direction(Ang) * FrameSegLen;
		}
	}

	for(int j = 1; j < CHAIN_POINTS; j++)
	{
		vec2 Vel = (T.m_aPoints[j] - T.m_aPrev[j]) * Damping;
		const float VelLen = length(Vel);
		const float MaxStep = (j == Tip ? Cap : 2600.0f) * Dt;
		if(VelLen > MaxStep)
			Vel *= MaxStep / VelLen;
		T.m_aPrev[j] = T.m_aPoints[j];
		T.m_aPoints[j] += Vel;
	}

	// follow the curved spine by position, not by spring force: a spring oscillates at high idle speeds
	// the rate carries SpeedScale, otherwise Target Speed only changed the cap and the arm still moved at 9/s
	// capped at 2x so a high Target Speed does not glue the arm to the spine and kill its inertia
	const float Follow = 1.0f - std::exp(-Dt * 9.0f * std::clamp(SpeedScale, 0.1f, 2.0f));
	for(int j = 1; j < CHAIN_POINTS; j++)
	{
		if(PinTip && j == Tip)
			continue;
		const vec2 Old = T.m_aPoints[j];
		T.m_aPoints[j] = mix(Old, aArc[j], Follow);
		// carry the velocity across so the arm keeps its momentum instead of stalling
		T.m_aPrev[j] += T.m_aPoints[j] - Old;
	}
	if(PinTip)
	{
		T.m_aPoints[Tip] = PinPos;
		T.m_aPrev[Tip] = PinPos;
	}

	// distance + collision relaxation
	for(int Iteration = 0; Iteration < 5; Iteration++)
	{
		T.m_aPoints[0] = Root;
		T.m_aPrev[0] = Root;
		for(int j = 0; j < Tip; j++)
		{
			const vec2 Delta = T.m_aPoints[j + 1] - T.m_aPoints[j];
			const float Dist = length(Delta);
			if(Dist < 0.0001f)
				continue;
			const float Diff = (Dist - FrameSegLen) / Dist;
			if(j == 0)
				T.m_aPoints[j + 1] -= Delta * Diff;
			else
			{
				T.m_aPoints[j] += Delta * Diff * 0.5f;
				T.m_aPoints[j + 1] -= Delta * Diff * 0.5f;
			}
		}
		if(PinTip)
			T.m_aPoints[Tip] = PinPos;
		for(int j = 1; j < CHAIN_POINTS; j++)
		{
			const float Radius = mix(5.5f, 2.0f, j / (float)Tip) * std::clamp(SizeScale, 0.5f, 2.0f);
			ResolveCollision(T.m_aPoints[j], T.m_aPrev[j], Radius);
		}
	}

	// one gentle pass: enough to kill solver noise, not enough to flatten the bend
	for(int j = 1; j < Tip; j++)
	{
		const vec2 Cur = T.m_aPoints[j];
		T.m_aPoints[j] = mix(Cur, (T.m_aPoints[j - 1] + T.m_aPoints[j + 1]) * 0.5f, 0.12f);
	}

	// hard max-length bound, walked from the root: guarantees the arm never exceeds its reach
	for(int j = 1; j < CHAIN_POINTS; j++)
	{
		const vec2 Delta = T.m_aPoints[j] - T.m_aPoints[j - 1];
		const float Dist = length(Delta);
		if(Dist > FrameSegLen)
			T.m_aPoints[j] = T.m_aPoints[j - 1] + Delta * (FrameSegLen / Dist);
	}

	// eased curl side: keeps the rim light on one side instead of flickering joint by joint
	{
		float TotalTurn = 0.0f;
		for(int j = 1; j < Tip; j++)
		{
			const vec2 A = T.m_aPoints[j] - T.m_aPoints[j - 1];
			const vec2 B = T.m_aPoints[j + 1] - T.m_aPoints[j];
			TotalTurn += std::atan2(A.x * B.y - A.y * B.x, dot(A, B));
		}
		if(std::abs(TotalTurn) > 0.5f)
			T.m_Belly = Approach(T.m_Belly, TotalTurn > 0.0f ? 1.0f : -1.0f, Dt * 2.5f);
	}

	// pinned arms keep the tip on the held point; everything else just sits where the solver left it
	if(PinTip)
	{
		T.m_aPoints[Tip] = PinPos;
		T.m_aPrev[Tip] = PinPos;
	}
}

void CTeeTentacles::DrawTentacle(CTentacle &T, float Time, float SizeScale, float IdleScale, bool Moving,
	float Alpha, const ColorRGBA &TeeColor)
{
	// Per-sample shape factors are pure functions of the sample index:
	// compute the pow() tables once instead of per tentacle per frame.
	static const std::array<float, STRIP_SAMPLES> s_aTaper = [] {
		std::array<float, STRIP_SAMPLES> aTable{};
		for(int k = 0; k < STRIP_SAMPLES; k++)
			aTable[k] = 0.28f + 0.72f * std::pow(1.0f - k / (float)(STRIP_SAMPLES - 1), 1.6f);
		return aTable;
	}();
	static const std::array<float, STRIP_SAMPLES> s_aWrithePow = [] {
		std::array<float, STRIP_SAMPLES> aTable{};
		for(int k = 0; k < STRIP_SAMPLES; k++)
			aTable[k] = std::pow(k / (float)(STRIP_SAMPLES - 1), 1.3f);
		return aTable;
	}();
	static const std::array<float, STRIP_SAMPLES> s_aLens = [] {
		std::array<float, STRIP_SAMPLES> aTable{};
		for(int k = 0; k < STRIP_SAMPLES; k++)
			aTable[k] = std::pow(std::sin(k / (float)(STRIP_SAMPLES - 1) * pi), 0.6f);
		return aTable;
	}();
	const float WidthBase = 12.0f * std::clamp(SizeScale, 0.2f, 4.0f);
	// reference palette: deep violet rim, saturated body, soft lavender core streak
	ColorRGBA Body = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_FcTentaclesColor1));
	ColorRGBA Tip = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_FcTentaclesColor2));
	if(g_Config.m_FcTentaclesTeeColor)
	{
		Body = TeeColor;
		Tip = Whiten(TeeColor, 0.35f);
	}
	const ColorRGBA Rim = Blend(Body, ColorRGBA(0.0f, 0.0f, 0.0f, 1.0f), 0.55f);
	const ColorRGBA Core = Whiten(Tip, 0.45f);
	const float Belly = T.m_Belly;

	// catmull-rom smoothing over the verlet chain
	vec2 aP[STRIP_SAMPLES];
	float aW[STRIP_SAMPLES];
	vec2 aN[STRIP_SAMPLES];
	const int Segs = CHAIN_POINTS - 1;
	for(int k = 0; k < STRIP_SAMPLES; k++)
	{
		const float T01 = k / (float)(STRIP_SAMPLES - 1);
		const float TChain = T01 * Segs;
		const int s = std::min((int)TChain, Segs - 1);
		const float f = TChain - s;
		aP[k] = Catmull(T.m_aPoints[std::max(s - 1, 0)], T.m_aPoints[s], T.m_aPoints[s + 1], T.m_aPoints[std::min(s + 2, Segs)], f);
		// heavy near the body, natural taper, blunt rounded end
		aW[k] = WidthBase * s_aTaper[k];
	}

	// one slow wide bend keeps the silhouette calm instead of rippling
	float Writhe = IdleScale * ((Moving || T.m_Gripped) ? 0.35f : 1.0f);
	if(T.m_Coil > 0.01f)
		Writhe *= (1.0f - T.m_Coil);
	for(int k = 0; k < STRIP_SAMPLES; k++)
	{
		const float T01 = k / (float)(STRIP_SAMPLES - 1);
		const vec2 Tangent = aP[std::min(k + 1, STRIP_SAMPLES - 1)] - aP[std::max(k - 1, 0)];
		const float Len = length(Tangent);
		if(Len < 0.001f)
			continue;
		const vec2 Normal = vec2(-Tangent.y, Tangent.x) / Len;
		aP[k] += Normal * (std::sin(T01 * 2.0f - Time * 1.5f * IdleScale + T.m_Phase) * 3.5f * SizeScale * s_aWrithePow[k] * Writhe);
	}

	// recompute normals after the wave pass
	for(int k = 0; k < STRIP_SAMPLES; k++)
	{
		const vec2 Tangent = aP[std::min(k + 1, STRIP_SAMPLES - 1)] - aP[std::max(k - 1, 0)];
		const float Len = length(Tangent);
		aN[k] = Len > 0.001f ? vec2(-Tangent.y, Tangent.x) / Len : vec2(0.0f, 0.0f);
	}

	// soft halo first: the reference limbs have blurred edges, not a hard border
	Graphics()->BlendNormal();
	{
		float aFringe[STRIP_SAMPLES];
		for(int k = 0; k < STRIP_SAMPLES; k++)
			aFringe[k] = aW[k] * 1.30f + 1.5f;
		DrawTube(Graphics(), aP, aFringe, STRIP_SAMPLES, Body, Body, 0.16f * Alpha);
	}

	// dark violet outline, one seamless tube wider than the body
	{
		float aOutline[STRIP_SAMPLES];
		for(int k = 0; k < STRIP_SAMPLES; k++)
			aOutline[k] = aW[k] + 2.0f;
		DrawTube(Graphics(), aP, aOutline, STRIP_SAMPLES, Rim, Rim, Alpha);
	}

	// body, saturated at the root easing into the tip color
	DrawTube(Graphics(), aP, aW, STRIP_SAMPLES, Body, Tip, Alpha);

	// inner sheen as an opaque lighter core: translucent passes stack into visible dots
	{
		static constexpr float s_aScales[] = {0.58f, 0.34f};
		static constexpr float s_aOffsets[] = {0.10f, 0.28f};
		for(int Pass = 0; Pass < 2; Pass++)
		{
			vec2 aStreak[STRIP_SAMPLES];
			float aStreakW[STRIP_SAMPLES];
			for(int k = 0; k < STRIP_SAMPLES; k++)
			{
				const float Lens = s_aLens[k];
				aStreak[k] = aP[k] + aN[k] * Belly * aW[k] * s_aOffsets[Pass];
				aStreakW[k] = aW[k] * s_aScales[Pass] * Lens;
			}
			const ColorRGBA Inner = Pass == 0 ? LerpRGBA(Body, Tip, 0.45f) : LerpRGBA(Body, Core, 0.55f);
			DrawTube(Graphics(), aStreak, aStreakW, STRIP_SAMPLES, Inner, LerpRGBA(Tip, Core, 0.5f), Alpha);
		}
	}

	// tapered end: no cap disc, the tube itself narrows to a soft point
	if(T.m_Gripped)
	{
		Graphics()->BlendAdditive();
		Graphics()->TextureSet(m_GlowTexture);
		Graphics()->QuadsBegin();
		Graphics()->QuadsSetRotation(0.0f);
		const vec2 &TipPos = aP[STRIP_SAMPLES - 1];
		Graphics()->SetColor(Core.WithAlpha(0.35f * Alpha));
		IGraphics::CQuadItem Pad(TipPos.x, TipPos.y, aW[STRIP_SAMPLES - 1] * 5.0f, aW[STRIP_SAMPLES - 1] * 5.0f);
		Graphics()->QuadsDraw(&Pad, 1);
		Graphics()->QuadsEnd();
	}
	Graphics()->BlendNormal();
}
