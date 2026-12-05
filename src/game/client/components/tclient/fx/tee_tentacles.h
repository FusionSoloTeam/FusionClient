/* Copyright © 2026 Fusion Team */
#ifndef GAME_CLIENT_COMPONENTS_TCLIENT_FX_TEE_TENTACLES_H
#define GAME_CLIENT_COMPONENTS_TCLIENT_FX_TEE_TENTACLES_H

#include <base/color.h>
#include <base/vmath.h>

#include <engine/graphics.h>

#include <game/client/component.h>

// Living tentacles that grow out of the local tee: they float around while idle,
// grab collision tiles in front while moving and coil around the hooked target.
class CTeeTentacles : public CComponent
{
public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnReset() override;
	void OnRender() override;

private:
	enum
	{
		MAX_TENTACLES = 16,
		CHAIN_POINTS = 21, // verlet points per tentacle, p[0] = root on the tee, p[CHAIN_POINTS - 1] = tip
		STRIP_SAMPLES = 61, // (CHAIN_POINTS - 1) * 3 + 1 catmull-rom samples, fits FgfGlow::MAX_STRIP_POINTS
	};

	struct CTentacle
	{
		bool m_Active = false;
		vec2 m_aPoints[CHAIN_POINTS];
		vec2 m_aPrev[CHAIN_POINTS];
		float m_Phase = 0.0f; // per tentacle phase, spreads idle targets apart
		float m_Seed = 0.0f; // stable random per tentacle
		float m_Angle = 0.0f; // current idle wander direction
		bool m_Gripped = false; // tip locked onto a held point while the hook is attached
		bool m_Holding = false; // released arm stays in place; idle animation is applied over it
		vec2 m_HoldPos = vec2(0.0f, 0.0f);
		float m_HoldTime = 0.0f; // how long the hold remains valid
		vec2 m_GripPos = vec2(0.0f, 0.0f);
		float m_Coil = 0.0f; // 0..1 how far the grab coil is wound around the target
		float m_Orbit = 0.0f; // current coil angle around the grabbed tee
		float m_Belly = 1.0f; // eased -1..1 side the rim light and suckers sit on
		float m_Curl = 0.0f; // total bend of the rest arc in radians, slowly oscillating
		float m_Reach = 100.0f; // configured maximum length, the same ceiling for every arm
		float m_RestFrac = 0.6f; // this arm's own resting share of that ceiling, rolled once
		float m_Length = 60.0f; // current length, eases between short and its own maximum
		float m_MoveAngle = 0.0f; // smoothed travel direction, so arms do not flip when the tee strafes
		bool m_MoveInit = false;
		// cached wall detour so an arm follows the same polyline for a few frames instead of
		// rebuilding A* every tick and twitching between competing routes at a corner
		vec2 m_aPath[48];
		int m_PathCount = 0;
		vec2 m_PathGoal = vec2(0.0f, 0.0f);
		vec2 m_PathRoot = vec2(0.0f, 0.0f);
		float m_PathTimer = 0.0f;
	};

	IGraphics::CTextureHandle m_GlowTexture;

	CTentacle m_aTentacles[MAX_TENTACLES];
	vec2 m_TeePos = vec2(0.0f, 0.0f);
	vec2 m_TeeVel = vec2(0.0f, 0.0f);
	bool m_HadTee = false;
	int m_Grabber = -1; // tentacle index flying to / holding the hook target
	int m_GrabClientId = -1;
	float m_Alpha = 0.0f;
	float m_LastTime = 0.0f;

	void InitTentacle(CTentacle &T, int Index, int Count, const vec2 &Root, float Reach, float Angle);
	void StepTentacle(CTentacle &T, int Index, int Count, float Dt, float Time, const vec2 &Root,
		float SizeScale, float SpeedScale, float IdleScale, bool Moving, const vec2 &MoveDir, float TeeSpeed,
		bool HookFlying, bool HookGrabbedTee, bool HookGrabbedTile, const vec2 &HookPos, const vec2 &HookTarget,
		bool PetGrab, const vec2 &PetPos, float PetRadius, float MaxSpeed);
	bool ResolveCollision(vec2 &Pos, vec2 &Prev, float Radius) const;
	bool IsPathClear(vec2 From, vec2 To) const;
	int FindPathPolyline(vec2 From, vec2 To, vec2 *pOut, int MaxPoints) const;
	void DrawTentacle(CTentacle &T, float Time, float SizeScale, float IdleScale, bool Moving,
		float Alpha, const ColorRGBA &TeeColor);
	ColorRGBA m_Color = ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f); // last tee body color, kept for the fade-out
};
#endif
