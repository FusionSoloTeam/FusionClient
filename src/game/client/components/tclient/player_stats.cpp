#include "player_stats.h"

#include <base/color.h>
#include <base/str.h>

#include <engine/font_icons.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/components/hud_layout.h>
#include <game/client/gameclient.h>
#include <game/collision.h>
#include <game/gamecore.h>
#include <game/localization.h>

#include <algorithm>
#include <climits>

namespace
{
// column headers/colours in config-bit order (fc_player_stats_columns).
const char *ColumnHeader(int Column)
{
	switch(Column)
	{
	case CPlayerStats::COLUMN_FROZEN: return TCLocalize("Frozen");
	case CPlayerStats::COLUMN_HITS: return TCLocalize("Hits");
	case CPlayerStats::COLUMN_SAVES: return FontIcon::STAR;
	case CPlayerStats::COLUMN_PROGRESS: return "%";
	case CPlayerStats::COLUMN_DEATHS: return TCLocalize("Deaths");
	case CPlayerStats::COLUMN_ALEDS: return TCLocalize("Aleds");
	case CPlayerStats::COLUMN_JUMPS: return TCLocalize("Jumps");
	case CPlayerStats::COLUMN_TIME_ALIVE: return TCLocalize("Alive");
	case CPlayerStats::COLUMN_TIME_FROZEN: return TCLocalize("Frz time");
	case CPlayerStats::COLUMN_HOOKS_LAUNCHED: return TCLocalize("Hooks");
	case CPlayerStats::COLUMN_PLAYER_HOOKS: return TCLocalize("P. hooks");
	default: return "";
	}
}
const bool s_aHeaderIsIcon[CPlayerStats::NUM_COLUMNS] = {
	false, false, true, false, false, false, false, false, false, false, false,
};
const ColorRGBA s_aColumnColors[CPlayerStats::NUM_COLUMNS] = {
	ColorRGBA(0.45f, 0.75f, 1.0f, 1.0f), // frozen (ice blue)
	ColorRGBA(0.95f, 0.76f, 0.18f, 1.0f), // hammer hits (gold)
	ColorRGBA(0.35f, 0.68f, 1.0f, 1.0f), // saves
	ColorRGBA(0.62f, 0.55f, 1.0f, 1.0f), // progress
	ColorRGBA(0.96f, 0.38f, 0.12f, 1.0f), // deaths
	ColorRGBA(0.96f, 0.45f, 0.55f, 1.0f), // aleds
	ColorRGBA(0.55f, 0.85f, 0.55f, 1.0f), // jumps
	ColorRGBA(0.75f, 0.80f, 0.85f, 1.0f), // time alive
	ColorRGBA(0.75f, 0.80f, 0.85f, 1.0f), // time frozen
	ColorRGBA(0.85f, 0.65f, 0.95f, 1.0f), // hooks launched
	ColorRGBA(0.85f, 0.65f, 0.95f, 1.0f), // player hooks
};

void FormatTime(char *pBuf, size_t Size, int64_t Ticks, int TickSpeed)
{
	const int64_t Seconds = TickSpeed > 0 ? Ticks / TickSpeed : 0;
	if(Seconds >= 3600)
		str_format(pBuf, Size, "%lld:%02lld:%02lld", (long long)(Seconds / 3600), (long long)((Seconds / 60) % 60), (long long)(Seconds % 60));
	else
		str_format(pBuf, Size, "%lld:%02lld", (long long)(Seconds / 60), (long long)(Seconds % 60));
}

bool ColumnVisible(int Column)
{
	return (g_Config.m_FcPlayerStatsColumns & (1 << Column)) != 0;
}
} // namespace

void CPlayerStats::ResetCounts()
{
	m_Tracking = false;
	m_LastSampleTick = 0;
	m_LastGameStartTick = 0;
	for(SPlayer &Player : m_aPlayers)
		Player = {};
}

void CPlayerStats::ResetTimes()
{
	for(SPlayer &Player : m_aPlayers)
	{
		Player.m_AliveTicks = 0;
		Player.m_FrozenTicks = 0;
	}
}

void CPlayerStats::OnReset()
{
	ResetCounts();
}

void CPlayerStats::OnMapLoad()
{
	ResetCounts();
	RefreshMaxCheckpoint();
}

void CPlayerStats::RefreshMaxCheckpoint()
{
	m_MaxCheckpoint = 0;
	const CCollision *pCollision = GameClient()->Collision();
	if(pCollision == nullptr || pCollision->TeleLayer() == nullptr)
		return;
	const CTeleTile *pTeleLayer = pCollision->TeleLayer();
	const int NumTiles = pCollision->GetWidth() * pCollision->GetHeight();
	for(int i = 0; i < NumTiles; ++i)
	{
		if(pTeleLayer[i].m_Type == TILE_TELECHECK)
			m_MaxCheckpoint = std::max(m_MaxCheckpoint, (int)pTeleLayer[i].m_Number);
	}
}

void CPlayerStats::Sample()
{
	m_Tracking = true;
	const int CurTick = Client()->GameTick(g_Config.m_ClDummy);
	const int TickSpeed = Client()->GameTickSpeed();
	int DeltaTicks = CurTick - m_LastSampleTick;
	if(m_LastSampleTick == 0 || DeltaTicks < 0)
		DeltaTicks = 0;
	DeltaTicks = std::min(DeltaTicks, TickSpeed * 2);
	m_LastSampleTick = CurTick;

	// new round: alive/frozen times start over for everyone
	const int GameStartTick = GameClient()->m_Snap.m_pGameInfoObj ? GameClient()->m_Snap.m_pGameInfoObj->m_RoundStartTick : 0;
	if(m_LastGameStartTick != 0 && GameStartTick != m_LastGameStartTick)
		ResetTimes();
	m_LastGameStartTick = GameStartTick;
	constexpr float HammerRangeSq = 100.0f * 100.0f;

	auto FrozenNow = [&](int ClientId) {
		const CGameClient::CClientData &ClientData = GameClient()->m_aClients[ClientId];
		return ClientData.m_DeepFrozen || ClientData.m_LiveFrozen || (ClientData.m_FreezeEnd != 0 && ClientData.m_FreezeEnd > CurTick);
	};
	auto CanInteract = [&](int A, int B) {
		if(GameClient()->m_aClients[A].m_Solo || GameClient()->m_aClients[B].m_Solo)
			return false;
		const int TeamA = GameClient()->m_Teams.Team(A);
		const int TeamB = GameClient()->m_Teams.Team(B);
		if(TeamA > TEAM_FLOCK && TeamB > TEAM_FLOCK && TeamA != TeamB)
			return false;
		return true;
	};

	// hammer swings: credit hits, remember who last interacted with a frozen tee
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(!GameClient()->m_Snap.m_aCharacters[i].m_Active)
			continue;
		if(GameClient()->m_aClients[i].m_HammerHitDisabled)
			continue;
		const CNetObj_Character &Cur = GameClient()->m_aClients[i].m_Snapped;
		SPlayer &Attacker = m_aPlayers[i];
		const bool NewSwing = Attacker.m_WasActive && Cur.m_Weapon == WEAPON_HAMMER && Cur.m_AttackTick != Attacker.m_PrevAttackTick;
		if(!NewSwing)
			continue;
		for(int j = 0; j < MAX_CLIENTS; j++)
		{
			if(j == i || !GameClient()->m_Snap.m_aCharacters[j].m_Active || !CanInteract(i, j))
				continue;
			const CNetObj_Character &Other = GameClient()->m_aClients[j].m_Snapped;
			const float Dx = (float)(Cur.m_X - Other.m_X);
			const float Dy = (float)(Cur.m_Y - Other.m_Y);
			if(Dx * Dx + Dy * Dy > HammerRangeSq)
				continue;
			Attacker.m_HammerHits++;
			if(FrozenNow(j))
			{
				m_aPlayers[j].m_LastInteractor = i;
				m_aPlayers[j].m_LastInteractorHook = false;
			}
		}
	}

	// hooking a frozen tee also counts as interacting with it
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(!GameClient()->m_Snap.m_aCharacters[i].m_Active)
			continue;
		const int Hooked = GameClient()->m_aClients[i].m_Snapped.m_HookedPlayer;
		if(Hooked < 0 || Hooked >= MAX_CLIENTS || Hooked == i)
			continue;
		if(!GameClient()->m_Snap.m_aCharacters[Hooked].m_Active || !CanInteract(i, Hooked) || !FrozenNow(Hooked))
			continue;
		m_aPlayers[Hooked].m_LastInteractor = i;
		m_aPlayers[Hooked].m_LastInteractorHook = true;
	}

	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		SPlayer &Player = m_aPlayers[i];
		const bool Active = GameClient()->m_Snap.m_aCharacters[i].m_Active;
		if(!Active)
		{
			// died/respawned while still playing (not left or spectating)
			if(Player.m_WasActive && GameClient()->m_Snap.m_apPlayerInfos[i] != nullptr && GameClient()->m_Teams.Team(i) < TEAM_SPECTATORS)
				Player.m_Deaths++;
			Player.m_WasActive = false;
			Player.m_WasFrozen = false;
			Player.m_LastInteractor = -1;
			Player.m_PrevAttackTick = -1;
			Player.m_PrevHookState = 0;
			Player.m_PrevHookedPlayer = -1;
			continue;
		}

		const CNetObj_Character &Cur = GameClient()->m_aClients[i].m_Snapped;
		const bool Frozen = FrozenNow(i);
		const bool WasActive = Player.m_WasActive;

		// respawn after death: alive/frozen times start over
		if(!WasActive && Player.m_HasSpawned)
		{
			Player.m_AliveTicks = 0;
			Player.m_FrozenTicks = 0;
		}
		Player.m_HasSpawned = true;

		Player.m_AliveTicks += DeltaTicks;
		if(Frozen)
			Player.m_FrozenTicks += DeltaTicks;

		if(WasActive && (Cur.m_Jumped & 2) && !(Player.m_PrevJumped & 2))
			Player.m_DoubleJumps++;

		if(WasActive && Cur.m_HookState == HOOK_FLYING && Player.m_PrevHookState != HOOK_FLYING)
			Player.m_HooksLaunched++;
		if(WasActive && Cur.m_HookState == HOOK_GRABBED && Cur.m_HookedPlayer >= 0 && Cur.m_HookedPlayer < MAX_CLIENTS &&
			(Player.m_PrevHookState != HOOK_GRABBED || Player.m_PrevHookedPlayer != Cur.m_HookedPlayer))
			Player.m_PlayerHooks++;

		if(WasActive && !Player.m_WasFrozen && Frozen)
			Player.m_FrozenCount++;
		if(WasActive && Player.m_WasFrozen && !Frozen)
		{
			const int Interactor = Player.m_LastInteractor;
			if(Interactor >= 0 && Interactor < MAX_CLIENTS && Interactor != i)
			{
				m_aPlayers[Interactor].m_Saves++;
				if(Player.m_LastInteractorHook)
					m_aPlayers[Interactor].m_Aleds++;
			}
			Player.m_LastInteractor = -1;
		}
		if(!Player.m_WasFrozen && Frozen)
			Player.m_LastInteractor = -1;

		const auto &Char = GameClient()->m_Snap.m_aCharacters[i];
		if(Char.m_HasExtendedData && m_MaxCheckpoint > 0)
			Player.m_Progress = std::clamp(Char.m_ExtendedData.m_TeleCheckpoint * 100 / m_MaxCheckpoint, 0, 100);
		else
			Player.m_Progress = -1;

		Player.m_PrevJumped = Cur.m_Jumped;
		Player.m_PrevAttackTick = Cur.m_AttackTick;
		Player.m_PrevHookState = Cur.m_HookState;
		Player.m_PrevHookedPlayer = Cur.m_HookedPlayer;
		Player.m_WasFrozen = Frozen;
		Player.m_WasActive = true;
	}
}

void CPlayerStats::OnNewSnapshot()
{
	if(!g_Config.m_FcPlayerStats)
	{
		if(m_Tracking)
			ResetCounts();
		return;
	}
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;
	if(!GameClient()->m_Snap.m_pGameInfoObj)
		return;
	Sample();
}

int CPlayerStats::BuildLines(SLine *pLines, int Capacity) const
{
	if(Capacity <= 0)
		return 0;
	const int MaxRows = g_Config.m_FcPlayerStatsMaxRows > 0 ? g_Config.m_FcPlayerStatsMaxRows : MAX_CLIENTS;
	const int TickSpeed = Client()->GameTickSpeed();
	const int LocalId = GameClient()->m_Snap.m_LocalClientId;

	int Num = 0;
	for(int i = 0; i < MAX_CLIENTS && Num < Capacity && Num < MaxRows; i++)
	{
		if(!GameClient()->m_Snap.m_apPlayerInfos[i])
			continue;
		const char *pName = GameClient()->m_aClients[i].m_aName;
		if(!pName || pName[0] == '\0')
			continue;
		SLine &Line = pLines[Num];
		Line = {};
		Line.m_Id = i;
		str_utf8_truncate(Line.m_aName, sizeof(Line.m_aName), pName, 14);
		const SPlayer &Player = m_aPlayers[i];
		Line.m_aValue[COLUMN_FROZEN] = Player.m_FrozenCount;
		Line.m_aValue[COLUMN_HITS] = Player.m_HammerHits;
		Line.m_aValue[COLUMN_SAVES] = Player.m_Saves;
		Line.m_aValue[COLUMN_PROGRESS] = Player.m_Progress;
		Line.m_aValue[COLUMN_DEATHS] = Player.m_Deaths;
		Line.m_aValue[COLUMN_ALEDS] = Player.m_Aleds;
		Line.m_aValue[COLUMN_JUMPS] = Player.m_DoubleJumps;
		// times are rendered from ticks in rendertable, keep raw ticks here
		Line.m_aValue[COLUMN_TIME_ALIVE] = (int)std::min<int64_t>(Player.m_AliveTicks, INT_MAX);
		Line.m_aValue[COLUMN_TIME_FROZEN] = (int)std::min<int64_t>(Player.m_FrozenTicks, INT_MAX);
		(void)TickSpeed;
		Line.m_aValue[COLUMN_HOOKS_LAUNCHED] = Player.m_HooksLaunched;
		Line.m_aValue[COLUMN_PLAYER_HOOKS] = Player.m_PlayerHooks;
		Num++;
	}

	const int View = LocalId;
	std::sort(pLines, pLines + Num, [this, View](const SLine &Left, const SLine &Right) {
		if((Left.m_Id == View) != (Right.m_Id == View))
			return Left.m_Id == View;
		return str_comp_nocase(Left.m_aName, Right.m_aName) < 0;
	});
	return Num;
}

void CPlayerStats::RenderTable(const SLine *pLines, int Num)
{
	if(Num <= 0)
		return;
	const float HudHeight = HudLayout::CANVAS_HEIGHT;
	const float HudWidth = HudHeight * Graphics()->ScreenAspect();
	const auto Layout = HudLayout::Get(HudLayout::MODULE_PLAYER_STATS, HudWidth, HudHeight);
	float Scale = std::clamp(Layout.m_Scale / 100.0f, 0.25f, 3.0f);
	const int TickSpeed = Client()->GameTickSpeed();

	// measure and draw under the same screen mapping: textrender aligns glyph size to whole pixels of the current mapping, so measuring under a different one (e.g. the ui scale) makes columns overlap
	TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
	Graphics()->MapScreenToSize(HudWidth, HudHeight);

	float FontSize = 6.0f * Scale;
	float LineH = FontSize + 3.0f * Scale;
	float PadX = 3.0f * Scale;
	float PadY = 2.5f * Scale;
	float Gap = 5.0f * Scale;

	int aVisible[NUM_COLUMNS];
	int NumVisible = 0;
	for(int Column = 0; Column < NUM_COLUMNS; Column++)
		if(ColumnVisible(Column))
			aVisible[NumVisible++] = Column;
	if(NumVisible == 0)
		return;

	auto FormatValue = [&](char *pBuf, size_t Size, const SLine &Line, int Column) {
		if(Column == COLUMN_TIME_ALIVE || Column == COLUMN_TIME_FROZEN)
			FormatTime(pBuf, Size, Line.m_aValue[Column], TickSpeed);
		else if(Column == COLUMN_PROGRESS)
		{
			if(Line.m_aValue[Column] < 0)
				str_copy(pBuf, "--", Size);
			else
				str_format(pBuf, Size, "%d%%", Line.m_aValue[Column]);
		}
		else
			str_format(pBuf, Size, "%d", Line.m_aValue[Column]);
	};

	float NameW = 0.0f;
	float aColW[NUM_COLUMNS] = {};
	float Width = 0.0f;
	float Height = 0.0f;
	auto Measure = [&](float MeasureScale) {
		FontSize = 6.0f * MeasureScale;
		LineH = FontSize + 3.0f * MeasureScale;
		PadX = 3.0f * MeasureScale;
		PadY = 2.5f * MeasureScale;
		Gap = 5.0f * MeasureScale;
		NameW = TextRender()->TextWidth(FontSize, TCLocalize("Player"));
		for(int v = 0; v < NumVisible; v++)
		{
			const int Column = aVisible[v];
			aColW[v] = TextRender()->TextWidth(FontSize, "000");
			if(s_aHeaderIsIcon[Column])
			{
				TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
				aColW[v] = std::max(aColW[v], TextRender()->TextWidth(FontSize * 0.9f, ColumnHeader(Column)));
				TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
			}
			else
				aColW[v] = std::max(aColW[v], TextRender()->TextWidth(FontSize, ColumnHeader(Column)));
		}
		char aBuf[32];
		for(int i = 0; i < Num; i++)
		{
			NameW = std::max(NameW, TextRender()->TextWidth(FontSize, pLines[i].m_aName));
			for(int v = 0; v < NumVisible; v++)
			{
				FormatValue(aBuf, sizeof(aBuf), pLines[i], aVisible[v]);
				aColW[v] = std::max(aColW[v], TextRender()->TextWidth(FontSize, aBuf));
			}
		}
		Width = NameW;
		for(int v = 0; v < NumVisible; v++)
			Width += Gap + aColW[v];
		Width += PadX * 2.0f;
		Height = PadY * 2.0f + LineH * (Num + 1);
	};
	Measure(Scale);
	// shrink to fit narrow aspects instead of overflowing/scaling sideways
	if(Width > HudWidth * 0.98f && Width > 0.0f)
	{
		Scale *= (HudWidth * 0.98f) / Width;
		Measure(Scale);
	}

	float X = std::clamp(Layout.m_X, 0.0f, std::max(0.0f, HudWidth - Width));
	float Y = std::clamp(Layout.m_Y, 0.0f, std::max(0.0f, HudHeight - Height));

	if(Layout.m_BackgroundEnabled)
	{
		const int Corners = HudLayout::BackgroundCorners(IGraphics::CORNER_ALL, X, Y, Width, Height, HudWidth, HudHeight);
		Graphics()->DrawRect(X, Y, Width, Height, color_cast<ColorRGBA>(ColorHSLA(Layout.m_BackgroundColor, true)), Corners, std::clamp(4.0f * Scale, 2.0f, 8.0f));
	}

	const ColorRGBA PrevText = TextRender()->GetTextColor();
	float aColX[NUM_COLUMNS];
	float Cursor = X + PadX + NameW + Gap;
	for(int v = 0; v < NumVisible; v++)
	{
		aColX[v] = Cursor;
		Cursor += aColW[v] + Gap;
	}

	auto DrawCentered = [&](float ColX, float ColW, float TextY, float Size, const char *pText) {
		const float TextW = TextRender()->TextWidth(Size, pText);
		TextRender()->Text(ColX + (ColW - TextW) * 0.5f, TextY, Size, pText, -1.0f);
	};

	// header row
	float HeaderY = Y + PadY + (LineH - FontSize) * 0.5f;
	TextRender()->TextColor(ColorRGBA(0.85f, 0.85f, 0.90f, 1.0f));
	TextRender()->Text(X + PadX, HeaderY, FontSize, TCLocalize("Player"), -1.0f);
	for(int v = 0; v < NumVisible; v++)
	{
		const int Column = aVisible[v];
		TextRender()->TextColor(s_aColumnColors[Column]);
		if(s_aHeaderIsIcon[Column])
		{
			TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
			DrawCentered(aColX[v], aColW[v], HeaderY, FontSize * 0.9f, ColumnHeader(Column));
			TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		}
		else
			DrawCentered(aColX[v], aColW[v], HeaderY, FontSize, ColumnHeader(Column));
	}

	const int LocalId = GameClient()->m_Snap.m_LocalClientId;
	float LineY = Y + PadY;
	for(int i = 0; i < Num; i++)
	{
		LineY += LineH;
		if(pLines[i].m_Id == LocalId)
			Graphics()->DrawRect(X + PadX * 0.5f, LineY - 0.5f * Scale, 1.5f * Scale, LineH - 1.0f * Scale, ColorRGBA(0.45f, 0.95f, 0.55f, 1.0f), IGraphics::CORNER_ALL, 1.0f);
		TextRender()->TextColor(ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f));
		TextRender()->Text(X + PadX, LineY, FontSize, pLines[i].m_aName, -1.0f);
		char aBuf[32];
		for(int v = 0; v < NumVisible; v++)
		{
			FormatValue(aBuf, sizeof(aBuf), pLines[i], aVisible[v]);
			TextRender()->TextColor(s_aColumnColors[aVisible[v]]);
			DrawCentered(aColX[v], aColW[v], LineY, FontSize, aBuf);
		}
	}

	TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
	TextRender()->TextColor(PrevText);
	Ui()->MapScreen();
}

CUIRect CPlayerStats::GetHudEditorRect() const
{
	SLine aLines[MAX_CLIENTS];
	int Num = BuildLines(aLines, MAX_CLIENTS);
	if(Num <= 0)
	{
		aLines[0] = {};
		str_copy(aLines[0].m_aName, "Player", sizeof(aLines[0].m_aName));
		Num = 1;
	}
	// measure through the same layout math (and screen mapping) as rendertable
	const float HudHeight = HudLayout::CANVAS_HEIGHT;
	const float HudWidth = HudHeight * Graphics()->ScreenAspect();
	const auto Layout = HudLayout::Get(HudLayout::MODULE_PLAYER_STATS, HudWidth, HudHeight);
	float Scale = std::clamp(Layout.m_Scale / 100.0f, 0.25f, 3.0f);
	const int TickSpeed = Client()->GameTickSpeed();
	TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
	Graphics()->MapScreenToSize(HudWidth, HudHeight);
	auto MeasureWidth = [&](float MeasureScale) {
		const float FontSize = 6.0f * MeasureScale;
		float Width = TextRender()->TextWidth(FontSize, TCLocalize("Player"));
		for(int i = 0; i < Num; i++)
			Width = std::max(Width, TextRender()->TextWidth(FontSize, aLines[i].m_aName));
		for(int Column = 0; Column < NUM_COLUMNS; Column++)
		{
			if(!ColumnVisible(Column))
				continue;
			// mirror rendertable::measure: column width from the header and the actual formatted values
			float ColW = TextRender()->TextWidth(FontSize, "000");
			if(s_aHeaderIsIcon[Column])
			{
				TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
				ColW = std::max(ColW, TextRender()->TextWidth(FontSize * 0.9f, ColumnHeader(Column)));
				TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
			}
			else
				ColW = std::max(ColW, TextRender()->TextWidth(FontSize, ColumnHeader(Column)));
			for(int i = 0; i < Num; i++)
			{
				char aBuf[32];
				if(Column == COLUMN_TIME_ALIVE || Column == COLUMN_TIME_FROZEN)
					FormatTime(aBuf, sizeof(aBuf), aLines[i].m_aValue[Column], TickSpeed);
				else if(Column == COLUMN_PROGRESS)
				{
					if(aLines[i].m_aValue[Column] < 0)
						str_copy(aBuf, "--", sizeof(aBuf));
					else
						str_format(aBuf, sizeof(aBuf), "%d%%", aLines[i].m_aValue[Column]);
				}
				else
					str_format(aBuf, sizeof(aBuf), "%d", aLines[i].m_aValue[Column]);
				ColW = std::max(ColW, TextRender()->TextWidth(FontSize, aBuf));
			}
			Width += 5.0f * MeasureScale + ColW;
		}
		return Width + 6.0f * MeasureScale;
	};
	float Width = MeasureWidth(Scale);
	if(Width > HudWidth * 0.98f && Width > 0.0f)
	{
		Scale *= (HudWidth * 0.98f) / Width;
		Width = MeasureWidth(Scale);
	}
	const float FontSize = 6.0f * Scale;
	const float Height = 5.0f * Scale + (FontSize + 3.0f * Scale) * (Num + 1);
	// rendertable clamps the position so the table stays on screen
	const float X = std::clamp(Layout.m_X, 0.0f, std::max(0.0f, HudWidth - Width));
	const float Y = std::clamp(Layout.m_Y, 0.0f, std::max(0.0f, HudHeight - Height));
	Ui()->MapScreen();
	return CUIRect{X, Y, Width, Height};
}

void CPlayerStats::OnRender()
{
	if(!g_Config.m_FcPlayerStats)
		return;
	if(!HudLayout::IsEnabled(HudLayout::MODULE_PLAYER_STATS))
		return;
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;
	if(!GameClient()->m_Snap.m_pGameInfoObj)
		return;
	if(!g_Config.m_ClShowhud)
		return;
	if(GameClient()->m_Scoreboard.IsActive())
		return;
	SLine aLines[MAX_CLIENTS];
	const int Num = BuildLines(aLines, MAX_CLIENTS);
	RenderTable(aLines, Num);
}
