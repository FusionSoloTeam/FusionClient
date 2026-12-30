// kill effects: visual theatre when a tee dies (kill bind / death tile). draw-only: nothing here affects gameplay, inputs or the server.
#include "kill_effects.h"

#include "fx/own_tee.h"

#include <base/math.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/shared/protocol.h>

#include <generated/protocol.h>

#include <game/client/gameclient.h>
#include <game/gamecore.h>

#include <algorithm>
#include <cmath>

using FgfGlow::Blend;
using FgfGlow::Whiten;

static float KillEffectSize()
{
	return g_Config.m_FcKillEffectSize / 100.0f;
}

static float EaseOut(float t)
{
	t = std::clamp(t, 0.0f, 1.0f);
	return 1.0f - (1.0f - t) * (1.0f - t);
}

void CKillEffects::OnInit()
{
	m_GlowTexture = FgfGlow::CreateGlowTexture(Graphics());
	m_RingTexture = FgfGlow::CreateRingTexture(Graphics());
	m_BeamTexture = FgfGlow::CreateBeamTexture(Graphics());
}

void CKillEffects::OnReset()
{
	Clear();
	m_LastTime = 0.0f;
	m_aPrevLocalActive[0] = false;
	m_aPrevLocalActive[1] = false;
}

void CKillEffects::OnMapLoad()
{
	Clear();
}

void CKillEffects::Clear()
{
	m_NumEffects = 0;
	m_Glow.Clear();
}

CKillEffects::SPalette CKillEffects::Palette()
{
	const ColorHSLA Hsl(g_Config.m_FcKillEffectColor);
	ColorHSLA DeepHsl = Hsl;
	DeepHsl.h = std::fmod(DeepHsl.h + 0.08f, 1.0f);
	DeepHsl.l *= 0.75f;

	SPalette Result;
	Result.m_Primary = color_cast<ColorRGBA>(Hsl);
	Result.m_Secondary = color_cast<ColorRGBA>(DeepHsl);
	Result.m_Core = Whiten(Result.m_Primary, 0.6f);
	return Result;
}

int CKillEffects::ResolveStyle()
{
	const int Style = std::clamp(g_Config.m_FcKillEffectStyle, 0, (int)STYLE_RANDOM);
	if(Style != STYLE_RANDOM)
		return Style;
	return (int)(random_float() * 3.0f) % 3;
}

float CKillEffects::EffectAlpha(const SEffect &Effect) const
{
	return Effect.m_Alpha;
}

void CKillEffects::AddShake(bool Own, float Amount)
{
	if(!Own || g_Config.m_FcKillEffectShake <= 0)
		return;
	GameClient()->m_Lightning.AddShake(g_Config.m_FcKillEffectShake / 100.0f * 14.0f * Amount);
}

void CKillEffects::AddEffect(int Style, int ClientId, bool Own, vec2 Pos, float Alpha, bool ExitPortal)
{
	if(m_NumEffects >= MAX_EFFECTS)
	{
		// reuse the oldest slot.
		for(int i = 1; i < m_NumEffects; i++)
			m_aEffects[i - 1] = m_aEffects[i];
		m_NumEffects--;
	}

	SEffect &Effect = m_aEffects[m_NumEffects++];
	Effect = SEffect{};
	Effect.m_Style = Style;
	Effect.m_ClientId = ClientId;
	Effect.m_Own = Own;
	Effect.m_ExitPortal = ExitPortal;
	Effect.m_Pos = Pos;
	Effect.m_DeathPos = Pos;
	Effect.m_Alpha = std::clamp(Alpha, 0.0f, 1.0f);

	const float Size = KillEffectSize();
	switch(Style)
	{
	case STYLE_PORTAL:
		Effect.m_Duration = ExitPortal ? 1.15f : 1.7f;
		break;
	case STYLE_JET:
	{
		Effect.m_Duration = 2.4f; // impact ends it sooner
		const float Side = random_float() < 0.5f ? 0.0f : pi;
		const float Angle = Side + random_float(-0.55f, 0.55f);
		Effect.m_JetPos = Pos + direction(Angle) * 900.0f * Size;
		Effect.m_JetVel = direction(Angle + pi) * 1500.0f;
		Effect.m_JetAngle = Angle + pi;
		break;
	}
	case STYLE_ANVIL:
		Effect.m_Duration = 1.05f;
		break;
	default:
		Effect.m_Duration = 1.0f;
		break;
	}
}

void CKillEffects::Preview()
{
	const int ClientId = GameClient()->m_Snap.m_LocalClientId;
	if(ClientId < 0)
		return;
	const vec2 Pos = GameClient()->m_aClients[ClientId].m_RenderPos;
	AddEffect(ResolveStyle(), ClientId, true, Pos, 1.0f);
}

void CKillEffects::OnMessage(int MsgType, void *pRawMsg)
{
	if(MsgType != NETMSGTYPE_SV_KILLMSG || !g_Config.m_FcKillEffect)
		return;
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;
	if(GameClient()->m_SuppressEvents)
		return;

	const CNetMsg_Sv_KillMsg *pMsg = static_cast<const CNetMsg_Sv_KillMsg *>(pRawMsg);
	const int Victim = pMsg->m_Victim;
	if(Victim < 0 || Victim >= MAX_CLIENTS)
		return;

	const bool Own = BcIsOwnTee(GameClient(), Victim);
	if(!Own && !g_Config.m_FcKillEffectOthers)
		return;
	if(!g_Config.m_FcKillEffectAllWeapons && pMsg->m_Weapon != WEAPON_SELF && pMsg->m_Weapon != WEAPON_WORLD)
		return;

	const vec2 Pos = GameClient()->m_aClients[Victim].m_RenderPos;
	const float Alpha = GameClient()->IsOtherTeam(Victim) ? g_Config.m_ClShowOthersAlpha / 100.0f : 1.0f;
	AddEffect(ResolveStyle(), Victim, Own, Pos, Alpha);
}

void CKillEffects::OnNewSnapshot()
{
	if(!g_Config.m_FcKillEffect)
		return;
	for(int i = 0; i < 2; i++)
	{
		const int ClientId = GameClient()->m_aLocalIds[i];
		const bool Active = ClientId >= 0 && GameClient()->m_Snap.m_aCharacters[ClientId].m_Active;
		if(Active && !m_aPrevLocalActive[i])
		{
			const auto &Char = GameClient()->m_Snap.m_aCharacters[ClientId].m_Cur;
			OnLocalRespawn(ClientId, vec2(Char.m_X, Char.m_Y));
		}
		if(ClientId >= 0)
			m_aPrevLocalActive[i] = Active;
	}
}

void CKillEffects::OnLocalRespawn(int ClientId, vec2 Pos)
{
	// a portal death gets a matching exit portal at the spawn point.
	const int Num = m_NumEffects;
	for(int i = 0; i < Num; i++)
	{
		SEffect &Effect = m_aEffects[i];
		if(Effect.m_Own && !Effect.m_ExitPortal && !Effect.m_ExitSpawned && Effect.m_ClientId == ClientId && Effect.m_Style == STYLE_PORTAL)
		{
			Effect.m_ExitSpawned = true;
			AddEffect(STYLE_PORTAL, -1, false, Pos, Effect.m_Alpha, true);
			break;
		}
	}
}

void CKillEffects::SpawnWisps(SEffect &Effect, const SPalette &Palette, float Radius, float Open, float Dt)
{
	if(Open < 0.25f || Radius < 1.0f)
		return;
	const float Size = KillEffectSize();
	Effect.m_SpawnAcc += Dt * 46.0f;
	while(Effect.m_SpawnAcc >= 1.0f)
	{
		Effect.m_SpawnAcc -= 1.0f;
		CGlowParticles::CSpark *pSpark = m_Glow.NewSpark();
		if(!pSpark)
			break;
		const float Life = random_float(0.45f, 0.85f);
		const float StartRadius = Radius * random_float(1.25f, 1.65f);
		pSpark->m_Orbital = true;
		pSpark->m_Center = Effect.m_Pos;
		pSpark->m_Radius = StartRadius;
		pSpark->m_RadialSpeed = -StartRadius / Life;
		pSpark->m_Angle = random_angle();
		pSpark->m_AngularSpeed = random_float(4.0f, 8.0f);
		pSpark->m_LifeSpan = Life;
		pSpark->m_StartSize = random_float(5.0f, 11.0f) * Size;
		pSpark->m_EndSize = pSpark->m_StartSize * 0.3f;
		pSpark->m_StartAlpha = 0.85f * Effect.m_Alpha * Open;
		pSpark->m_EndAlpha = 0.0f;
		pSpark->m_Color = (random_float() < 0.4f) ? Palette.m_Core : Blend(Palette.m_Primary, Palette.m_Secondary, random_float());
	}
}

void CKillEffects::JetImpact(SEffect &Effect)
{
	const float Size = KillEffectSize();
	const vec2 Pos = Effect.m_JetPos;
	const float Alpha = Effect.m_Alpha;
	m_Glow.AddRing(Pos, 0.45f, 30.0f * Size, 340.0f * Size, 0.9f * Alpha, ColorRGBA(1.0f, 0.55f, 0.15f));
	m_Glow.AddRing(Pos, 0.6f, 12.0f * Size, 230.0f * Size, 0.85f * Alpha, ColorRGBA(1.0f, 0.95f, 0.85f));

	for(int i = 0; i < 26; i++)
	{
		CGlowParticles::CSpark *pSpark = m_Glow.NewSpark();
		if(!pSpark)
			break;
		pSpark->m_Pos = Pos;
		pSpark->m_Vel = random_direction() * random_float(150.0f, 720.0f) * Size;
		pSpark->m_Gravity = 500.0f;
		pSpark->m_Drag = 1.2f;
		pSpark->m_LifeSpan = random_float(0.35f, 0.85f);
		pSpark->m_StartSize = random_float(8.0f, 20.0f) * Size;
		pSpark->m_EndSize = 0.0f;
		pSpark->m_StartAlpha = Alpha;
		pSpark->m_EndAlpha = 0.0f;
		pSpark->m_Color = ColorRGBA(1.0f, random_float(0.4f, 0.8f), 0.15f);
		pSpark->m_ShiftColor = true;
		pSpark->m_EndColor = ColorRGBA(0.85f, 0.2f, 0.05f);
	}
	for(int i = 0; i < 14; i++)
	{
		CGlowParticles::CSpark *pSpark = m_Glow.NewSpark();
		if(!pSpark)
			break;
		pSpark->m_Pos = Pos + random_direction() * random_float(0.0f, 24.0f) * Size;
		pSpark->m_Vel = random_direction() * random_float(40.0f, 240.0f) * Size + vec2(0.0f, -60.0f);
		pSpark->m_Gravity = -180.0f;
		pSpark->m_Drag = 1.6f;
		pSpark->m_LifeSpan = random_float(0.7f, 1.25f);
		pSpark->m_StartSize = random_float(16.0f, 28.0f) * Size;
		pSpark->m_EndSize = pSpark->m_StartSize * 1.9f;
		pSpark->m_StartAlpha = 0.4f * Alpha;
		pSpark->m_EndAlpha = 0.0f;
		pSpark->m_Color = ColorRGBA(0.32f, 0.32f, 0.34f);
	}
	for(int i = 0; i < 10; i++)
	{
		CGlowParticles::CSpark *pSpark = m_Glow.NewSpark();
		if(!pSpark)
			break;
		pSpark->m_Pos = Pos;
		pSpark->m_Vel = random_direction() * random_float(300.0f, 900.0f) * Size;
		pSpark->m_Gravity = 900.0f;
		pSpark->m_Drag = 0.4f;
		pSpark->m_Stretch = 0.05f;
		pSpark->m_LifeSpan = random_float(0.4f, 0.8f);
		pSpark->m_StartSize = random_float(3.0f, 6.0f) * Size;
		pSpark->m_EndSize = 0.0f;
		pSpark->m_StartAlpha = Alpha;
		pSpark->m_EndAlpha = 0.0f;
		pSpark->m_Color = ColorRGBA(0.15f, 0.15f, 0.17f);
	}
	AddShake(Effect.m_Own, 1.0f);
}

void CKillEffects::AnvilImpact(SEffect &Effect)
{
	const float Size = KillEffectSize();
	const vec2 Pos = Effect.m_Pos;
	const float Alpha = Effect.m_Alpha;
	m_Glow.AddRing(Pos + vec2(0.0f, 18.0f * Size), 0.4f, 20.0f * Size, 200.0f * Size, 0.7f * Alpha, ColorRGBA(0.75f, 0.72f, 0.65f));
	m_Glow.AddRing(Pos, 0.35f, 10.0f * Size, 130.0f * Size, 0.6f * Alpha, ColorRGBA(1.0f, 0.9f, 0.4f));

	for(int i = 0; i < 18; i++)
	{
		CGlowParticles::CSpark *pSpark = m_Glow.NewSpark();
		if(!pSpark)
			break;
		const float Side = random_float() < 0.5f ? -1.0f : 1.0f;
		pSpark->m_Pos = Pos + vec2(Side * random_float(0.0f, 30.0f), 20.0f) * Size;
		pSpark->m_Vel = vec2(Side * random_float(120.0f, 420.0f), -random_float(20.0f, 180.0f)) * Size;
		pSpark->m_Gravity = 900.0f;
		pSpark->m_Drag = 1.0f;
		pSpark->m_LifeSpan = random_float(0.35f, 0.7f);
		pSpark->m_StartSize = random_float(5.0f, 11.0f) * Size;
		pSpark->m_EndSize = 0.0f;
		pSpark->m_StartAlpha = 0.8f * Alpha;
		pSpark->m_EndAlpha = 0.0f;
		pSpark->m_Color = ColorRGBA(0.7f, 0.67f, 0.6f);
	}
	for(int i = 0; i < 8; i++)
	{
		CGlowParticles::CSpark *pSpark = m_Glow.NewSpark();
		if(!pSpark)
			break;
		pSpark->m_Pos = Pos;
		pSpark->m_Vel = vec2(random_float(-160.0f, 160.0f), -random_float(120.0f, 320.0f)) * Size;
		pSpark->m_Gravity = 300.0f;
		pSpark->m_Drag = 0.8f;
		pSpark->m_LifeSpan = random_float(0.4f, 0.7f);
		pSpark->m_StartSize = random_float(4.0f, 8.0f) * Size;
		pSpark->m_EndSize = 0.0f;
		pSpark->m_StartAlpha = Alpha;
		pSpark->m_EndAlpha = 0.0f;
		pSpark->m_Color = ColorRGBA(1.0f, 0.85f, 0.3f);
	}
	AddShake(Effect.m_Own, 0.7f);
}

void CKillEffects::Update(float Passed)
{
	const SPalette Pal = Palette();
	for(int i = 0; i < m_NumEffects;)
	{
		SEffect &Effect = m_aEffects[i];
		Effect.m_Age += Passed;

		// own effects home to your tee so they stay visible (portal and anvil stay at the death spot) after the camera snaps to the spawn point on respawn.
		if(Effect.m_Own && Effect.m_ClientId >= 0 && Effect.m_Style != STYLE_PORTAL && Effect.m_Style != STYLE_ANVIL)
		{
			if(GameClient()->m_aLocalIds[0] == Effect.m_ClientId || GameClient()->m_aLocalIds[1] == Effect.m_ClientId)
			{
				if(GameClient()->m_Snap.m_aCharacters[Effect.m_ClientId].m_Active)
					Effect.m_Pos = GameClient()->m_aClients[Effect.m_ClientId].m_RenderPos;
			}
		}

		const float Size = KillEffectSize();
		switch(Effect.m_Style)
		{
		case STYLE_PORTAL:
		{
			const float OpenT = Effect.m_ExitPortal ? 0.3f : 0.35f;
			const float CloseStart = Effect.m_Duration - 0.45f;
			float Open = 1.0f;
			if(Effect.m_Age < OpenT)
				Open = EaseOut(Effect.m_Age / OpenT);
			else if(Effect.m_Age > CloseStart)
				Open = std::clamp(1.0f - (Effect.m_Age - CloseStart) / 0.45f, 0.0f, 1.0f);
			SpawnWisps(Effect, Pal, 86.0f * Size * Open, Open, Passed);
			break;
		}
		case STYLE_JET:
		{
			if(!Effect.m_Impacted)
			{
				const vec2 ToTarget = Effect.m_Pos - Effect.m_JetPos;
				const float Dist = length(ToTarget);
				const float Speed = std::clamp(Dist * 3.0f, 1400.0f, 6500.0f);
				const vec2 Desired = normalize(ToTarget) * Speed;
				Effect.m_JetVel = mix(Effect.m_JetVel, Desired, std::clamp(Passed * 5.0f, 0.0f, 1.0f));
				Effect.m_JetPos += Effect.m_JetVel * Passed;
				if(length(Effect.m_JetVel) > 1.0f)
				{
					float Diff = angle(Effect.m_JetVel) - Effect.m_JetAngle;
					while(Diff > pi)
						Diff -= 2.0f * pi;
					while(Diff < -pi)
						Diff += 2.0f * pi;
					Effect.m_JetAngle += Diff * std::clamp(Passed * 8.0f, 0.0f, 1.0f);
				}
				// trail: smoke puffs and afterburner flames.
				Effect.m_TrailAcc += Passed * 55.0f;
				while(Effect.m_TrailAcc >= 1.0f)
				{
					Effect.m_TrailAcc -= 1.0f;
					CGlowParticles::CSpark *pSpark = m_Glow.NewSpark();
					if(!pSpark)
						break;
					const bool Flame = random_float() < 0.45f;
					pSpark->m_Pos = Effect.m_JetPos - direction(Effect.m_JetAngle) * 70.0f * Size + random_direction() * 6.0f * Size;
					pSpark->m_Vel = -Effect.m_JetVel * 0.06f + random_direction() * 40.0f;
					pSpark->m_Gravity = Flame ? 0.0f : -120.0f;
					pSpark->m_Drag = 1.5f;
					pSpark->m_LifeSpan = Flame ? random_float(0.15f, 0.3f) : random_float(0.45f, 0.85f);
					pSpark->m_StartSize = (Flame ? random_float(8.0f, 15.0f) : random_float(10.0f, 20.0f)) * Size;
					pSpark->m_EndSize = Flame ? 0.0f : pSpark->m_StartSize * 1.8f;
					pSpark->m_StartAlpha = (Flame ? 0.9f : 0.45f) * Effect.m_Alpha;
					pSpark->m_EndAlpha = 0.0f;
					pSpark->m_Color = Flame ? ColorRGBA(1.0f, random_float(0.45f, 0.75f), 0.15f) : ColorRGBA(0.55f, 0.55f, 0.58f);
				}
				if(Dist < 55.0f * Size || Effect.m_Age > 1.6f)
				{
					Effect.m_Impacted = true;
					Effect.m_JetPos = Effect.m_Pos;
					Effect.m_Duration = Effect.m_Age + 0.45f;
					JetImpact(Effect);
				}
			}
			break;
		}
		case STYLE_ANVIL:
			if(!Effect.m_Impacted && Effect.m_Age >= 0.5f)
			{
				Effect.m_Impacted = true;
				AnvilImpact(Effect);
			}
			break;
		default:
			break;
		}

		if(Effect.m_Age >= Effect.m_Duration)
		{
			m_aEffects[i] = m_aEffects[--m_NumEffects];
			continue;
		}
		i++;
	}
}

void CKillEffects::DrawArcs(vec2 Center, float Radius, float Width, float StartAngle, float Span, int NumPoints, ColorRGBA Color)
{
	if(Radius < 1.0f || NumPoints < 2)
		return;
	NumPoints = std::min(NumPoints, 64);
	vec2 aPoints[64];
	float aWidths[64];
	for(int i = 0; i < NumPoints; i++)
	{
		const float t = i / (float)(NumPoints - 1);
		const float Angle = StartAngle + Span * t;
		aPoints[i] = Center + direction(Angle) * Radius;
		aWidths[i] = Width * (0.25f + 0.75f * std::sin(t * pi));
	}
	FgfGlow::DrawStrip(Graphics(), aPoints, aWidths, NumPoints, Color);
}

void CKillEffects::DrawPortal(const SEffect &Effect, const SPalette &Pal, float Radius, float Open)
{
	const float Alpha = Effect.m_Alpha * Open;
	if(Radius < 1.0f || Alpha <= 0.0f)
		return;
	const vec2 Center = Effect.m_Pos;

	Graphics()->BlendAdditive();
	Graphics()->TextureSet(m_GlowTexture);
	Graphics()->QuadsBegin();
	Graphics()->QuadsSetRotation(0.0f);
	Graphics()->SetColor(Pal.m_Primary.WithAlpha(0.32f * Alpha));
	IGraphics::CQuadItem OuterQuad(Center.x, Center.y, Radius * 4.4f, Radius * 4.4f);
	Graphics()->QuadsDraw(&OuterQuad, 1);
	Graphics()->SetColor(Pal.m_Core.WithAlpha(0.5f * Alpha));
	IGraphics::CQuadItem InnerQuad(Center.x, Center.y, Radius * 2.1f, Radius * 2.1f);
	Graphics()->QuadsDraw(&InnerQuad, 1);
	Graphics()->QuadsEnd();

	FgfGlow::BeginStrips(Graphics(), m_BeamTexture);
	const float Spin = Effect.m_Age * 3.4f;
	DrawArcs(Center, Radius * 0.98f, Radius * 0.17f, Spin, 4.4f, 28, Pal.m_Primary.WithAlpha(0.85f * Alpha));
	DrawArcs(Center, Radius * 0.76f, Radius * 0.13f, -Spin * 1.3f + 2.0f, 3.6f, 24, Pal.m_Secondary.WithAlpha(0.8f * Alpha));
	DrawArcs(Center, Radius * 0.52f, Radius * 0.12f, Spin * 1.8f + 4.0f, 3.0f, 20, Pal.m_Core.WithAlpha(0.9f * Alpha));
	Graphics()->QuadsEnd();
	Graphics()->BlendNormal();
}

static vec2 Rotated(vec2 Offset, float Angle)
{
	const float c = std::cos(Angle);
	const float s = std::sin(Angle);
	return vec2(Offset.x * c - Offset.y * s, Offset.x * s + Offset.y * c);
}

void CKillEffects::DrawJet(const SEffect &Effect, float Scale)
{
	if(Effect.m_Impacted)
		return;
	const float Angle = Effect.m_JetAngle;
	const vec2 Pos = Effect.m_JetPos;
	const float Alpha = Effect.m_Alpha;

	auto P = [&](vec2 Local) { return Pos + Rotated(Local * Scale, Angle); };
	auto Poly = [&](const vec2 *aPts, int Num, float Grow, ColorRGBA Color) {
		// triangle fan around the jet center (degenerate freeform quads).
		Graphics()->SetColor(Color);
		IGraphics::CFreeformItem aItems[24];
		for(int i = 0; i < Num; i++)
		{
			const vec2 A = P(aPts[i] * Grow);
			const vec2 B = P(aPts[(i + 1) % Num] * Grow);
			aItems[i] = IGraphics::CFreeformItem(Pos, A, B, B);
		}
		Graphics()->QuadsDrawFreeform(aItems, Num);
	};

	// top-down swept-wing fighter silhouette (x = forward, y = side).
	static const vec2 aJet[] = {
		{78.0f, 0.0f}, {44.0f, 9.0f}, {16.0f, 13.0f}, {-2.0f, 44.0f}, {-30.0f, 50.0f},
		{-36.0f, 14.0f}, {-52.0f, 11.0f}, {-70.0f, 27.0f}, {-62.0f, 0.0f}, {-70.0f, -27.0f},
		{-52.0f, -11.0f}, {-36.0f, -14.0f}, {-30.0f, -50.0f}, {-2.0f, -44.0f}, {16.0f, -13.0f}, {44.0f, -9.0f}};
	static const vec2 aWingR[] = {{16.0f, 13.0f}, {-2.0f, 44.0f}, {-30.0f, 50.0f}, {-36.0f, 14.0f}};
	static const vec2 aWingL[] = {{16.0f, -13.0f}, {-36.0f, -14.0f}, {-30.0f, -50.0f}, {-2.0f, -44.0f}};
	static const vec2 aTailR[] = {{-52.0f, 11.0f}, {-70.0f, 27.0f}, {-62.0f, 0.0f}};
	static const vec2 aTailL[] = {{-52.0f, -11.0f}, {-62.0f, 0.0f}, {-70.0f, -27.0f}};
	static const vec2 aNose[] = {{78.0f, 0.0f}, {44.0f, -9.0f}, {44.0f, 9.0f}};
	static const vec2 aSpine[] = {{52.0f, 0.0f}, {18.0f, -6.0f}, {-44.0f, -5.0f}, {-58.0f, 0.0f}, {-44.0f, 5.0f}, {18.0f, 6.0f}};

	Graphics()->BlendNormal();
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->QuadsSetRotation(0.0f);
	// outline, base airframe, then shaded panels.
	Poly(aJet, 16, 1.09f, ColorRGBA(0.0f, 0.0f, 0.0f, 0.55f * Alpha));
	Poly(aJet, 16, 1.0f, ColorRGBA(0.45f, 0.5f, 0.58f, Alpha));
	Poly(aWingR, 4, 0.97f, ColorRGBA(0.3f, 0.34f, 0.42f, Alpha));
	Poly(aWingL, 4, 0.97f, ColorRGBA(0.3f, 0.34f, 0.42f, Alpha));
	Poly(aTailR, 3, 0.97f, ColorRGBA(0.3f, 0.34f, 0.42f, Alpha));
	Poly(aTailL, 3, 0.97f, ColorRGBA(0.3f, 0.34f, 0.42f, Alpha));
	Poly(aNose, 3, 0.97f, ColorRGBA(0.62f, 0.66f, 0.72f, Alpha));
	Poly(aSpine, 6, 1.0f, ColorRGBA(0.82f, 0.88f, 0.95f, 0.5f * Alpha));
	Graphics()->QuadsEnd();

	// canopy and afterburner flame (additive glow).
	Graphics()->BlendAdditive();
	Graphics()->TextureSet(m_GlowTexture);
	Graphics()->QuadsBegin();
	const float Flicker = 0.85f + random_float() * 0.35f;
	{
		const vec2 C = Pos + Rotated(vec2(30.0f, 0.0f) * Scale, Angle);
		Graphics()->SetColor(ColorRGBA(0.55f, 0.9f, 1.0f, 0.9f * Alpha));
		Graphics()->QuadsSetRotation(Angle);
		IGraphics::CQuadItem Quad(C.x, C.y, 42.0f * Scale, 18.0f * Scale);
		Graphics()->QuadsDraw(&Quad, 1);
	}
	{
		const vec2 C = Pos + Rotated(vec2(-86.0f, 0.0f) * Scale, Angle);
		Graphics()->SetColor(ColorRGBA(1.0f, 0.55f, 0.15f, 0.9f * Alpha));
		Graphics()->QuadsSetRotation(Angle);
		IGraphics::CQuadItem Quad(C.x, C.y, 78.0f * Scale * Flicker, 28.0f * Scale);
		Graphics()->QuadsDraw(&Quad, 1);
		Graphics()->SetColor(ColorRGBA(1.0f, 0.9f, 0.5f, 0.9f * Alpha));
		IGraphics::CQuadItem CoreQuad(C.x, C.y, 42.0f * Scale * Flicker, 15.0f * Scale);
		Graphics()->QuadsDraw(&CoreQuad, 1);
	}
	Graphics()->QuadsEnd();
	Graphics()->QuadsSetRotation(0.0f);
	Graphics()->BlendNormal();
}

void CKillEffects::DrawAnvil(const SEffect &Effect, float Scale)
{
	const float FallT = std::clamp(Effect.m_Age / 0.5f, 0.0f, 1.0f);
	float Alpha = Effect.m_Alpha;
	if(Effect.m_Age > 0.72f)
		Alpha *= std::clamp(1.0f - (Effect.m_Age - 0.72f) / 0.33f, 0.0f, 1.0f);
	if(Alpha <= 0.0f)
		return;
	const vec2 Ground = Effect.m_Pos + vec2(0.0f, 30.0f * Scale);
	const vec2 Pos = Effect.m_Pos + vec2(0.0f, -520.0f * Scale * (1.0f - FallT * FallT));

	// shadow that grows as the anvil falls.
	Graphics()->BlendNormal();
	Graphics()->TextureSet(m_GlowTexture);
	Graphics()->QuadsBegin();
	Graphics()->QuadsSetRotation(0.0f);
	Graphics()->SetColor(ColorRGBA(0.0f, 0.0f, 0.0f, 0.32f * FallT * Effect.m_Alpha));
	IGraphics::CQuadItem ShadowQuad(Ground.x, Ground.y, 150.0f * Scale * (0.35f + 0.65f * FallT), 44.0f * Scale * (0.35f + 0.65f * FallT));
	Graphics()->QuadsDraw(&ShadowQuad, 1);
	Graphics()->QuadsEnd();

	struct SPart
	{
		vec2 m_Offset;
		vec2 m_Size;
		ColorRGBA m_Color;
	};
	const SPart aParts[] = {
		{vec2(0.0f, -27.0f), vec2(106.0f, 20.0f), ColorRGBA(0.48f, 0.5f, 0.55f)},
		{vec2(62.0f, -25.0f), vec2(34.0f, 13.0f), ColorRGBA(0.48f, 0.5f, 0.55f)},
		{vec2(0.0f, -7.0f), vec2(46.0f, 26.0f), ColorRGBA(0.34f, 0.36f, 0.4f)},
		{vec2(0.0f, 14.0f), vec2(78.0f, 18.0f), ColorRGBA(0.42f, 0.44f, 0.48f)},
		{vec2(0.0f, 26.0f), vec2(94.0f, 10.0f), ColorRGBA(0.38f, 0.4f, 0.44f)},
	};
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	// outline pass (slightly larger, black).
	for(const SPart &Part : aParts)
	{
		const vec2 C = Pos + Part.m_Offset * Scale;
		Graphics()->SetColor(ColorRGBA(0.0f, 0.0f, 0.0f, 0.6f * Alpha));
		IGraphics::CQuadItem Quad(C.x, C.y, Part.m_Size.x * Scale * 1.14f, Part.m_Size.y * Scale * 1.14f + 4.0f * Scale);
		Graphics()->QuadsDraw(&Quad, 1);
	}
	for(const SPart &Part : aParts)
	{
		const vec2 C = Pos + Part.m_Offset * Scale;
		Graphics()->SetColor(Part.m_Color.WithAlpha(Alpha));
		IGraphics::CQuadItem Quad(C.x, C.y, Part.m_Size.x * Scale, Part.m_Size.y * Scale);
		Graphics()->QuadsDraw(&Quad, 1);
	}
	// top highlight.
	Graphics()->SetColor(ColorRGBA(1.0f, 1.0f, 1.0f, 0.3f * Alpha));
	{
		const vec2 C = Pos + vec2(-8.0f, -34.0f) * Scale;
		IGraphics::CQuadItem Quad(C.x, C.y, 70.0f * Scale, 5.0f * Scale);
		Graphics()->QuadsDraw(&Quad, 1);
	}
	Graphics()->QuadsEnd();
}

void CKillEffects::DrawEffect(const SEffect &Effect, const SPalette &Pal)
{
	const float Size = KillEffectSize();
	switch(Effect.m_Style)
	{
	case STYLE_PORTAL:
	{
		const float OpenT = Effect.m_ExitPortal ? 0.3f : 0.35f;
		const float CloseStart = Effect.m_Duration - 0.45f;
		float Open = 1.0f;
		if(Effect.m_Age < OpenT)
			Open = EaseOut(Effect.m_Age / OpenT);
		else if(Effect.m_Age > CloseStart)
			Open = std::clamp(1.0f - (Effect.m_Age - CloseStart) / 0.45f, 0.0f, 1.0f);
		DrawPortal(Effect, Pal, 86.0f * Size * Open, Open);
		break;
	}
	case STYLE_JET:
	{
		DrawJet(Effect, Size);
		break;
	}
	case STYLE_ANVIL:
		DrawAnvil(Effect, Size);
		break;
	default:
		break;
	}

	// impact flash right after the jet boom.
	if(Effect.m_Impacted && Effect.m_Style == STYLE_JET)
	{
		const float Since = Effect.m_Age - (Effect.m_Duration - 0.45f);
		if(Since >= 0.0f && Since < 0.3f)
		{
			const float Fade = 1.0f - Since / 0.3f;
			Graphics()->BlendAdditive();
			Graphics()->TextureSet(m_GlowTexture);
			Graphics()->QuadsBegin();
			Graphics()->QuadsSetRotation(0.0f);
			Graphics()->SetColor(ColorRGBA(1.0f, 0.85f, 0.55f, 0.75f * Fade * Effect.m_Alpha));
			const float FlashSize = (260.0f + 500.0f * (Since / 0.3f)) * Size;
			IGraphics::CQuadItem Quad(Effect.m_Pos.x, Effect.m_Pos.y, FlashSize, FlashSize);
			Graphics()->QuadsDraw(&Quad, 1);
			Graphics()->QuadsEnd();
			Graphics()->BlendNormal();
		}
	}
}

void CKillEffects::OnRender()
{
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;
	if(GameClient()->m_SuppressEvents || BcFxSuppressed(GameClient()))
		return;
	if(!g_Config.m_FcKillEffect)
	{
		m_LastTime = LocalTime();
		return;
	}

	const float Time = LocalTime();
	const float Passed = std::clamp(Time - m_LastTime, 0.0f, 0.1f);
	m_LastTime = Time;

	Update(Passed);
	m_Glow.Update(Passed);

	if(m_NumEffects == 0 && !m_Glow.HasAny())
		return;

	const SPalette Pal = Palette();
	const CScreenRect PrevScreen = Graphics()->GetScreen();
	Graphics()->SetScreenRotation(GameClient()->m_Camera.TiltAngle());
	Graphics()->MapScreenToInterface(GameClient()->m_Camera.m_Center.x, GameClient()->m_Camera.m_Center.y, GameClient()->m_Camera.m_RenderZoom);

	for(int i = 0; i < m_NumEffects; i++)
		DrawEffect(m_aEffects[i], Pal);

	Graphics()->BlendAdditive();
	m_Glow.Draw(Graphics(), m_GlowTexture, m_RingTexture);
	Graphics()->BlendNormal();

	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	Graphics()->MapScreen(PrevScreen);
	Graphics()->SetScreenRotation(0.0f);
}
