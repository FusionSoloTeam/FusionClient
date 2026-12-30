/* Copyright © 2026 BestProject Team */
#include "inputs.h"

#include <base/math.h>
#include <engine/shared/config.h>

#include <algorithm>
#include <array>
#include <cmath>

#include <base/time.h>

namespace
{
	float AscendSpeed = 0.0f;
	float AscendFactor = 0.0f;
	int64_t AscendLastTime = -1;

	constexpr int NUM_LATENCY_SAMPLES = 16;
	std::array<int, NUM_LATENCY_SAMPLES> s_aLatencySamples = {};
	int s_NumLatencySamples = 0;

	int InputMode()
	{
		if(g_Config.m_TcInputs >= TcInputs::INPUT_MODE_FAST && g_Config.m_TcInputs <= TcInputs::INPUT_MODE_NOVAPILOT)
			return g_Config.m_TcInputs;
		if(g_Config.m_TcInputs == TcInputs::INPUT_MODE_OFF && g_Config.m_TcFastInput)
			return TcInputs::INPUT_MODE_FAST;
		return TcInputs::INPUT_MODE_OFF;
	}
	float FastModeOffsetTicks()
	{
		if(g_Config.m_TcFastInputAmount <= 0)
			return 0.0f;
		return g_Config.m_TcFastInputAmount / 20.0f;
	}

	float FusionModeOffsetTicks()
	{
		if(g_Config.m_FcFusionAmount <= 0)
			return 0.0f;
		return g_Config.m_FcFusionAmount / 20.0f;
	}

	float BestModeOffsetTicks()
	{
		if(g_Config.m_TcBestInputAmount <= 0)
			return 0.0f;

		float Offset = g_Config.m_TcBestInputAmount / 100.0f;

		if(g_Config.m_TcBestInputSmoothing > 0)
			Offset *= 1.0f - (g_Config.m_TcBestInputSmoothing / 200.0f);

		if(g_Config.m_TcBestInputLatencyComp > 0)
			Offset *= 1.0f + (g_Config.m_TcBestInputLatencyComp / 100.0f);

		return Offset;
	}

	float SalatikModeOffsetTicks()
	{
		if(g_Config.m_TcSalatikInputAmount <= 0)
			return 0.0f;

		float Offset = g_Config.m_TcSalatikInputAmount / 100.0f;

		if(g_Config.m_TcSalatikInputSmoothing > 0)
			Offset *= 1.0f - (g_Config.m_TcSalatikInputSmoothing / 200.0f);

		if(g_Config.m_TcSalatikInputLatencyComp > 0)
			Offset *= 1.0f + (g_Config.m_TcSalatikInputLatencyComp / 100.0f);

		return Offset;
	}

	float SaikoModeOffsetTicks()
	{
		if(g_Config.m_TcSaikoInputAmount <= 0)
			return 0.0f;
		return g_Config.m_TcSaikoInputAmount / 100.0f;
	}

	float DeltaModeOffsetTicks()
	{
		if(g_Config.m_TcDeltaInputAmount <= 0)
			return 0.0f;
		return g_Config.m_TcDeltaInputAmount / 100.0f;
	}

	float FModeOffsetTicks()
	{
		if(g_Config.m_TcFInputAmount <= 0)
			return 0.0f;
		return g_Config.m_TcFInputAmount / 1000.0f;
	}

	float CloudModeOffsetTicks()
	{
		if(g_Config.m_TcCloudInputAmount <= 0)
			return 0.0f;
		return g_Config.m_TcCloudInputAmount / 100.0f;
	}

	float MeowModeOffsetTicks()
	{
		if(g_Config.m_TcMeowInputAmount <= 0)
			return 0.0f;
		return g_Config.m_TcMeowInputAmount / 100.0f;
	}

	float AncientModeOffsetTicks()
	{
		if(g_Config.m_TcAncientInputAmount <= 0)
			return 0.0f;
		return g_Config.m_TcAncientInputAmount / 20.0f;
	}

	float NextModeOffsetTicks()
	{
		if(g_Config.m_TcNextInputAmount <= 0)
			return 0.0f;
		return g_Config.m_TcNextInputAmount / 100.0f;
	}

	float SnowModeOffsetTicks()
	{
		if(g_Config.m_TcSnowInputAmount <= 0)
			return 0.0f;
		return g_Config.m_TcSnowInputAmount / 100.0f;
	}

	float NovaModeOffsetTicks()
	{
		if(g_Config.m_TcNovaInputAmount <= 0)
			return 0.0f;
		return g_Config.m_TcNovaInputAmount / 100.0f;
	}

	float JukkiModeOffsetTicks()
	{
		if(g_Config.m_TcJukkiInputAmount <= 0)
			return 0.0f;
		return g_Config.m_TcJukkiInputAmount / 1000.0f;
	}

	float LightModeOffsetTicks()
	{
		if(g_Config.m_TcLightInputAmount <= 0)
			return 0.0f;
		return g_Config.m_TcLightInputAmount / 100.0f;
	}

	float AzureModeOffsetTicks()
	{
		if(g_Config.m_TcAzureInputAmount <= 0)
			return 0.0f;
		return g_Config.m_TcAzureInputAmount / 100.0f;
	}

	float NovapilotModeOffsetTicks()
	{
		if(g_Config.m_FcNovapilotInputAmount <= 0)
			return 0.0f;
		return g_Config.m_FcNovapilotInputAmount / 100.0f;
	}

	float AscendModeOffsetTicks()
	{
		if(g_Config.m_FcAscendInputAmount <= 0)
		{
			AscendFactor = 0.0f;
			AscendLastTime = -1;
			return 0.0f;
		}

		const int64_t Now = time_get();
		float Dt = AscendLastTime < 0 ? 0.0f : (Now - AscendLastTime) / (float)time_freq();
		AscendLastTime = Now;
		Dt = std::clamp(Dt, 0.0f, 0.1f);

		const float SpeedRef = std::max((float)g_Config.m_FcAscendInputSpeed, 1.0f);
		const float SpeedT = std::clamp(AscendSpeed / SpeedRef, 0.0f, 1.0f);
		const float Target = mix(g_Config.m_FcAscendInputIdle / 100.0f, 1.0f, SpeedT);
		const float Rate = mix(30.0f, 2.0f, g_Config.m_FcAscendInputSmoothing / 100.0f);
		AscendFactor += (Target - AscendFactor) * (1.0f - std::exp(-Rate * Dt));

		return g_Config.m_FcAscendInputAmount / 100.0f * AscendFactor;
	}
}

void TcInputs::PushLatencySample(int LatencyMs)
{
	if(s_NumLatencySamples < NUM_LATENCY_SAMPLES)
	{
		s_aLatencySamples[s_NumLatencySamples++] = LatencyMs;
		return;
	}
	for(int i = 1; i < NUM_LATENCY_SAMPLES; i++)
		s_aLatencySamples[i - 1] = s_aLatencySamples[i];
	s_aLatencySamples[NUM_LATENCY_SAMPLES - 1] = LatencyMs;
}

float TcInputs::AdaptiveJitterTicks()
{
	const bool NovapilotJitter = InputMode() == INPUT_MODE_NOVAPILOT && g_Config.m_FcNovapilotJitter;
	if(!g_Config.m_TcJitterAdaptive && !NovapilotJitter)
		return 0.0f;
	if(s_NumLatencySamples <= 4)
		return 0.0f;

	float Mean = 0.0f;
	for(int i = 0; i < s_NumLatencySamples; i++)
		Mean += s_aLatencySamples[i];
	Mean /= s_NumLatencySamples;

	float Variance = 0.0f;
	for(int i = 0; i < s_NumLatencySamples; i++)
	{
		const float Diff = s_aLatencySamples[i] - Mean;
		Variance += Diff * Diff;
	}
	Variance /= s_NumLatencySamples;
	const float Std = std::sqrt(Variance);
	return std::clamp(Std * 0.05f, 0.0f, 0.35f);
}

int TcInputs::SnowHookTicks()
{
	if(InputMode() != INPUT_MODE_SNOW || g_Config.m_TcSnowInputAmount <= 0)
		return 0;
	if(g_Config.m_TcSnowInputHookAmountEnabled)
		return (g_Config.m_TcSnowInputHookAmount + 19) / 20;
	return (int)std::ceil(g_Config.m_TcSnowInputAmount / 100.0f);
}

float TcInputs::EffectiveOffsetTicks()
{
	float Offset = 0.0f;
	switch(InputMode())
	{
	case TcInputs::INPUT_MODE_FAST: Offset = FastModeOffsetTicks(); break;
	case TcInputs::INPUT_MODE_BEST: Offset = BestModeOffsetTicks(); break;
	case TcInputs::INPUT_MODE_SAIKO: Offset = SaikoModeOffsetTicks(); break;
	case TcInputs::INPUT_MODE_DELTA: Offset = DeltaModeOffsetTicks(); break;
	case TcInputs::INPUT_MODE_F: Offset = FModeOffsetTicks(); break;
	case TcInputs::INPUT_MODE_CLOUD: Offset = CloudModeOffsetTicks(); break;
	case TcInputs::INPUT_MODE_FUSION: Offset = FusionModeOffsetTicks(); break;
	case TcInputs::INPUT_MODE_ASCEND: Offset = AscendModeOffsetTicks(); break;
	case TcInputs::INPUT_MODE_MEOW: Offset = MeowModeOffsetTicks(); break;
	case TcInputs::INPUT_MODE_ANCIENT: Offset = AncientModeOffsetTicks(); break;
	case TcInputs::INPUT_MODE_NEXT: Offset = NextModeOffsetTicks(); break;
	case TcInputs::INPUT_MODE_SNOW: Offset = SnowModeOffsetTicks(); break;
	case TcInputs::INPUT_MODE_SALATIK: Offset = SalatikModeOffsetTicks(); break;
	case TcInputs::INPUT_MODE_NOVA: Offset = NovaModeOffsetTicks(); break;
	case TcInputs::INPUT_MODE_JUKKI: Offset = JukkiModeOffsetTicks(); break;
	case TcInputs::INPUT_MODE_LIGHT: Offset = LightModeOffsetTicks(); break;
	case TcInputs::INPUT_MODE_AZURE: Offset = AzureModeOffsetTicks(); break;
	case TcInputs::INPUT_MODE_NOVAPILOT: Offset = NovapilotModeOffsetTicks(); break;
	default: Offset = 0.0f; break;
	}
	if(Offset > 0.0f)
		Offset += AdaptiveJitterTicks();
	return Offset;
}

int TcInputs::PredictionTicks(float OffsetTicks)
{
	if(OffsetTicks <= 0.0f)
		return 0;
	if(InputMode() == TcInputs::INPUT_MODE_NEXT)
		return (int)std::ceil(OffsetTicks + 1.0f);
	return (int)std::ceil(OffsetTicks);
}

int TcInputs::PredictionTicksOthers(float OffsetTicks)
{
	const int Mode = InputMode();
	if(Mode == TcInputs::INPUT_MODE_NEXT)
		return OffsetTicks > 0.0f ? (int)std::ceil(OffsetTicks) : 0;
	if(Mode == TcInputs::INPUT_MODE_JUKKI)
		return OffsetTicks > 0.0f ? 1 : 0;
	if(Mode == TcInputs::INPUT_MODE_ANCIENT)
	{
		if(!AnyOthers())
			return 0;
		const int Amount = std::min(g_Config.m_TcAncientInputOthersAmount, g_Config.m_TcAncientInputAmount);
		const float Ticks = Amount / 20.0f;
		return Ticks > 0.0f ? (int)std::ceil(Ticks) : (int)std::ceil(OffsetTicks);
	}
	return PredictionTicks(OffsetTicks);
}

void TcInputs::ApplyOffset(float OffsetTicks, int &Tick, float &Intra)
{
	const int Mode = InputMode();
	if(Mode == TcInputs::INPUT_MODE_NOVA && g_Config.m_TcNovaInputPredictionSystem)
	{
		// bestclient/nova nonlinear intra-tick curve
		if(OffsetTicks > 0.0f && std::isfinite(Intra))
		{
			const float Combined = Intra + OffsetTicks;
			const int WholeTicks = (int)Combined;
			Tick += WholeTicks;
			Intra = Combined - WholeTicks;
		}
		if(std::isfinite(Intra))
		{
			const float T = std::clamp(Intra, 0.0f, 1.0f);
			Intra = std::clamp(T + 0.15f * std::sin(3.14159265358979323846f * T), 0.0f, 1.0f);
		}
		return;
	}
	if(OffsetTicks <= 0.0f)
		return;

	const int WholeTicks = (int)OffsetTicks;
	const float OffsetIntra = OffsetTicks - WholeTicks;

	const float CombinedIntra = Intra + OffsetIntra;
	const int CarryOverTicks = (int)CombinedIntra;

	Tick += WholeTicks + CarryOverTicks;
	Intra = CombinedIntra - CarryOverTicks;
}

bool TcInputs::UsesInterpolation()
{
	const int Mode = InputMode();
	return Mode == TcInputs::INPUT_MODE_BEST || Mode == TcInputs::INPUT_MODE_SALATIK ||
	       (Mode == TcInputs::INPUT_MODE_NOVAPILOT && g_Config.m_FcNovapilotInterpolation != 0);
}

float TcInputs::BestInterpolationAmount(float Fraction, float DeltaLength, bool Enable)
{
	if(!Enable)
		return Fraction;

	const float T = std::clamp(Fraction, 0.0f, 1.0f);
	const float T2 = T * T;
	const float CubicT = 3.0f * T2 - 2.0f * T2 * T;
	int Interp = 1;
	const int Mode = InputMode();
	if(Mode == TcInputs::INPUT_MODE_BEST)
		Interp = g_Config.m_TcBestInputInterpolation;
	else if(Mode == TcInputs::INPUT_MODE_SALATIK)
		Interp = g_Config.m_TcSalatikInputInterpolation;
	else if(Mode == TcInputs::INPUT_MODE_NOVAPILOT)
		Interp = g_Config.m_FcNovapilotCurved ? 3 : 2;
	switch(std::clamp(Interp, 1, 3))
	{
	case 2:
		return CubicT;
	case 3:
		return mix(T, CubicT, std::clamp(DeltaLength / 1000.0f, 0.0f, 1.0f));
	default:
		return T;
	}
}

vec2 TcInputs::BestInterpolate(vec2 PrevPos, vec2 CurPos, float Fraction, bool Enable)
{
	return mix(PrevPos, CurPos, BestInterpolationAmount(Fraction, length(CurPos - PrevPos), Enable));
}

float TcInputs::BestInterpolate(float PrevPos, float CurPos, float Fraction, bool Enable)
{
	return mix(PrevPos, CurPos, BestInterpolationAmount(Fraction, absolute(CurPos - PrevPos), Enable));
}

bool TcInputs::FastOthers()
{
	return InputMode() == TcInputs::INPUT_MODE_FAST && (g_Config.m_TcFastInputOthers != 0 || g_Config.m_TcFastInput != 0);
}

bool TcInputs::BestOthers()
{
	return InputMode() == TcInputs::INPUT_MODE_BEST && g_Config.m_TcBestInputOthers != 0;
}

bool TcInputs::SaikoOthers()
{
	return InputMode() == TcInputs::INPUT_MODE_SAIKO && g_Config.m_TcSaikoInputOthers != 0;
}

bool TcInputs::DeltaOthers()
{
	return InputMode() == TcInputs::INPUT_MODE_DELTA && g_Config.m_TcDeltaInputOthers != 0;
}

bool TcInputs::FOthers()
{
	return InputMode() == TcInputs::INPUT_MODE_F && g_Config.m_TcFInputOthers != 0;
}

bool TcInputs::CloudOthers()
{
	return InputMode() == TcInputs::INPUT_MODE_CLOUD && g_Config.m_TcCloudInputOthers != 0;
}

bool TcInputs::AscendOthers()
{
	return InputMode() == TcInputs::INPUT_MODE_ASCEND && g_Config.m_FcAscendInputOthers != 0;
}

bool TcInputs::MeowOthers()
{
	return InputMode() == TcInputs::INPUT_MODE_MEOW && g_Config.m_TcMeowInputOthers != 0;
}

bool TcInputs::AncientOthers()
{
	return InputMode() == TcInputs::INPUT_MODE_ANCIENT && g_Config.m_TcAncientInputOthers != 0;
}

bool TcInputs::NextOthers()
{
	return InputMode() == TcInputs::INPUT_MODE_NEXT && g_Config.m_TcNextInputOthers != 0;
}

bool TcInputs::SnowOthers()
{
	return InputMode() == TcInputs::INPUT_MODE_SNOW && g_Config.m_TcSnowInputOthers != 0;
}

bool TcInputs::SalatikOthers()
{
	return InputMode() == TcInputs::INPUT_MODE_SALATIK && g_Config.m_TcSalatikInputOthers != 0;
}

bool TcInputs::NovaOthers()
{
	return InputMode() == TcInputs::INPUT_MODE_NOVA && g_Config.m_TcNovaInputOthers != 0;
}

bool TcInputs::JukkiOthers()
{
	return InputMode() == TcInputs::INPUT_MODE_JUKKI && g_Config.m_TcJukkiInputOthers != 0;
}

bool TcInputs::LightOthers()
{
	return InputMode() == TcInputs::INPUT_MODE_LIGHT && g_Config.m_TcLightInputOthers != 0;
}

bool TcInputs::AzureOthers()
{
	return InputMode() == TcInputs::INPUT_MODE_AZURE && g_Config.m_TcAzureInputOthers != 0;
}

bool TcInputs::NovapilotOthers()
{
	return InputMode() == TcInputs::INPUT_MODE_NOVAPILOT && g_Config.m_FcNovapilotInputOthers != 0;
}

bool TcInputs::AnyOthers()
{
	return FastOthers() || BestOthers() || SaikoOthers() || DeltaOthers() || FOthers() || CloudOthers() || AscendOthers() ||
	       MeowOthers() || AncientOthers() || NextOthers() || SnowOthers() || SalatikOthers() || NovaOthers() || JukkiOthers() ||
	       LightOthers() || AzureOthers() || NovapilotOthers();
}

bool TcInputs::ImmediateOthers()
{
	return BestOthers() || SaikoOthers() || DeltaOthers() || SalatikOthers() || NovaOthers();
}

bool TcInputs::FastInputActive()
{
	return EffectiveOffsetTicks() > 0.0f;
}

bool TcInputs::BestMode()
{
	return InputMode() == TcInputs::INPUT_MODE_BEST;
}

bool TcInputs::FusionActive()
{
	return InputMode() == TcInputs::INPUT_MODE_FUSION && EffectiveOffsetTicks() > 0.0f;
}

void TcInputs::SetAscendSpeed(float Speed)
{
	AscendSpeed = std::max(Speed, 0.0f);
}
