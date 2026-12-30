#ifndef GAME_CLIENT_COMPONENTS_TCLIENT_KILL_EFFECTS_H
#define GAME_CLIENT_COMPONENTS_TCLIENT_KILL_EFFECTS_H

#include "fx/fgf_glow.h"

#include <base/vmath.h>

#include <engine/graphics.h>

#include <game/client/component.h>

class CKillEffects : public CComponent
{
public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnReset() override;
	void OnMapLoad() override;
	void OnMessage(int MsgType, void *pRawMsg) override;
	void OnNewSnapshot() override;
	void OnRender() override;

	// spawn the configured effect at your own tee (menu preview).
	void Preview();

private:
	enum EStyle
	{
		STYLE_PORTAL = 0,
		STYLE_JET,
		STYLE_ANVIL,
		STYLE_RANDOM,
	};
	enum
	{
		MAX_EFFECTS = 24,
	};

	struct SEffect
	{
		int m_Style = STYLE_PORTAL;
		int m_ClientId = -1;
		bool m_Own = false;
		bool m_ExitPortal = false;
		bool m_ExitSpawned = false;
		bool m_Impacted = false;
		vec2 m_Pos;
		vec2 m_DeathPos;
		float m_Age = 0.0f;
		float m_Duration = 1.0f;
		float m_Alpha = 1.0f;
		float m_SpawnAcc = 0.0f;
		// jet state
		vec2 m_JetPos;
		vec2 m_JetVel;
		float m_JetAngle = 0.0f;
		float m_TrailAcc = 0.0f;
	};

	struct SPalette
	{
		ColorRGBA m_Primary;
		ColorRGBA m_Secondary;
		ColorRGBA m_Core;
	};

	SEffect m_aEffects[MAX_EFFECTS];
	int m_NumEffects = 0;
	CGlowParticles m_Glow;
	IGraphics::CTextureHandle m_GlowTexture;
	IGraphics::CTextureHandle m_RingTexture;
	IGraphics::CTextureHandle m_BeamTexture;
	float m_LastTime = 0.0f;
	bool m_aPrevLocalActive[2] = {false, false};

	static SPalette Palette();
	static int ResolveStyle();

	void Clear();
	void AddEffect(int Style, int ClientId, bool Own, vec2 Pos, float Alpha, bool ExitPortal = false);
	void OnLocalRespawn(int ClientId, vec2 Pos);
	void Update(float Passed);
	void DrawEffect(const SEffect &Effect, const SPalette &Palette);
	void DrawPortal(const SEffect &Effect, const SPalette &Palette, float Radius, float Open);
	void DrawJet(const SEffect &Effect, float Scale);
	void DrawAnvil(const SEffect &Effect, float Scale);
	void DrawArcs(vec2 Center, float Radius, float Width, float StartAngle, float Span, int NumPoints, ColorRGBA Color);
	void SpawnWisps(SEffect &Effect, const SPalette &Palette, float Radius, float Open, float Dt);
	void JetImpact(SEffect &Effect);
	void AnvilImpact(SEffect &Effect);
	void AddShake(bool Own, float Amount);
	float EffectAlpha(const SEffect &Effect) const;
};

#endif
