/* Copyright © 2026 BestProject Team */
#ifndef GAME_CLIENT_COMPONENTS_TCLIENT_INPUTS_H
#define GAME_CLIENT_COMPONENTS_TCLIENT_INPUTS_H

#include <base/vmath.h>

namespace TcInputs
{

enum
{
	INPUT_MODE_OFF = 0,
	INPUT_MODE_FAST,
	INPUT_MODE_BEST,
	INPUT_MODE_SAIKO,
	INPUT_MODE_DELTA,
	INPUT_MODE_F,
	INPUT_MODE_CLOUD,
	INPUT_MODE_FUSION = 7,
	INPUT_MODE_ASCEND = 8,
	// merged from nova client (bestclient lineage)
	INPUT_MODE_MEOW = 9,
	INPUT_MODE_ANCIENT = 10,
	INPUT_MODE_NEXT = 11,
	INPUT_MODE_SNOW = 12,
	INPUT_MODE_SALATIK = 13,
	INPUT_MODE_NOVA = 14,
	INPUT_MODE_JUKKI = 15,
	INPUT_MODE_LIGHT = 16,
	INPUT_MODE_AZURE = 17,
	INPUT_MODE_NOVAPILOT = 18,
};

	float EffectiveOffsetTicks();

	void SetAscendSpeed(float Speed);

	int PredictionTicks(float OffsetTicks);
	int PredictionTicksOthers(float OffsetTicks);

	void ApplyOffset(float OffsetTicks, int &Tick, float &Intra);

	float BestInterpolationAmount(float Fraction, float DeltaLength, bool Enable);
	vec2 BestInterpolate(vec2 PrevPos, vec2 CurPos, float Fraction, bool Enable);
	float BestInterpolate(float PrevPos, float CurPos, float Fraction, bool Enable);

	bool FastOthers();
	bool BestOthers();
	bool SaikoOthers();
	bool DeltaOthers();
	bool FOthers();
	bool CloudOthers();
	bool AscendOthers();
	bool MeowOthers();
	bool AncientOthers();
	bool NextOthers();
	bool SnowOthers();
	bool SalatikOthers();
	bool NovaOthers();
	bool JukkiOthers();
	bool LightOthers();
	bool AzureOthers();
	bool NovapilotOthers();
	bool AnyOthers();
	bool ImmediateOthers();

	bool FastInputActive();
	bool BestMode();
	bool UsesInterpolation();
	bool FusionActive();

	// nova client adaptive jitter / latency samples
	void PushLatencySample(int LatencyMs);
	float AdaptiveJitterTicks();
	int SnowHookTicks();
}

#endif
