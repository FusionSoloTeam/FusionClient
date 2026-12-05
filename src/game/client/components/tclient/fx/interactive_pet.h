/* Copyright © 2026 Fusion Team */
#ifndef GAME_CLIENT_COMPONENTS_TCLIENT_FX_INTERACTIVE_PET_H
#define GAME_CLIENT_COMPONENTS_TCLIENT_FX_INTERACTIVE_PET_H

#include <base/vmath.h>

#include <engine/graphics.h>

#include <game/client/component.h>

#include <vector>

// A small jelly pet that darts around the local tee on an unpredictable path and
// bounces off hookable, unhookable and hookthrough map tiles. It is drawn as a textured
// sprite and reacts to the local player's hammer, to touching other players and to walls.
class CInteractivePet : public CComponent
{
public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnReset() override;
	void OnRender() override;

	// read by the tentacles so one of them can hold the pet while it is being dragged
	bool IsDragging() const { return m_Dragging; }
	vec2 Pos() const { return m_Pos; }
	float Radius() const { return m_Side * 0.5f; }

private:
	// expression faces in the sprite sheet, row-major
	enum
	{
		EXPR_SMILE = 0,
		EXPR_EXCITED = 1,
		EXPR_ANNOYED = 2,
		EXPR_ANGRY = 3,
		EXPR_SURPRISED = 4,
		EXPR_SLEEPY = 5,
		EXPR_HAPPY = 6,
		EXPR_POUT = 7,
	};

	// one teleporter entrance paired with one of its possible exits
	struct STeleportLink
	{
		vec2 m_In;
		vec2 m_Out;
	};

	// one geometric shard used by the crumble/materialize fragment burst
	struct SFragment
	{
		vec2 m_From = vec2(0.0f, 0.0f);
		vec2 m_Mid = vec2(0.0f, 0.0f);
		vec2 m_To = vec2(0.0f, 0.0f);
		float m_Size = 3.0f;
		float m_Rot = 0.0f;
		float m_RotSpeed = 0.0f;
		float m_Delay = 0.0f;
		float m_Dur = 0.8f;
		bool m_Warm = false; // warm tint for hit materialize, cool for teleport crumble
	};

	vec2 m_Pos = vec2(0.0f, 0.0f);
	vec2 m_Vel = vec2(0.0f, 0.0f);
	vec2 m_Target = vec2(0.0f, 0.0f);
	vec2 m_Squash = vec2(0.0f, 0.0f); // axis-aligned jelly scale offset
	vec2 m_SquashVel = vec2(0.0f, 0.0f);
	vec2 m_DragTarget = vec2(0.0f, 0.0f); // world position the pet is being pulled toward
	vec2 m_aPath[48] = {}; // world-space waypoints around walls, excluding the current position
	int m_PathCount = 0;
	int m_PathIndex = 0;
	vec2 m_PathTarget = vec2(0.0f, 0.0f); // target the cached path was built for
	float m_PathTimer = 0.0f; // seconds until the path is rebuilt
	vec2 m_StuckCheckPos = vec2(0.0f, 0.0f);
	float m_StuckTimer = 0.0f;
	int m_StuckCount = 0;
	std::vector<STeleportLink> m_vTeleports;
	bool m_HasTeleportRoute = false;
	vec2 m_TeleportIn = vec2(0.0f, 0.0f);
	vec2 m_TeleportOut = vec2(0.0f, 0.0f);
	vec2 m_LastTeleportOut = vec2(0.0f, 0.0f);
	float m_TeleportCooldown = 0.0f;
	float m_Angle = 0.0f; // visual tilt
	float m_WanderTimer = 0.0f;
	float m_Seed = 0.0f;
	float m_Alpha = 0.0f;
	float m_LastTime = 0.0f;
	float m_Side = 18.0f; // current visual side length
	float m_Grab = 0.0f; // 0..1 eased, how strongly the cursor holds the pet
	bool m_HadTee = false;
	bool m_Dragging = false;
	bool m_WasDragging = false;
	bool m_MouseDownLast = false;
	int m_Facing = 1;

	IGraphics::CTextureHandle m_Texture;

	// expression / speech state
	int m_Expression = EXPR_SMILE;
	float m_ExpressionTimer = 0.0f;
	float m_ExpressionPop = 1.0f;
	const char *m_pPhrase = nullptr;
	float m_PhraseTimer = 0.0f;
	float m_PhraseCooldown = 0.0f;
	float m_BubbleOffset = 0.0f;
	float m_BubbleVel = 0.0f;
	float m_BounceCooldown = 0.0f;
	float m_PlayerCooldown = 0.0f;
	float m_HitFlash = 0.0f;
	int m_LastAttackTick = -1;

		// far-away crumble teleport: the pet must sit this out for 5s before crumbling
	float m_FarTimer = 0.0f;

	// fragment burst: m_BurstActive 0 = flying to a destination (teleport), 1 = materialize in place (hit)
	bool m_BurstActive = false;
	int m_BurstMode = 0;
	float m_BurstT = 0.0f;
	float m_BurstDur = 1.0f;
	vec2 m_BurstTo = vec2(0.0f, 0.0f);
	std::vector<SFragment> m_vFragments;

	void PickTarget(const vec2 &TeePos, float Range, float Half);
	void Unstick(const vec2 &TeePos, float Half);
	bool SolidAt(vec2 Pos) const;
	bool SolidBox(vec2 Center, float Half) const;
	bool LineClear(vec2 From, vec2 To, float Half) const;
	int FindPath(vec2 From, vec2 To, float Half, vec2 *pOut, int MaxPoints) const;
	void BuildTeleportCache();
	bool FindTeleportRoute(const vec2 &Target, float Half);
	void HandleTeleport(const vec2 &Target);

	void SetExpression(int Expression, float Duration);
	void SayPhrase(const char *const *pPhrases, int NumPhrases, float Duration);
	void StartFragmentBurst(vec2 To, float Dur, int Mode);
	void DrawFragments();
	void UpdateReactions(const vec2 &TeePos, const vec2 &Cursor, int LocalId, float Dt);
	void HandleHammer(const vec2 &TeePos, const vec2 &Cursor, int LocalId);
	void HandlePlayerCollisions(int LocalId, float Half);
	void DrawPet(float Time, float Alpha);
	void DrawBubble(float Time, float Alpha);
};
#endif
