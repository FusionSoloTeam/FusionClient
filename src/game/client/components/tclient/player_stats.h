#ifndef GAME_CLIENT_COMPONENTS_TCLIENT_PLAYER_STATS_H
#define GAME_CLIENT_COMPONENTS_TCLIENT_PLAYER_STATS_H

#include <engine/graphics.h>
#include <engine/shared/protocol.h>

#include <game/client/component.h>
#include <game/client/ui_rect.h>

// per-player activity table (freezes, hammer hits, saves, progress, deaths, double jumps, alive/frozen time, hook stats), tracked client-side from snapshots. rendered as a draggable hude module.
class CPlayerStats : public CComponent
{
public:
	enum EColumn
	{
		COLUMN_FROZEN = 0,
		COLUMN_HITS,
		COLUMN_SAVES,
		COLUMN_PROGRESS,
		COLUMN_DEATHS,
		COLUMN_ALEDS,
		COLUMN_JUMPS,
		COLUMN_TIME_ALIVE,
		COLUMN_TIME_FROZEN,
		COLUMN_HOOKS_LAUNCHED,
		COLUMN_PLAYER_HOOKS,
		NUM_COLUMNS,
	};

private:
	struct SPlayer
	{
		int m_FrozenCount = 0;
		int m_HammerHits = 0;
		int m_Saves = 0;
		int m_Aleds = 0;
		int m_Deaths = 0;
		int m_DoubleJumps = 0;
		int m_HooksLaunched = 0;
		int m_PlayerHooks = 0;
		int64_t m_AliveTicks = 0;
		int64_t m_FrozenTicks = 0;
		int m_Progress = -1;
		int m_LastInteractor = -1;
		bool m_LastInteractorHook = false;
		bool m_WasActive = false;
		bool m_WasFrozen = false;
		int m_PrevAttackTick = -1;
		int m_PrevJumped = 0;
		int m_PrevHookState = 0;
		int m_PrevHookedPlayer = -1;
		bool m_HasSpawned = false;
	};

	struct SLine
	{
		int m_Id = -1;
		char m_aName[48] = "";
		int m_aValue[NUM_COLUMNS] = {};
	};

	SPlayer m_aPlayers[MAX_CLIENTS]{};
	bool m_Tracking = false;
	int m_LastSampleTick = 0;
	int m_LastGameStartTick = 0;
	int m_MaxCheckpoint = 0;

	void ResetCounts();
	void ResetTimes();
	void RefreshMaxCheckpoint();
	void Sample();
	int BuildLines(SLine *pLines, int Capacity) const;
	void RenderTable(const SLine *pLines, int Num);

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnReset() override;
	void OnMapLoad() override;
	void OnNewSnapshot() override;
	void OnRender() override;
	CUIRect GetHudEditorRect() const;
};

#endif
