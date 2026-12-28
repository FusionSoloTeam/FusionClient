/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */

#include "camera.h"

#include "controls.h"

#include <base/log.h>
#include <base/vmath.h>

#include <engine/shared/config.h>

#include <game/client/gameclient.h>
#include <game/collision.h>
#include <game/localization.h>
#include <game/mapitems.h>

#include <limits>

CCamera::CCamera()
{
	m_CamType = CAMTYPE_UNDEFINED;
	m_ZoomSet = false;
	m_Zoom = 1.0f;
	m_Zooming = false;
	m_RenderZoom = 1.0f;
	m_DynamicZoomCurrent = 1.0f;
	m_DriftOffset = vec2(0.0f, 0.0f);
	m_DriftOffsetCurrent = vec2(0.0f, 0.0f);
	m_ForceFreeview = false;
	m_GotoSwitchOffset = 0;
	m_GotoTeleOffset = 0;
	m_GotoSwitchLastPos = ivec2(-1, -1);
	m_GotoTeleLastPos = ivec2(-1, -1);

	std::fill(std::begin(m_aLastPos), std::end(m_aLastPos), vec2(0.0f, 0.0f));
	m_PrevCenter = vec2(0, 0);
	m_Center = vec2(0, 0);
	m_DeadzoneAnchor = vec2(0, 0);

	m_PrevSpecId = -1;
	m_WasSpectating = false;

	m_CameraSmoothing = false;

	m_LastTargetPos = vec2(0, 0);
	m_DyncamTargetCameraOffset = vec2(0, 0);
	std::fill(std::begin(m_aDyncamCurrentCameraOffset), std::end(m_aDyncamCurrentCameraOffset), vec2(0.0f, 0.0f));
	m_DyncamSmoothingSpeedBias = 0.5f;

	m_AutoSpecCamera = true;
	m_AutoSpecCameraZooming = false;
	m_CanUseCameraInfo = false;
	m_UsingAutoSpecCamera = false;

	m_aAutoSpecCameraTooltip[0] = '\0';
}

float CCamera::CameraSmoothingProgress(float CurrentTime) const
{
	float Progress = (CurrentTime - m_CameraSmoothingStart) / (m_CameraSmoothingEnd - m_CameraSmoothingStart);
	return 1.0 - std::pow(2.0, -10.0 * Progress);
}

float CCamera::ZoomProgress(float CurrentTime) const
{
	return (CurrentTime - m_ZoomSmoothingStart) / (m_ZoomSmoothingEnd - m_ZoomSmoothingStart);
}

void CCamera::ScaleZoom(float Factor)
{
	float CurrentTarget = m_Zooming ? m_ZoomSmoothingTarget : m_Zoom;
	ChangeZoom(CurrentTarget * Factor, GameClient()->m_Snap.m_SpecInfo.m_Active && GameClient()->m_MultiViewActivated ? g_Config.m_ClMultiViewZoomSmoothness : g_Config.m_ClSmoothZoomTime, true);

	m_AutoSpecCamera = false;
	m_UsingAutoSpecCamera = false;
	m_AutoSpecCameraZooming = false;
	m_UserZoomActive = true;
}

float CCamera::MaxZoomLevel()
{
	return (g_Config.m_ClLimitMaxZoomLevel) ? ((Graphics()->IsTileBufferingEnabled() ? 240 : 30)) : std::numeric_limits<float>::max();
}

float CCamera::MinZoomLevel()
{
	return 0.01f;
}

void CCamera::ChangeZoom(float Target, int Smoothness, bool IsUser)
{
	if(Target > MaxZoomLevel() || Target < MinZoomLevel())
	{
		return;
	}

	float Now = Client()->LocalTime();
	float Current = m_Zoom;
	float Derivative = 0.0f;
	if(m_Zooming)
	{
		float Progress = ZoomProgress(Now);
		Current = m_ZoomSmoothing.Evaluate(Progress);
		Derivative = m_ZoomSmoothing.Derivative(Progress);
	}

	m_ZoomSmoothingTarget = Target;
	m_ZoomSmoothing = CCubicBezier::With(Current, Derivative, 0, m_ZoomSmoothingTarget);
	m_ZoomSmoothingStart = Now;
	m_ZoomSmoothingEnd = Now + (float)Smoothness / 1000;

	if(IsUser)
		m_UserZoomTarget = Target;

	m_Zooming = true;
}

void CCamera::ResetAutoSpecCamera()
{
	m_AutoSpecCamera = true;
}

void CCamera::UpdateCamera()
{
	UpdateTClientCameras();

	// use hardcoded smooth camera for spectating unless player explicitly turn it off
	bool CanUseCameraInfo = !GameClient()->m_MultiViewActivated;
	if(Client()->State() == IClient::STATE_DEMOPLAYBACK)
	{
		// only follow mode have the correct camera info
		CanUseCameraInfo = CanUseCameraInfo && GameClient()->m_DemoSpecId == SPEC_FOLLOW;
	}
	else
	{
		CanUseCameraInfo = CanUseCameraInfo && GameClient()->m_Snap.m_SpecInfo.m_Active &&
				   GameClient()->m_Snap.m_SpecInfo.m_SpectatorId >= 0 &&
				   GameClient()->m_Snap.m_SpecInfo.m_SpectatorId != GameClient()->m_aLocalIds[0] &&
				   (!GameClient()->Client()->DummyConnected() || GameClient()->m_Snap.m_SpecInfo.m_SpectatorId != GameClient()->m_aLocalIds[1]);
	}

	bool UsingAutoSpecCamera = m_AutoSpecCamera && CanUseAutoSpecCamera();
	float CurrentZoom = m_Zooming ? m_ZoomSmoothingTarget : m_Zoom;
	bool ZoomChanged = false;
	if(CanUseCameraInfo && UsingAutoSpecCamera && CurrentZoom != GameClient()->m_Snap.m_SpecInfo.m_Zoom)
	{
		// start spectating player / turn on auto spec camera
		bool ChangeTarget = m_PrevSpecId != GameClient()->m_Snap.m_SpecInfo.m_SpectatorId;
		float SmoothTime = ChangeTarget ? g_Config.m_ClSmoothSpectatingTime : 250;
		ChangeZoom(GameClient()->m_Snap.m_SpecInfo.m_Zoom, SmoothTime, false);

		// it is auto spec camera zooming if only the zoom is changed during activation, not at the start of the activation
		m_AutoSpecCameraZooming = !ChangeTarget && CanUseCameraInfo && m_UsingAutoSpecCamera;

		ZoomChanged = true;
	}
	else if((CanUseCameraInfo && !UsingAutoSpecCamera) && CurrentZoom != m_UserZoomTarget)
	{
		// turning off auto spec camera
		ChangeZoom(m_UserZoomTarget, g_Config.m_ClSmoothZoomTime, false);
		m_AutoSpecCameraZooming = false;

		ZoomChanged = true;
	}
	else if(!CanUseCameraInfo && CurrentZoom != m_UserZoomTarget)
	{
		// stop spectating player
		if(!GameClient()->m_MultiViewActivated)
			ChangeZoom(m_UserZoomTarget, g_Config.m_ClSmoothZoomTime, false);
		m_AutoSpecCameraZooming = false;

		ZoomChanged = true;
	}

	// snap zoom when going in and out of spectating
	if(ZoomChanged && m_WasSpectating != GameClient()->m_Snap.m_SpecInfo.m_Active)
	{
		m_Zoom = m_ZoomSmoothingTarget;
		m_Zooming = false;
	}

	if(m_Zooming)
	{
		float Time = Client()->LocalTime();
		if(Time >= m_ZoomSmoothingEnd)
		{
			m_Zoom = m_ZoomSmoothingTarget;
			m_Zooming = false;
			m_AutoSpecCameraZooming = false;
		}
		else
		{
			const float OldLevel = m_Zoom;
			m_Zoom = m_ZoomSmoothing.Evaluate(ZoomProgress(Time));
			if((OldLevel < m_ZoomSmoothingTarget && m_Zoom > m_ZoomSmoothingTarget) || (OldLevel > m_ZoomSmoothingTarget && m_Zoom < m_ZoomSmoothingTarget))
			{
				m_Zoom = m_ZoomSmoothingTarget;
				m_Zooming = false;
				m_AutoSpecCameraZooming = false;
			}
		}
		m_Zoom = std::clamp(m_Zoom, MinZoomLevel(), MaxZoomLevel());
	}

	if(!ZoomAllowed())
	{
		m_ZoomSet = false;
		m_Zoom = 1.0f;
		m_Zooming = false;
		m_AutoSpecCameraZooming = false;
	}
	else if(!m_ZoomSet && g_Config.m_ClDefaultZoom != 10)
	{
		m_ZoomSet = true;
		OnReset();
	}

	if(GameClient()->m_Snap.m_SpecInfo.m_Active && !GameClient()->m_Snap.m_SpecInfo.m_UsePosition)
	{
		m_aDyncamCurrentCameraOffset[g_Config.m_ClDummy] = vec2(0, 0);
		m_CanUseCameraInfo = CanUseCameraInfo;
		m_UsingAutoSpecCamera = UsingAutoSpecCamera;
		return;
	}

	vec2 TargetPos = CanUseCameraInfo ? GameClient()->m_CursorInfo.Target() : GameClient()->m_Controls.m_aMousePos[g_Config.m_ClDummy];
	int Smoothness = CanUseCameraInfo ? 50 : g_Config.m_ClDyncamSmoothness;
	int Stabilizing = CanUseCameraInfo ? 50 : g_Config.m_ClDyncamStabilizing;
	bool IsDyncam = CanUseCameraInfo ? true : g_Config.m_ClDyncam;

	float DeltaTime = Client()->RenderFrameTime();

	if(Smoothness > 0)
	{
		float CameraSpeed = (1.0f - (Smoothness / 100.0f)) * 9.5f + 0.5f;
		float CameraStabilizingFactor = 1 + Stabilizing / 100.0f;

		m_DyncamSmoothingSpeedBias += CameraSpeed * DeltaTime;
		if(IsDyncam)
		{
			m_DyncamSmoothingSpeedBias -= length(TargetPos - m_LastTargetPos) * std::log10(CameraStabilizingFactor) * 0.02f;
			m_DyncamSmoothingSpeedBias = std::clamp(m_DyncamSmoothingSpeedBias, 0.5f, CameraSpeed);
		}
		else
		{
			m_DyncamSmoothingSpeedBias = std::max(5.0f, CameraSpeed); // make sure toggle back is fast
		}
	}

	m_DyncamTargetCameraOffset = vec2(0, 0);
	float l = length(TargetPos);
	if(l > 0.0001f) // make sure that this isn't 0
	{
		float CurrentDeadzone = Deadzone();
		float CurrentFollowFactor = FollowFactor();

		// use provided camera setting from server
		if(CanUseCameraInfo)
		{
			CurrentDeadzone = GameClient()->m_Snap.m_SpecInfo.m_Deadzone;
			CurrentFollowFactor = GameClient()->m_Snap.m_SpecInfo.m_FollowFactor;

			if(!UsingAutoSpecCamera)
			{
				// turn off dyncam if user zooms when spectating
				CurrentDeadzone = 0;
				CurrentFollowFactor = 0;
			}
		}

		float OffsetAmount = std::max(l - CurrentDeadzone, 0.0f) * (CurrentFollowFactor / 100.0f);

		if(CanUseCameraInfo)
		{
			OffsetAmount = std::min(OffsetAmount, 350.0f * m_Zoom);
		}

		m_DyncamTargetCameraOffset = normalize_pre_length(TargetPos, l) * OffsetAmount;
	}

	m_LastTargetPos = TargetPos;
	vec2 CurrentCameraOffset = m_aDyncamCurrentCameraOffset[g_Config.m_ClDummy];
	float SpeedBias = m_CameraSmoothing ? 50.0f : m_DyncamSmoothingSpeedBias;
	if(Smoothness > 0)
		CurrentCameraOffset += (m_DyncamTargetCameraOffset - CurrentCameraOffset) * std::min(DeltaTime * SpeedBias, 1.0f);
	else
		CurrentCameraOffset = m_DyncamTargetCameraOffset;

	// directly put the camera in place when switching in and out of freeview or spectate mode
	if(m_CanUseCameraInfo != CanUseCameraInfo)
	{
		CurrentCameraOffset = m_DyncamTargetCameraOffset;
	}

	m_aDyncamCurrentCameraOffset[g_Config.m_ClDummy] = CurrentCameraOffset;
	m_CanUseCameraInfo = CanUseCameraInfo;
	m_UsingAutoSpecCamera = UsingAutoSpecCamera;
}

static float TClientCameraSmoothSpeed(int Smoothness)
{
	return (1.0f - Smoothness / 100.0f) * 9.5f + 0.5f;
}

void CCamera::UpdateTClientCameras()
{
	m_RenderZoom = m_Zoom;

	const bool CameraAllowed = GameClient()->IsCameraAllowedServer();
	const bool Dynamic = g_Config.m_FcDynamicCamera != 0 && CameraAllowed;
	const bool Drift = g_Config.m_FcDriftCamera != 0 && CameraAllowed;
	const bool Tilt = g_Config.m_FcCameraTilt != 0 && CameraAllowed;
	const bool AnyEnabled = Dynamic || Drift || Tilt;
	const bool InGame = Client()->State() == IClient::STATE_ONLINE || Client()->State() == IClient::STATE_DEMOPLAYBACK;

	if(!AnyEnabled || !InGame)
	{
		m_DriftOffset = vec2(0.0f, 0.0f);
		m_TiltAngleCurrent = 0.0f;
		m_TiltAngle = 0.0f;
		return;
	}

	const bool Spectating = GameClient()->m_Snap.m_SpecInfo.m_Active;
	const int ClientId = Spectating ? GameClient()->m_Snap.m_SpecInfo.m_SpectatorId : GameClient()->m_aLocalIds[g_Config.m_ClDummy];
	if(ClientId < 0 || ClientId >= MAX_CLIENTS || !GameClient()->m_Snap.m_aCharacters[ClientId].m_Active)
	{
		const int Smooth = Drift ? g_Config.m_FcDriftCameraSmooth : g_Config.m_FcDynamicCameraSmooth;
		const float FrameTime = std::clamp(Client()->RenderFrameTime(), 0.0f, 0.1f);
		m_DriftOffsetCurrent += -m_DriftOffsetCurrent * minimum(FrameTime * TClientCameraSmoothSpeed(Smooth), 1.0f);
		m_DriftOffset = m_DriftOffsetCurrent;
		const int TiltSmooth = g_Config.m_FcCameraTiltSmooth;
		if(TiltSmooth <= 0)
			m_TiltAngleCurrent = 0.0f;
		else
			m_TiltAngleCurrent += -m_TiltAngleCurrent * minimum(FrameTime * TClientCameraSmoothSpeed(TiltSmooth), 1.0f);
		m_TiltAngle = m_TiltAngleCurrent * (pi / 180.0f);
		return;
	}

	m_DriftOffset = vec2(0.0f, 0.0f);

	const bool Other = Spectating && ClientId != GameClient()->m_aLocalIds[0] && (!Client()->DummyConnected() || ClientId != GameClient()->m_aLocalIds[1]);

	const CNetObj_Character *pPrev = &GameClient()->m_Snap.m_aCharacters[ClientId].m_Prev;
	const CNetObj_Character *pCur = &GameClient()->m_Snap.m_aCharacters[ClientId].m_Cur;
	const float Intra = Client()->IntraGameTick(g_Config.m_ClDummy);
	const vec2 Vel = mix(vec2(pPrev->m_VelX, pPrev->m_VelY), vec2(pCur->m_VelX, pCur->m_VelY), Intra) / 256.0f * Client()->GameTickSpeed();
	const float Speed = length(Vel);
	if(!std::isfinite(Speed))
		return;
	const bool Frozen = GameClient()->m_aClients[ClientId].m_Predicted.m_FreezeEnd != 0 || GameClient()->m_aClients[ClientId].m_Predicted.m_LiveFrozen != 0;
	const bool Hooked = pCur->m_HookState != 0;
	const float DeltaTime = Client()->RenderFrameTime();

	if(Dynamic && (!Frozen || g_Config.m_FcDynamicCameraFreeze) && (!Hooked || g_Config.m_FcDynamicCameraHook) && (!Other || g_Config.m_FcDynamicCameraOthers))
	{
		const float MinSpeed = (float)g_Config.m_FcDynamicCameraSpeedMin;
		const float MaxSpeed = maximum((float)g_Config.m_FcDynamicCameraSpeedMax, MinSpeed + 1.0f);
		float T = std::clamp((Speed - MinSpeed) / (MaxSpeed - MinSpeed), 0.0f, 1.0f);
		if(g_Config.m_FcDynamicCameraCurve == 1)
			T = T * T * (3.0f - 2.0f * T);
		else if(g_Config.m_FcDynamicCameraCurve == 2)
			T = T * T * T;
		const float Amount = T * g_Config.m_FcDynamicCameraStrength / 100.0f;
		const float Target = g_Config.m_FcDynamicCameraMode == 0 ? 1.0f + Amount : std::clamp(1.0f - Amount, 0.4f, 1.0f);
		const int Smooth = g_Config.m_FcDynamicCameraSmooth;
		if(Smooth <= 0)
			m_DynamicZoomCurrent = Target;
		else
			m_DynamicZoomCurrent += (Target - m_DynamicZoomCurrent) * minimum(DeltaTime * TClientCameraSmoothSpeed(Smooth), 1.0f);
		m_DynamicZoomCurrent = std::clamp(m_DynamicZoomCurrent, 0.1f, 4.0f);
		m_RenderZoom = std::clamp(m_Zoom * m_DynamicZoomCurrent, MinZoomLevel(), MaxZoomLevel());
		if(g_Config.m_FcDynamicCameraLimit > 0 && g_Config.m_FcDynamicCameraMode == 0)
			m_RenderZoom = minimum(m_RenderZoom, m_Zoom * (1.0f + g_Config.m_FcDynamicCameraLimit / 100.0f));
	}

	vec2 DriftTarget(0.0f, 0.0f);
	if(Drift && Speed > 1.0f && (!Frozen || g_Config.m_FcDriftCameraFreeze) && (!Hooked || g_Config.m_FcDriftCameraHook) && (!Other || g_Config.m_FcDriftCameraOthers))
	{
		vec2 Dir = Vel / Speed;
		if(g_Config.m_FcDriftCameraAxis == 1)
			Dir = vec2(Dir.x < 0.0f ? -1.0f : 1.0f, 0.0f);
		else if(g_Config.m_FcDriftCameraAxis == 2)
			Dir = vec2(0.0f, Dir.y < 0.0f ? -1.0f : 1.0f);
		if(g_Config.m_FcDriftCameraMode == 1)
			Dir = -Dir;
		const float RefSpeed = maximum((float)g_Config.m_FcDriftCameraSpeedRef, 1.0f);
		const float T = std::clamp(Speed / RefSpeed, 0.0f, 1.0f);
		DriftTarget = Dir * (T * (float)g_Config.m_FcDriftCameraMaxOffset * g_Config.m_FcDriftCameraStrength / 100.0f);
	}
	const int DriftSmooth = g_Config.m_FcDriftCameraSmooth;
	if(DriftSmooth <= 0)
		m_DriftOffsetCurrent = DriftTarget;
	else
		m_DriftOffsetCurrent += (DriftTarget - m_DriftOffsetCurrent) * minimum(DeltaTime * TClientCameraSmoothSpeed(DriftSmooth), 1.0f);
	m_DriftOffset = m_DriftOffsetCurrent;

	float TiltTarget = 0.0f;
	if(Tilt && Speed > 1.0f && (!Frozen || g_Config.m_FcCameraTiltFreeze) && (!Hooked || g_Config.m_FcCameraTiltHook) && (!Other || g_Config.m_FcCameraTiltOthers))
	{
		const float MaxAngle = g_Config.m_FcCameraTiltMaxAngle / 10.0f;
		const float RefSpeed = maximum((float)g_Config.m_FcCameraTiltSpeedRef, 1.0f);
		float T = std::clamp(Speed / RefSpeed, 0.0f, 1.0f);
		if(g_Config.m_FcCameraTiltCurve == 1)
			T = T * T * (3.0f - 2.0f * T);
		else if(g_Config.m_FcCameraTiltCurve == 2)
			T = T * T * T;
		float Axis;
		if(g_Config.m_FcCameraTiltMode == 1)
			Axis = Vel.x >= 0.0f ? 1.0f : -1.0f;
		else if(g_Config.m_FcCameraTiltMode == 2)
			Axis = Vel.x >= 0.0f ? -1.0f : 1.0f;
		else
			Axis = std::clamp(Vel.x / RefSpeed, -1.0f, 1.0f);
		TiltTarget = Axis * T * MaxAngle * g_Config.m_FcCameraTiltStrength / 100.0f;
	}
	const int TiltSmooth = g_Config.m_FcCameraTiltSmooth;
	if(TiltSmooth <= 0)
		m_TiltAngleCurrent = TiltTarget;
	else
		m_TiltAngleCurrent += (TiltTarget - m_TiltAngleCurrent) * minimum(DeltaTime * TClientCameraSmoothSpeed(TiltSmooth), 1.0f);
	m_TiltAngle = m_TiltAngleCurrent * (pi / 180.0f);

	if(g_Config.m_FcCameraTiltFit && Tilt)
	{
		const float AbsAngle = absolute(m_TiltAngle);
		if(AbsAngle > 0.0001f)
		{
			const float Aspect = maximum(Graphics()->WorldAspect(), 0.01f);
			const float Cover = cosf(AbsAngle) + sinf(AbsAngle) * maximum(Aspect, 1.0f / Aspect);
			m_RenderZoom = std::clamp(m_RenderZoom / Cover, MinZoomLevel(), MaxZoomLevel());
		}
	}
}

static constexpr float SMOOTH_CAM_SPEED_SCALE = 1.75f;

void CCamera::UpdateSmoothCamera()
{
	if(!GameClient()->IsCameraAllowedServer())
	{
		m_SmoothCamActive = false;
		return;
	}

	const vec2 Desired = m_Center;
	const bool SpecActive = GameClient()->m_Snap.m_SpecInfo.m_Active;
	const bool LeftSpec = m_WasSpectating && !SpecActive;
	const bool RecentlyDied = Client()->LocalTime() - GameClient()->m_LocalDeathTime < 2.0f;
	const float Dist = distance(Desired, m_PrevCenter);

	if(!m_SmoothCamActive)
	{
		float Speed = 0.0f;
		if(LeftSpec && g_Config.m_FcSmoothCameraSpec)
			Speed = 5.0f;
		else if(!SpecActive && m_CamType == CAMTYPE_PLAYER && Client()->State() == IClient::STATE_ONLINE && Dist > 240.0f)
		{
			if(RecentlyDied && g_Config.m_FcSmoothRespawnCamera)
				Speed = 4.5f;
			else if(!RecentlyDied && g_Config.m_FcSmoothCameraTeleport)
				Speed = 8.0f;
		}

		if(Speed <= 0.0f)
			return;

		Speed *= SMOOTH_CAM_SPEED_SCALE;

		m_SmoothCamActive = true;
		m_SmoothCamTime = 0.0f;
		m_SmoothCamSpeed = Speed;
		m_SmoothCamStart = m_PrevCenter;
		m_SmoothCamDuration = std::clamp(10.0f / Speed, 0.6f, 3.0f);
	}

	const float Dt = std::clamp(Client()->RenderFrameTime(), 0.0f, 0.1f);
	m_SmoothCamTime += Dt;

	const float Progress = m_SmoothCamDuration > 0.0f ? std::clamp(m_SmoothCamTime / m_SmoothCamDuration, 0.0f, 1.0f) : 1.0f;
	const float Eased = Progress * Progress * (3.0f - 2.0f * Progress);
	m_Center = mix(m_SmoothCamStart, Desired, Eased);

	if(Progress >= 1.0f)
		m_SmoothCamActive = false;
}

void CCamera::OnRender()
{
	if(m_CameraSmoothing)
	{
		if(!GameClient()->m_Snap.m_SpecInfo.m_Active)
		{
			m_Center = m_CameraSmoothingTarget;
			m_CameraSmoothing = false;
		}
		else
		{
			float Time = Client()->LocalTime();
			if(Time >= m_CameraSmoothingEnd)
			{
				m_Center = m_CameraSmoothingTarget;
				m_CameraSmoothing = false;
			}
			else
			{
				m_CameraSmoothingCenter = vec2(m_CameraSmoothingBezierX.Evaluate(CameraSmoothingProgress(Time)), m_CameraSmoothingBezierY.Evaluate(CameraSmoothingProgress(Time)));
				if(distance(m_CameraSmoothingCenter, m_CameraSmoothingTarget) <= 0.1f)
				{
					m_Center = m_CameraSmoothingTarget;
					m_CameraSmoothing = false;
				}
			}
		}
	}

	// update camera center
	if(GameClient()->m_Snap.m_SpecInfo.m_Active && !GameClient()->m_Snap.m_SpecInfo.m_UsePosition)
	{
		if(m_CamType != CAMTYPE_SPEC)
		{
			m_aLastPos[g_Config.m_ClDummy] = GameClient()->m_Controls.m_aMousePos[g_Config.m_ClDummy];
			GameClient()->m_Controls.m_aMousePos[g_Config.m_ClDummy] = m_PrevCenter;
			GameClient()->m_Controls.m_aMouseInputType[g_Config.m_ClDummy] = CControls::EMouseInputType::AUTOMATED;
			GameClient()->m_Controls.ClampMousePos();
			m_CamType = CAMTYPE_SPEC;
		}

		const vec2 RawCenter = GameClient()->m_Controls.m_aMousePos[g_Config.m_ClDummy];
		if(g_Config.m_FcCinematicCamEnable && g_Config.m_FcCinematicCam > 0)
		{
			const float Dt = std::clamp(Client()->RenderFrameTime(), 0.0f, 0.033f);
			const float Omega = mix(10.0f, 2.0f, g_Config.m_FcCinematicCam / 100.0f);
			if(!m_CinematicActive)
			{
				m_CinematicPos = RawCenter;
				m_CinematicVel = vec2(0.0f, 0.0f);
				m_CinematicActive = true;
			}
			const vec2 Displacement = m_CinematicPos - RawCenter;
			const vec2 Accel = Displacement * (-(Omega * Omega)) + m_CinematicVel * (-2.0f * Omega);
			m_CinematicVel += Accel * Dt;
			m_CinematicPos += m_CinematicVel * Dt;
			m_Center = m_CinematicPos;
		}
		else
		{
			m_CinematicActive = false;
			m_Center = RawCenter;
		}
	}
	else
	{
		m_CinematicActive = false;
		if(m_CamType != CAMTYPE_PLAYER)
		{
			GameClient()->m_Controls.m_aMousePos[g_Config.m_ClDummy] = m_aLastPos[g_Config.m_ClDummy];
			GameClient()->m_Controls.m_aMouseInputType[g_Config.m_ClDummy] = CControls::EMouseInputType::AUTOMATED;
			GameClient()->m_Controls.ClampMousePos();
			m_CamType = CAMTYPE_PLAYER;
		}

		if(GameClient()->m_Snap.m_SpecInfo.m_Active)
		{
			m_Center = GameClient()->m_Snap.m_SpecInfo.m_Position + m_aDyncamCurrentCameraOffset[g_Config.m_ClDummy];
		}
		else
		{
			const float Deadzone = GameClient()->IsCameraAllowedServer() ? (float)g_Config.m_FcCameraDeadzone : 0.0f;
			float TeeSpeed = -1.0f;
			if(Deadzone > 0.0f && g_Config.m_FcCameraDeadzoneSpeed > 0)
			{
				const int ClientId = GameClient()->m_aLocalIds[g_Config.m_ClDummy];
				if(ClientId >= 0 && ClientId < MAX_CLIENTS && GameClient()->m_Snap.m_aCharacters[ClientId].m_Active)
				{
					const CNetObj_Character *pPrev = &GameClient()->m_Snap.m_aCharacters[ClientId].m_Prev;
					const CNetObj_Character *pCur = &GameClient()->m_Snap.m_aCharacters[ClientId].m_Cur;
					const float Intra = Client()->IntraGameTick(g_Config.m_ClDummy);
					const vec2 Vel = mix(vec2(pPrev->m_VelX, pPrev->m_VelY), vec2(pCur->m_VelX, pCur->m_VelY), Intra) / 256.0f * Client()->GameTickSpeed();
					TeeSpeed = length(Vel);
				}
			}

			const vec2 CharPos = GameClient()->m_LocalCharacterPos;
			const vec2 Offset = CharPos - m_DeadzoneAnchor;
			const float Dist = length(Offset);
			const bool Bypass = TeeSpeed >= 0.0f && TeeSpeed >= (float)g_Config.m_FcCameraDeadzoneSpeed;
			if(Deadzone <= 0.0f || Dist > Deadzone * 4.0f)
			{
				m_DeadzoneAnchor = CharPos;
			}
			else if(Bypass)
			{
				m_DeadzoneAnchor += Offset * std::min(Client()->RenderFrameTime() * 25.0f, 1.0f);
			}
			else if(Dist > Deadzone)
			{
				m_DeadzoneAnchor = CharPos - normalize_pre_length(Offset, Dist) * Deadzone;
			}

			m_Center = m_DeadzoneAnchor + m_aDyncamCurrentCameraOffset[g_Config.m_ClDummy];
		}
	}

	if(m_ForceFreeview && m_CamType == CAMTYPE_SPEC)
	{
		GameClient()->m_Controls.m_aMouseInputType[g_Config.m_ClDummy] = CControls::EMouseInputType::AUTOMATED;
		m_Center = GameClient()->m_Controls.m_aMousePos[g_Config.m_ClDummy] = m_ForceFreeviewPos;
		m_ForceFreeview = false;
	}
	else
	{
		m_ForceFreeviewPos = m_Center;
	}

	const int SpecId = GameClient()->m_Snap.m_SpecInfo.m_SpectatorId;

	// start smoothing from the current position when the target changes
	if(m_CameraSmoothing && SpecId != m_PrevSpecId)
		m_CameraSmoothing = false;

	if(GameClient()->m_Snap.m_SpecInfo.m_Active &&
		(SpecId != m_PrevSpecId ||
			(m_CameraSmoothing && m_CameraSmoothingTarget != m_Center)) && // the target is moving during camera smoothing
		!(!m_WasSpectating && m_Center != m_PrevCenter) && // dont smooth when starting to spectate
		m_CamType != CAMTYPE_SPEC &&
		!GameClient()->m_MultiViewActivated)
	{
		float Now = Client()->LocalTime();
		if(!m_CameraSmoothing)
			m_CenterBeforeSmoothing = m_PrevCenter;

		vec2 Derivative = {0.f, 0.f};
		if(m_CameraSmoothing)
		{
			float Progress = CameraSmoothingProgress(Now);
			Derivative.x = m_CameraSmoothingBezierX.Derivative(Progress);
			Derivative.y = m_CameraSmoothingBezierY.Derivative(Progress);
		}

		m_CameraSmoothingTarget = m_Center;
		m_CameraSmoothingBezierX = CCubicBezier::With(m_CenterBeforeSmoothing.x, Derivative.x, 0, m_CameraSmoothingTarget.x);
		m_CameraSmoothingBezierY = CCubicBezier::With(m_CenterBeforeSmoothing.y, Derivative.y, 0, m_CameraSmoothingTarget.y);

		if(!m_CameraSmoothing)
		{
			m_CameraSmoothingStart = Now;
			m_CameraSmoothingEnd = Now + (float)g_Config.m_ClSmoothSpectatingTime / 1000.0f;
		}

		if(!m_CameraSmoothing)
			m_CameraSmoothingCenter = m_PrevCenter;

		m_CameraSmoothing = true;
	}

	if(m_CameraSmoothing)
		m_Center = m_CameraSmoothingCenter;

	UpdateSmoothCamera();

	if(!GameClient()->m_Snap.m_SpecInfo.m_Active || SpecId != m_PrevSpecId)
		m_UserZoomActive = false;

	m_PrevCenter = m_Center;
	m_PrevSpecId = SpecId;

	// demo always count as spectating
	m_WasSpectating = GameClient()->m_Snap.m_SpecInfo.m_Active;

	GameClient()->m_WeaponVfx.ApplyCameraShake(m_Center);
	GameClient()->m_Lightning.ApplyCameraShake(m_Center);

	m_Center += m_DriftOffset;
}

void CCamera::OnConsoleInit()
{
	Console()->Register("zoom+", "?f[amount]", CFGFLAG_CLIENT, ConZoomPlus, this, "Zoom increase");
	Console()->Register("zoom-", "?f[amount]", CFGFLAG_CLIENT, ConZoomMinus, this, "Zoom decrease");
	Console()->Register("zoom", "?f", CFGFLAG_CLIENT, ConZoom, this, "Change zoom");
	Console()->Register("set_view", "i[x]i[y]", CFGFLAG_CLIENT, ConSetView, this, "Set camera position to x and y in the map");
	Console()->Register("set_view_relative", "i[x]i[y]", CFGFLAG_CLIENT, ConSetViewRelative, this, "Set camera position relative to current view in the map");
	Console()->Register("goto_switch", "i[number]?i[offset]", CFGFLAG_CLIENT, ConGotoSwitch, this, "View switch found (at offset) with given number");
	Console()->Register("goto_tele", "i[number]?i[offset]", CFGFLAG_CLIENT, ConGotoTele, this, "View tele found (at offset) with given number");
}

void CCamera::OnReset()
{
	m_CameraSmoothing = false;

	m_Zoom = CCamera::ZoomStepsToValue(g_Config.m_ClDefaultZoom - 10);
	m_Zooming = false;
	m_AutoSpecCameraZooming = false;
	m_UserZoomTarget = CCamera::ZoomStepsToValue(g_Config.m_ClDefaultZoom - 10);
	m_SmoothCamActive = false;
	m_UserZoomActive = false;
	m_CinematicActive = false;
}

void CCamera::ConZoomPlus(IConsole::IResult *pResult, void *pUserData)
{
	CCamera *pSelf = (CCamera *)pUserData;
	if(!pSelf->ZoomAllowed())
		return;

	float ZoomAmount = pResult->NumArguments() ? pResult->GetFloat(0) : 1.0f;

	pSelf->ScaleZoom(CCamera::ZoomStepsToValue(ZoomAmount));

	if(pSelf->GameClient()->m_MultiViewActivated)
		pSelf->GameClient()->m_MultiViewPersonalZoom += ZoomAmount;
}
void CCamera::ConZoomMinus(IConsole::IResult *pResult, void *pUserData)
{
	CCamera *pSelf = (CCamera *)pUserData;
	if(!pSelf->ZoomAllowed())
		return;

	float ZoomAmount = pResult->NumArguments() ? pResult->GetFloat(0) : 1.0f;
	ZoomAmount *= -1.0f;

	pSelf->ScaleZoom(CCamera::ZoomStepsToValue(ZoomAmount));

	if(pSelf->GameClient()->m_MultiViewActivated)
		pSelf->GameClient()->m_MultiViewPersonalZoom += ZoomAmount;
}
void CCamera::ConZoom(IConsole::IResult *pResult, void *pUserData)
{
	CCamera *pSelf = (CCamera *)pUserData;
	if(!pSelf->ZoomAllowed())
		return;

	bool IsReset = !pResult->NumArguments();

	float TargetLevel = !IsReset ? pResult->GetFloat(0) : g_Config.m_ClDefaultZoom;

	if(!pSelf->CanUseAutoSpecCamera() || !pSelf->m_CanUseCameraInfo)
		pSelf->ChangeZoom(CCamera::ZoomStepsToValue(TargetLevel - 10.0f), pSelf->GameClient()->m_Snap.m_SpecInfo.m_Active && pSelf->GameClient()->m_MultiViewActivated ? g_Config.m_ClMultiViewZoomSmoothness : g_Config.m_ClSmoothZoomTime, true);
	else
		pSelf->m_UserZoomTarget = CCamera::ZoomStepsToValue(TargetLevel - 10.0f);

	pSelf->m_AutoSpecCamera = IsReset;

	if(pSelf->GameClient()->m_MultiViewActivated && pSelf->GameClient()->m_Snap.m_SpecInfo.m_Active)
		pSelf->GameClient()->m_MultiViewPersonalZoom = TargetLevel - 10.0f;
}
void CCamera::ConSetView(IConsole::IResult *pResult, void *pUserData)
{
	CCamera *pSelf = (CCamera *)pUserData;
	// wait until free view camera type to update the position
	pSelf->SetView(ivec2(pResult->GetInteger(0), pResult->GetInteger(1)));
}
void CCamera::ConSetViewRelative(IConsole::IResult *pResult, void *pUserData)
{
	CCamera *pSelf = (CCamera *)pUserData;
	// wait until free view camera type to update the position
	pSelf->SetView(ivec2(pResult->GetInteger(0), pResult->GetInteger(1)), true);
}
void CCamera::ConGotoSwitch(IConsole::IResult *pResult, void *pUserData)
{
	CCamera *pSelf = (CCamera *)pUserData;
	pSelf->GotoSwitch(pResult->GetInteger(0), pResult->NumArguments() > 1 ? pResult->GetInteger(1) : -1);
}
void CCamera::ConGotoTele(IConsole::IResult *pResult, void *pUserData)
{
	CCamera *pSelf = (CCamera *)pUserData;
	pSelf->GotoTele(pResult->GetInteger(0), pResult->NumArguments() > 1 ? pResult->GetInteger(1) : -1);
}

void CCamera::SetView(ivec2 Pos, bool Relative)
{
	vec2 RealPos = vec2(Pos.x * 32.0, Pos.y * 32.0);
	vec2 UntestedViewPos = Relative ? m_ForceFreeviewPos + RealPos : RealPos;

	m_ForceFreeview = true;

	m_ForceFreeviewPos = vec2(
		std::clamp(UntestedViewPos.x, 200.0f, Collision()->GetWidth() * 32 - 200.0f),
		std::clamp(UntestedViewPos.y, 200.0f, Collision()->GetHeight() * 32 - 200.0f));
}

void CCamera::GotoSwitch(int Number, int Offset)
{
	if(Collision()->SwitchLayer() == nullptr)
		return;

	int Match = -1;
	ivec2 MatchPos = ivec2(-1, -1);

	auto FindTile = [this, &Match, &MatchPos, &Number, &Offset]() {
		for(int x = 0; x < Collision()->GetWidth(); x++)
		{
			for(int y = 0; y < Collision()->GetHeight(); y++)
			{
				int i = y * Collision()->GetWidth() + x;
				if(Number == Collision()->GetSwitchNumber(i))
				{
					Match++;
					if(Offset != -1)
					{
						if(Match == Offset)
						{
							MatchPos = ivec2(x, y);
							m_GotoSwitchOffset = Match;
							return;
						}
						continue;
					}
					MatchPos = ivec2(x, y);
					if(Match == m_GotoSwitchOffset)
						return;
				}
			}
		}
	};
	FindTile();

	if(MatchPos == ivec2(-1, -1))
		return;
	if(Match < m_GotoSwitchOffset)
		m_GotoSwitchOffset = -1;
	SetView(MatchPos);
	m_GotoSwitchOffset++;
}

void CCamera::GotoTele(int Number, int Offset)
{
	if(Collision()->TeleLayer() == nullptr)
		return;
	Number--;

	if(m_GotoTeleLastNumber != Number)
		m_GotoTeleLastPos = ivec2(-1, -1);

	ivec2 MatchPos = ivec2(-1, -1);
	const size_t NumTeles = Collision()->TeleAllSize(Number);
	if(!NumTeles)
	{
		log_error("camera", "No teleporter with number %d found.", Number + 1);
		return;
	}

	if(Offset != -1 || m_GotoTeleLastPos == ivec2(-1, -1))
	{
		if((size_t)Offset >= NumTeles || Offset < 0)
			Offset = 0;
		vec2 Tele = Collision()->TeleAllGet(Number, Offset);
		MatchPos = ivec2(Tele.x / 32, Tele.y / 32);
		m_GotoTeleOffset = Offset;
	}
	else
	{
		bool FullRound = false;
		do
		{
			vec2 Tele = Collision()->TeleAllGet(Number, m_GotoTeleOffset);
			MatchPos = ivec2(Tele.x / 32, Tele.y / 32);
			m_GotoTeleOffset++;
			if((size_t)m_GotoTeleOffset >= NumTeles)
			{
				m_GotoTeleOffset = 0;
				if(FullRound)
				{
					MatchPos = m_GotoTeleLastPos;
					break;
				}
				FullRound = true;
			}
		} while(distance(m_GotoTeleLastPos, MatchPos) < 10.0f);
	}

	if(MatchPos == ivec2(-1, -1))
		return;
	m_GotoTeleLastPos = MatchPos;
	m_GotoTeleLastNumber = Number;
	SetView(MatchPos);
}

void CCamera::SetZoom(float Target, int Smoothness, bool IsUser)
{
	ChangeZoom(Target, Smoothness, IsUser);
}

bool CCamera::ZoomAllowed() const
{
	return GameClient()->m_Snap.m_SpecInfo.m_Active ||
	       GameClient()->m_GameInfo.m_AllowZoom ||
	       Client()->State() == IClient::STATE_DEMOPLAYBACK;
}

int CCamera::Deadzone() const
{
	return g_Config.m_ClDyncam ? g_Config.m_ClDyncamDeadzone : g_Config.m_ClMouseDeadzone;
}

int CCamera::FollowFactor() const
{
	return g_Config.m_ClDyncam ? g_Config.m_ClDyncamFollowFactor : g_Config.m_ClMouseFollowfactor;
}

bool CCamera::CanUseAutoSpecCamera() const
{
	if(Client()->State() == IClient::STATE_DEMOPLAYBACK)
	{
		// only follow mode has the correct camera info
		return GameClient()->m_Snap.m_SpecInfo.m_HasCameraInfo && GameClient()->m_DemoSpecId == SPEC_FOLLOW;
	}

	return g_Config.m_ClSpecAutoSync && GameClient()->m_Snap.m_SpecInfo.m_HasCameraInfo &&
	       GameClient()->m_Snap.m_SpecInfo.m_SpectatorId != GameClient()->m_aLocalIds[0] &&
	       (!GameClient()->Client()->DummyConnected() || GameClient()->m_Snap.m_SpecInfo.m_SpectatorId != GameClient()->m_aLocalIds[1]);
}

void CCamera::ToggleAutoSpecCamera()
{
	if(!g_Config.m_ClSpecAutoSync)
	{
		g_Config.m_ClSpecAutoSync = 1;
		GameClient()->m_Camera.m_AutoSpecCamera = true;
	}
	else if(GameClient()->m_Camera.m_AutoSpecCamera && GameClient()->m_Camera.SpectatingPlayer() && GameClient()->m_Camera.CanUseAutoSpecCamera())
	{
		GameClient()->m_Camera.m_AutoSpecCamera = false;
	}
	else
	{
		g_Config.m_ClSpecAutoSync = 0;
	}
}

void CCamera::UpdateAutoSpecCameraTooltip()
{
	const char *pFeatureText = Localize("Auto-sync player camera");

	if(!g_Config.m_ClSpecAutoSync)
		str_format(m_aAutoSpecCameraTooltip, sizeof(m_aAutoSpecCameraTooltip), "%s: %s", pFeatureText, Localize("Disabled", "Auto camera"));
	else if(!SpectatingPlayer())
		str_format(m_aAutoSpecCameraTooltip, sizeof(m_aAutoSpecCameraTooltip), "%s: %s", pFeatureText, Localize("Enabled", "Auto camera"));
	else if(!CanUseAutoSpecCamera())
		str_format(m_aAutoSpecCameraTooltip, sizeof(m_aAutoSpecCameraTooltip), "%s: %s", pFeatureText, Localize("Unavailable for this player", "Auto camera"));
	else if(!m_AutoSpecCamera)
		str_format(m_aAutoSpecCameraTooltip, sizeof(m_aAutoSpecCameraTooltip), "%s: %s", pFeatureText, Localize("Inactive", "Auto camera"));
	else
		str_format(m_aAutoSpecCameraTooltip, sizeof(m_aAutoSpecCameraTooltip), "%s: %s", pFeatureText, Localize("Active", "Auto camera"));
}
