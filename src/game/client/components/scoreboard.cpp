/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include "scoreboard.h"

#include <base/dbg.h>
#include <base/io.h>
#include <base/time.h>
#include <cstdlib>

#include <engine/console.h>
#include <engine/demo.h>
#include <engine/font_icons.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <generated/client_data7.h>
#include <generated/protocol.h>

#include <game/client/animstate.h>
#include <game/client/components/countryflags.h>
#include <game/client/components/motd.h>
#include <game/client/components/statboard.h>
#include <game/client/components/tclient/gradient.h>
#include <game/client/gameclient.h>
#include <game/client/ui.h>
#include <game/localization.h>

// Horizontal spacing of the scoreboard contents, both to its edges and between columns
static constexpr float MARGIN = 10.0f;

static constexpr float ROUNDING = 7.5f;
static constexpr ColorRGBA BACKGROUND_COLOR(0.0f, 0.0f, 0.0f, 0.5f);

static constexpr ColorRGBA TEAM_RED_TITLE_COLOR(0.975f, 0.17f, 0.17f);
static constexpr ColorRGBA TEAM_BLUE_TITLE_COLOR(0.17f, 0.46f, 0.975f);

static constexpr const char *TIME_WIDTH_TEXT = "00:00:00";

static constexpr const char *PLAYER_NOTES_FILE = "player_notes.txt";
static constexpr const char *PLAYER_SKINS_FILE = "player_skins.txt";
static constexpr const char *PLAYER_AURA_FILE = "player_aura.txt";
static constexpr int MAX_PLAYER_NOTE_LENGTH = 128;
static constexpr int MAX_PLAYER_SKIN_LENGTH = 64;
static constexpr int MAX_PLAYER_AURA_LENGTH = 32;

CScoreboard::CScoreboard()
{
	CScoreboard::OnReset();
}

void CScoreboard::SetUiMousePos(vec2 Pos)
{
	const vec2 WindowSize = vec2(Graphics()->WindowWidth(), Graphics()->WindowHeight());
	const CUIRect *pScreen = Ui()->Screen();

	const vec2 UpdatedMousePos = Ui()->UpdatedMousePos();
	Pos = Pos / vec2(pScreen->w, pScreen->h) * WindowSize;
	Ui()->OnCursorMove(Pos.x - UpdatedMousePos.x, Pos.y - UpdatedMousePos.y);
}

void CScoreboard::LockMouse()
{
	Ui()->ClosePopupMenus();
	m_MouseUnlocked = false;
	SetUiMousePos(m_LastMousePos.value());
	m_LastMousePos = Ui()->MousePos();
}

void CScoreboard::ConKeyScoreboard(IConsole::IResult *pResult, void *pUserData)
{
	CScoreboard *pSelf = static_cast<CScoreboard *>(pUserData);

	pSelf->GameClient()->m_Spectator.OnRelease();
	pSelf->GameClient()->m_Emoticon.OnRelease();

	pSelf->m_Active = pResult->GetInteger(0) != 0;

	if(!pSelf->IsActive() && pSelf->m_MouseUnlocked)
	{
		pSelf->LockMouse();
	}
}

void CScoreboard::ConToggleScoreboardCursor(IConsole::IResult *pResult, void *pUserData)
{
	CScoreboard *pSelf = static_cast<CScoreboard *>(pUserData);

	if(!pSelf->IsActive() ||
		pSelf->GameClient()->m_Menus.IsActive() ||
		pSelf->GameClient()->m_Chat.IsActive() ||
		pSelf->Client()->State() == IClient::STATE_DEMOPLAYBACK)
	{
		return;
	}

	pSelf->m_MouseUnlocked = !pSelf->m_MouseUnlocked;

	if(!pSelf->m_MouseUnlocked)
	{
		pSelf->Ui()->ClosePopupMenus();
	}

	vec2 OldMousePos = pSelf->Ui()->MousePos();

	if(pSelf->m_LastMousePos == std::nullopt)
	{
		pSelf->SetUiMousePos(pSelf->Ui()->Screen()->Center());
	}
	else
	{
		pSelf->SetUiMousePos(pSelf->m_LastMousePos.value());
	}

	// save pos, so moving the mouse in esc menu doesn't change the position
	pSelf->m_LastMousePos = OldMousePos;
}

void CScoreboard::OnConsoleInit()
{
	Console()->Register("+scoreboard", "", CFGFLAG_CLIENT, ConKeyScoreboard, this, "Show scoreboard");
	Console()->Register("toggle_scoreboard_cursor", "", CFGFLAG_CLIENT, ConToggleScoreboardCursor, this, "Toggle scoreboard cursor");
}

void CScoreboard::OnInit()
{
	m_DeadTeeTexture = Graphics()->LoadTexture("deadtee.png", IStorage::TYPE_ALL);
	LoadNotes();
	LoadSkins();
	LoadAura();
}

void CScoreboard::OnReset()
{
	m_Active = false;
	m_MouseUnlocked = false;
	m_LastMousePos = std::nullopt;
}

void CScoreboard::ResetTexts()
{
	for(CPlayerElement &Player : m_aPlayers)
	{
		Player.m_Score.Reset(TextRender());
		Player.m_ScoreMillis.Reset(TextRender());
		Player.m_Name.Reset(TextRender());
		Player.m_MuteMark.Reset(TextRender());
		Player.m_ReadyMark.Reset(TextRender());
		Player.m_Clan.Reset(TextRender());
		Player.m_Ping.Reset(TextRender());
	}
	m_TitleScore.Reset(TextRender());
	m_TitleScoreMillis.Reset(TextRender());
	m_HeadlineScore.Reset(TextRender());
	m_HeadlineName.Reset(TextRender());
	m_HeadlineClan.Reset(TextRender());
	m_HeadlinePing.Reset(TextRender());
}

void CScoreboard::OnShutdown()
{
	if(m_NotesDirty)
		SaveNotes();
	if(m_SkinsDirty)
		SaveSkins();
	if(m_AuraDirty)
		SaveAura();
	ResetTexts();
}

const char *CScoreboard::PlayerNote(const char *pName) const
{
	const auto It = m_Notes.find(pName);
	return It != m_Notes.end() ? It->second.c_str() : "";
}

void CScoreboard::SetPlayerNote(const char *pName, const char *pNote)
{
	if(pName[0] == '\0')
		return;

	if(pNote[0] == '\0')
		m_Notes.erase(pName);
	else
		m_Notes[pName] = pNote;
	m_NotesDirty = true;
}

void CScoreboard::SetPlayerGameSkin(const char *pName, const char *pSkin)
{
	if(pName[0] == '\0')
		return;

	if(pSkin[0] == '\0')
		m_Skins.erase(pName);
	else
		m_Skins[pName] = pSkin;
	m_SkinsDirty = true;
}

const char *CScoreboard::PlayerGameSkin(const char *pName) const
{
	const auto It = m_Skins.find(pName);
	return It != m_Skins.end() ? It->second.c_str() : "";
}

static void LoadPlayerDataFile(IStorage *pStorage, const char *pFileName, std::map<std::string, std::string> &Entries, int MaxValueLength)
{
	Entries.clear();

	IOHANDLE File = pStorage->OpenFile(pFileName, IOFLAG_READ, IStorage::TYPE_SAVE);
	if(!File)
		return;

	char *pContent = io_read_all_str(File);
	io_close(File);
	if(pContent == nullptr)
		return;

	for(char *pLine = pContent; *pLine != '\0';)
	{
		char *pNext = pLine;
		while(*pNext != '\0' && *pNext != '\n')
			pNext++;
		const char *pLineEnd = pNext;
		if(*pNext == '\n')
			pNext++;

		const char *pTab = pLine;
		while(pTab < pLineEnd && *pTab != '\t')
			pTab++;
		if(pTab > pLine && pTab + 1 < pLineEnd)
		{
			char aName[MAX_NAME_LENGTH];
			char aValue[128];
			str_truncate(aName, sizeof(aName), pLine, (int)(pTab - pLine));
			str_truncate(aValue, MaxValueLength < (int)sizeof(aValue) ? MaxValueLength : (int)sizeof(aValue), pTab + 1, (int)(pLineEnd - pTab - 1));
			Entries[aName] = aValue;
		}

		pLine = pNext;
	}
	std::free(pContent);
}

static void SavePlayerDataFile(IStorage *pStorage, const char *pFileName, const std::map<std::string, std::string> &Entries)
{
	IOHANDLE File = pStorage->OpenFile(pFileName, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	if(!File)
		return;

	for(const auto &[Name, Value] : Entries)
	{
		char aLine[MAX_NAME_LENGTH + 256];
		str_format(aLine, sizeof(aLine), "%s\t%s\n", Name.c_str(), Value.c_str());
		io_write(File, aLine, str_length(aLine));
	}
	io_close(File);
}

void CScoreboard::LoadNotes()
{
	LoadPlayerDataFile(Storage(), PLAYER_NOTES_FILE, m_Notes, MAX_PLAYER_NOTE_LENGTH);
}

void CScoreboard::SaveNotes() const
{
	SavePlayerDataFile(Storage(), PLAYER_NOTES_FILE, m_Notes);
}

void CScoreboard::LoadSkins()
{
	LoadPlayerDataFile(Storage(), PLAYER_SKINS_FILE, m_Skins, MAX_PLAYER_SKIN_LENGTH);
}

void CScoreboard::SaveSkins() const
{
	SavePlayerDataFile(Storage(), PLAYER_SKINS_FILE, m_Skins);
}

SPlayerAuraSettings CScoreboard::AuraSettings(const char *pName) const
{
	if(pName == nullptr || pName[0] == '\0')
		return SPlayerAuraSettings();
	const auto It = m_AuraSettings.find(pName);
	if(It == m_AuraSettings.end())
		return SPlayerAuraSettings();
	return It->second;
}

void CScoreboard::SetPlayerAuraSettings(const char *pName, const SPlayerAuraSettings &Settings)
{
	if(pName == nullptr || pName[0] == '\0')
		return;
	if(Settings.m_Halo == -1 && Settings.m_Wings == -1 && Settings.m_WingsType == -1)
	{
		m_AuraSettings.erase(pName);
	}
	else
	{
		m_AuraSettings[pName] = Settings;
	}
	m_AuraDirty = true;
}

void CScoreboard::LoadAura()
{
	std::map<std::string, std::string> Entries;
	LoadPlayerDataFile(Storage(), PLAYER_AURA_FILE, Entries, MAX_PLAYER_AURA_LENGTH);

	m_AuraSettings.clear();
	for(const auto &[Name, Value] : Entries)
	{
		const size_t Second = Value.find(',');
		if(Second == std::string::npos)
			continue;
		const size_t Third = Value.find(',', Second + 1);

		SPlayerAuraSettings Settings;
		try
		{
			Settings.m_Halo = std::stoi(Value.substr(0, Second));
			Settings.m_Wings = std::stoi(Value.substr(Second + 1, Third == std::string::npos ? std::string::npos : Third - Second - 1));
			if(Third != std::string::npos)
				Settings.m_WingsType = std::stoi(Value.substr(Third + 1));
		}
		catch(const std::exception &)
		{
			continue;
		}
		if(Settings.m_Halo == -1 && Settings.m_Wings == -1 && Settings.m_WingsType == -1)
			continue;
		m_AuraSettings[Name] = Settings;
	}
}

void CScoreboard::SaveAura() const
{
	IOHANDLE File = Storage()->OpenFile(PLAYER_AURA_FILE, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	if(!File)
		return;
	for(const auto &[Name, Settings] : m_AuraSettings)
	{
		char aLine[MAX_NAME_LENGTH + 128];
		str_format(aLine, sizeof(aLine), "%s\t%d,%d,%d\n", Name.c_str(), Settings.m_Halo, Settings.m_Wings, Settings.m_WingsType);
		io_write(File, aLine, str_length(aLine));
	}
	io_close(File);
}

void CScoreboard::OnWindowResize()
{
	ResetTexts();
}

void CScoreboard::OnRelease()
{
	m_Active = false;

	if(m_MouseUnlocked)
	{
		LockMouse();
	}
}

bool CScoreboard::OnCursorMove(float x, float y, IInput::ECursorType CursorType)
{
	if(!IsActive() || !m_MouseUnlocked)
		return false;

	Ui()->ConvertMouseMove(&x, &y, CursorType);
	Ui()->OnCursorMove(x, y);

	return true;
}

bool CScoreboard::OnInput(const IInput::CEvent &Event)
{
	if(m_MouseUnlocked && Event.m_Key == KEY_ESCAPE && (Event.m_Flags & IInput::FLAG_PRESS))
	{
		LockMouse();
		return true;
	}

	if(IsActive() && m_MouseUnlocked && !GameClient()->m_Menus.IsActive() && !GameClient()->m_Chat.IsActive())
		Ui()->OnInput(Event);

	return IsActive() && m_MouseUnlocked;
}

void CScoreboard::RenderTitle(CUIRect TitleLabel, int Team, const char *pTitle, float TitleFontSize)
{
	const bool IsMapTitle = !GameClient()->IsTeamPlay();
	if(IsMapTitle && m_MouseUnlocked && GameClient()->m_aMapDescription[0] != '\0')
	{
		const int ButtonResult = Ui()->DoButtonLogic(&m_MapTitleButtonId, 0, &TitleLabel, BUTTONFLAG_LEFT | BUTTONFLAG_RIGHT);
		if(ButtonResult != 0)
		{
			m_MapTitlePopupContext.m_pScoreboard = this;

			m_MapTitlePopupContext.m_FontSize = 12.0f;
			const float MaxWidth = 300.0f;
			const float Margin = 5.0f;
			const char *pDescription = GameClient()->m_aMapDescription;
			const float TextWidth = std::min(std::ceil(TextRender()->TextWidth(m_MapTitlePopupContext.m_FontSize, pDescription) + 0.5f), MaxWidth);
			float TextHeight = 0.0f;
			STextSizeProperties TextSizeProps{};
			TextSizeProps.m_pHeight = &TextHeight;
			TextRender()->TextWidth(m_MapTitlePopupContext.m_FontSize, pDescription, -1, TextWidth, 0, TextSizeProps);

			Ui()->DoPopupMenu(&m_MapTitlePopupContext, Ui()->MouseX(), Ui()->MouseY(), TextWidth + Margin * 2, TextHeight + Margin * 2, &m_MapTitlePopupContext, CMapTitlePopupContext::Render);
		}
		if(Ui()->HotItem() == &m_MapTitleButtonId)
		{
			TitleLabel.Draw(ColorRGBA(0.7f, 0.7f, 0.7f, 0.3f), IGraphics::CORNER_ALL, 5.0f);
		}
	}

	SLabelProperties Props;
	Props.m_MaxWidth = TitleLabel.w;
	Props.m_EllipsisAtEnd = true;
	if(g_Config.m_FcScoreboardGradientTeams && !IsMapTitle)
	{
		const float TitleWidth = std::min(TextRender()->TextWidth(TitleFontSize, pTitle, -1, TitleLabel.w), TitleLabel.w);

		CTextCursor Cursor;
		Cursor.SetPosition(vec2(Team == TEAM_RED ? TitleLabel.x : TitleLabel.x + TitleLabel.w - TitleWidth, TitleLabel.y + (TitleLabel.h - TitleFontSize) / 2.0f));
		Cursor.m_FontSize = TitleFontSize;
		Cursor.m_LineWidth = TitleLabel.w;
		Cursor.m_Flags |= TEXTFLAG_ELLIPSIS_AT_END;

		const ColorRGBA Color1 = Team == TEAM_RED ? ColorRGBA(1.0f, 0.45f, 0.45f, 1.0f) : ColorRGBA(0.5f, 0.75f, 1.0f, 1.0f);
		const ColorRGBA Color2 = Team == TEAM_RED ? ColorRGBA(0.75f, 0.05f, 0.05f, 1.0f) : ColorRGBA(0.05f, 0.2f, 0.8f, 1.0f);
		Cursor.m_vColorSplits = CBcGradient::BuildAnimatedColorSplits(pTitle, Color1, Color2, CBcGradient::AnimatePhase(Client()->GlobalTime()));

		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
		TextRender()->TextEx(&Cursor, pTitle);
		Cursor.m_vColorSplits.clear();
		TextRender()->TextColor(TextRender()->DefaultTextColor());
		return;
	}

	Ui()->DoLabel(&TitleLabel, pTitle, TitleFontSize, Team == TEAM_RED ? TEXTALIGN_ML : TEXTALIGN_MR, Props);
}

void CScoreboard::RenderTitleScore(CUIRect ScoreLabel, int Team, float TitleFontSize)
{
	// map best
	char aScore[128] = "";
	const CNetObj_GameInfo *pGameInfoObj = GameClient()->m_Snap.m_pGameInfoObj;
	const bool TimeScore = GameClient()->m_GameInfo.m_TimeScore;
	const bool Race7 = Client()->IsSixup() && pGameInfoObj && pGameInfoObj->m_GameFlags & protocol7::GAMEFLAG_RACE;
	if(GameClient()->m_ReceivedDDNetPlayerFinishTimes || TimeScore || Race7)
	{
		if(GameClient()->m_MapBestTimeSeconds != FinishTime::UNSET)
		{
			Ui()->RenderTime(ScoreLabel,
				TitleFontSize,
				GameClient()->m_MapBestTimeSeconds,
				GameClient()->m_MapBestTimeSeconds == FinishTime::NOT_FINISHED_MILLIS,
				GameClient()->m_MapBestTimeMillis,
				GameClient()->m_ReceivedDDNetPlayerFinishTimesMillis,
				m_TitleScore, m_TitleScoreMillis, TextRender()->DefaultTextColor());
			return;
		}
	}
	else if(GameClient()->IsTeamPlay()) // normal score
	{
		const CNetObj_GameData *pGameDataObj = GameClient()->m_Snap.m_pGameDataObj;
		if(pGameDataObj)
		{
			str_format(aScore, sizeof(aScore), "%d", Team == TEAM_RED ? pGameDataObj->m_TeamscoreRed : pGameDataObj->m_TeamscoreBlue);
		}
	}
	else
	{
		if(GameClient()->m_Snap.m_SpecInfo.m_Active &&
			GameClient()->m_Snap.m_SpecInfo.m_SpectatorId != SPEC_FREEVIEW &&
			GameClient()->m_Snap.m_apPlayerInfos[GameClient()->m_Snap.m_SpecInfo.m_SpectatorId])
		{
			str_format(aScore, sizeof(aScore), "%d", GameClient()->m_Snap.m_apPlayerInfos[GameClient()->m_Snap.m_SpecInfo.m_SpectatorId]->m_Score);
		}
		else if(GameClient()->m_Snap.m_pLocalInfo)
		{
			str_format(aScore, sizeof(aScore), "%d", GameClient()->m_Snap.m_pLocalInfo->m_Score);
		}
	}

	const float ScoreTextWidth = aScore[0] != '\0' ? TextRender()->TextWidth(TitleFontSize, aScore, -1, -1.0f, 0) : 0.0f;
	if(ScoreTextWidth != 0.0f)
	{
		Ui()->DoLabel(&ScoreLabel, aScore, TitleFontSize, Team == TEAM_RED ? TEXTALIGN_MR : TEXTALIGN_ML);
	}
}

void CScoreboard::RenderTitleBar(CUIRect TitleBar, int Team, const char *pTitle)
{
	dbg_assert(Team == TEAM_RED || Team == TEAM_BLUE, "Team invalid");

	const float TitleFontSize = 20.0f;
	const float ScoreTextWidth = TextRender()->TextWidth(TitleFontSize, TIME_WIDTH_TEXT);
	const float TitleTextWidth = TextRender()->TextWidth(TitleFontSize, pTitle);

	TitleBar.VMargin(MARGIN, &TitleBar);
	CUIRect TitleLabel, ScoreLabel;
	if(Team == TEAM_RED)
	{
		TitleBar.VSplitRight(ScoreTextWidth, &TitleLabel, &ScoreLabel);
		TitleLabel.VSplitRight(5.0f, &TitleLabel, nullptr);
		TitleLabel.VSplitLeft(std::min(TitleTextWidth + 2.0f, TitleLabel.w), &TitleLabel, nullptr);
	}
	else
	{
		TitleBar.VSplitLeft(ScoreTextWidth, &ScoreLabel, &TitleLabel);
		TitleLabel.VSplitLeft(5.0f, nullptr, &TitleLabel);
		TitleLabel.VSplitRight(std::min(TitleTextWidth + 2.0f, TitleLabel.w), nullptr, &TitleLabel);
	}

	RenderTitle(TitleLabel, Team, pTitle, TitleFontSize);
	RenderTitleScore(ScoreLabel, Team, TitleFontSize);
}

void CScoreboard::RenderGoals(CUIRect Goals)
{
	Goals.Draw(BACKGROUND_COLOR, IGraphics::CORNER_ALL, ROUNDING);
	Goals.VMargin(5.0f, &Goals);

	const float FontSize = 10.0f;
	const CNetObj_GameInfo *pGameInfoObj = GameClient()->m_Snap.m_pGameInfoObj;
	char aBuf[64];

	if(pGameInfoObj->m_ScoreLimit)
	{
		str_format(aBuf, sizeof(aBuf), "%s: %d", Localize("Score limit"), pGameInfoObj->m_ScoreLimit);
		Ui()->DoLabel(&Goals, aBuf, FontSize, TEXTALIGN_ML);
	}

	if(pGameInfoObj->m_TimeLimit)
	{
		str_format(aBuf, sizeof(aBuf), Localize("Time limit: %d min"), pGameInfoObj->m_TimeLimit);
		Ui()->DoLabel(&Goals, aBuf, FontSize, TEXTALIGN_MC);
	}

	if(pGameInfoObj->m_RoundNum && pGameInfoObj->m_RoundCurrent)
	{
		str_format(aBuf, sizeof(aBuf), Localize("Round %d/%d"), pGameInfoObj->m_RoundCurrent, pGameInfoObj->m_RoundNum);
		Ui()->DoLabel(&Goals, aBuf, FontSize, TEXTALIGN_MR);
	}
}

void CScoreboard::RenderSpectators(CUIRect Spectators)
{
	Spectators.Draw(BACKGROUND_COLOR, IGraphics::CORNER_ALL, ROUNDING);
	constexpr float SpectatorCut = 5.0f;
	Spectators.Margin(SpectatorCut, &Spectators);

	CTextCursor Cursor;
	Cursor.SetPosition(Spectators.TopLeft());
	Cursor.m_FontSize = 11.0f;
	Cursor.m_LineWidth = Spectators.w;
	Cursor.m_MaxLines = round_truncate(Spectators.h / Cursor.m_FontSize);

	int RemainingSpectators = 0;
	for(const CNetObj_PlayerInfo *pInfo : GameClient()->m_Snap.m_apInfoByName)
	{
		if(!pInfo || pInfo->m_Team != TEAM_SPECTATORS)
			continue;
		++RemainingSpectators;
	}

	TextRender()->TextEx(&Cursor, Localize("Spectators"));

	if(RemainingSpectators > 0)
	{
		TextRender()->TextEx(&Cursor, ": ");
	}

	bool CommaNeeded = false;
	for(const CNetObj_PlayerInfo *pInfo : GameClient()->m_Snap.m_apInfoByName)
	{
		if(!pInfo || pInfo->m_Team != TEAM_SPECTATORS)
			continue;

		if(CommaNeeded)
		{
			TextRender()->TextEx(&Cursor, ", ");
		}

		if(Cursor.m_LineCount == Cursor.m_MaxLines && RemainingSpectators >= 2)
		{
			// This is less expensive than checking with a separate invisible
			// text cursor though we waste some space at the end of the line.
			char aRemaining[64];
			str_format(aRemaining, sizeof(aRemaining), Localize("%d others…", "Spectators"), RemainingSpectators);
			TextRender()->TextEx(&Cursor, aRemaining);
			break;
		}

		CUIRect SpectatorRect, SpectatorRectLineBreak;
		const float Margin = 1.0f;
		SpectatorRect.x = Cursor.m_X - Margin;
		SpectatorRect.y = Cursor.m_Y;

		// id, clan and name of the spectator, advanced through the given cursor
		const CGameClient::CClientData &ClientData = GameClient()->m_aClients[pInfo->m_ClientId];
		auto RenderEntryText = [&](CTextCursor *pCursor) {
			if(g_Config.m_ClShowIds)
			{
				char aClientId[16];
				GameClient()->FormatClientId(pInfo->m_ClientId, aClientId, EClientIdFormat::NO_INDENT);
				TextRender()->TextEx(pCursor, aClientId);
			}

			{
				const char *pClanName = ClientData.m_aClan;
				if(pClanName[0] != '\0')
				{
					if(GameClient()->m_aLocalIds[g_Config.m_ClDummy] >= 0 && str_comp(pClanName, GameClient()->m_aClients[GameClient()->m_aLocalIds[g_Config.m_ClDummy]].m_aClan) == 0)
					{
						TextRender()->TextColor(color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClSameClanColor)));
					}
					else
					{
						TextRender()->TextColor(ColorRGBA(0.7f, 0.7f, 0.7f));
					}

					TextRender()->TextEx(pCursor, pClanName);
					TextRender()->TextEx(pCursor, " ");

					TextRender()->TextColor(TextRender()->DefaultTextColor());
				}
			}

			if(ClientData.m_AuthLevel)
			{
				TextRender()->TextColor(color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClAuthedPlayerColor)));
			}

			TextRender()->TextEx(pCursor, ClientData.m_aName);
			TextRender()->TextColor(TextRender()->DefaultTextColor());
		};

		if(m_MouseUnlocked)
		{
			// measure the entrys extent without rendering, so the highlight can be drawn behind the text
			CTextCursor MeasureCursor = Cursor;
			MeasureCursor.m_Flags &= ~TEXTFLAG_RENDER;
			RenderEntryText(&MeasureCursor);

			bool LineBreakDetected = false;
			SpectatorRect.h = Cursor.m_FontSize;

			// detect line breaks
			if(MeasureCursor.m_Y != SpectatorRect.y)
			{
				LineBreakDetected = true;
				SpectatorRectLineBreak.x = Spectators.x - SpectatorCut;
				SpectatorRectLineBreak.y = MeasureCursor.m_Y;
				SpectatorRectLineBreak.h = Cursor.m_FontSize;
				SpectatorRectLineBreak.w = MeasureCursor.m_X - Spectators.x + SpectatorCut + 2 * Margin;

				SpectatorRect.w = Spectators.x + Spectators.w + SpectatorCut - SpectatorRect.x;
			}
			else
			{
				SpectatorRect.w = MeasureCursor.m_X - SpectatorRect.x + 2 * Margin;
			}

			int ButtonResult = Ui()->DoButtonLogic(&m_aPlayers[pInfo->m_ClientId].m_PlayerButtonId, 0, &SpectatorRect, BUTTONFLAG_LEFT | BUTTONFLAG_RIGHT);

			if(LineBreakDetected && ButtonResult == 0)
			{
				ButtonResult = Ui()->DoButtonLogic(&m_aPlayers[pInfo->m_ClientId].m_SpectatorSecondLineButtonId, 0, &SpectatorRectLineBreak, BUTTONFLAG_LEFT | BUTTONFLAG_RIGHT);
			}
			if(ButtonResult != 0)
			{
				m_ScoreboardPopupContext.m_pScoreboard = this;
				m_ScoreboardPopupContext.m_ClientId = pInfo->m_ClientId;
				m_ScoreboardPopupContext.m_IsLocal = GameClient()->m_aLocalIds[0] == pInfo->m_ClientId ||
								     (Client()->DummyConnected() && GameClient()->m_aLocalIds[1] == pInfo->m_ClientId);
				m_ScoreboardPopupContext.m_IsSpectating = true;
				m_ScoreboardPopupContext.m_NoteInput.Set(PlayerNote(GameClient()->m_aClients[pInfo->m_ClientId].m_aName));
				m_ScoreboardPopupContext.m_SkinInput.Set(PlayerGameSkin(GameClient()->m_aClients[pInfo->m_ClientId].m_aName));

				Ui()->DoPopupMenu(&m_ScoreboardPopupContext, Ui()->MouseX(), Ui()->MouseY(), 150.0f,
					m_ScoreboardPopupContext.m_IsLocal ? 138.0f : 191.0f, &m_ScoreboardPopupContext, CScoreboardPopupContext::Render);
			}

			if(Ui()->HotItem() == &m_aPlayers[pInfo->m_ClientId].m_PlayerButtonId ||
				Ui()->HotItem() == &m_aPlayers[pInfo->m_ClientId].m_SpectatorSecondLineButtonId ||
				(Ui()->IsPopupOpen(&m_ScoreboardPopupContext) && m_ScoreboardPopupContext.m_ClientId == pInfo->m_ClientId))
			{
				// draw the highlight behind the text
				if(!LineBreakDetected)
				{
					SpectatorRect.Draw(TextRender()->DefaultTextSelectionColor(), IGraphics::CORNER_ALL, 2.5f);
				}
				else
				{
					SpectatorRect.Draw(TextRender()->DefaultTextSelectionColor(), IGraphics::CORNER_L, 2.5f);
					SpectatorRectLineBreak.Draw(TextRender()->DefaultTextSelectionColor(), IGraphics::CORNER_R, 2.5f);
				}
			}
		}

		// render the entrys text on top of the highlight
		RenderEntryText(&Cursor);

		CommaNeeded = true;
		--RemainingSpectators;
	}
}

void CScoreboard::RenderScoreboard(CUIRect Scoreboard, int Team, int CountStart, int CountEnd, CScoreboardRenderState &State, int NumPlayersForSize)
{
	dbg_assert(Team == TEAM_RED || Team == TEAM_BLUE, "Team invalid");

	const CNetObj_GameInfo *pGameInfoObj = GameClient()->m_Snap.m_pGameInfoObj;
	const CNetObj_GameData *pGameDataObj = GameClient()->m_Snap.m_pGameDataObj;
	const bool TimeScore = GameClient()->m_GameInfo.m_TimeScore;
	const bool MillisecondScore = GameClient()->m_ReceivedDDNetPlayerFinishTimes;
	const bool TrueMilliseconds = GameClient()->m_ReceivedDDNetPlayerFinishTimesMillis;
	const int NumPlayers = NumPlayersForSize >= 0 ? NumPlayersForSize : (CountEnd - CountStart);
	const bool LowScoreboardWidth = Scoreboard.w < 350.0f;

	bool Race7 = Client()->IsSixup() && pGameInfoObj && pGameInfoObj->m_GameFlags & protocol7::GAMEFLAG_RACE;

	const bool UseTime = Race7 || TimeScore || MillisecondScore;

	// calculate measurements
	float LineHeight;
	float TeeSizeMod;
	float Spacing;
	float RoundRadius;
	float FontSize;
	if(NumPlayers <= 8)
	{
		LineHeight = 30.0f;
		TeeSizeMod = 0.5f;
		Spacing = 8.0f;
		RoundRadius = 5.0f;
		FontSize = 12.0f;
	}
	else if(NumPlayers <= 12)
	{
		LineHeight = 25.0f;
		TeeSizeMod = 0.45f;
		Spacing = 2.5f;
		RoundRadius = 5.0f;
		FontSize = 12.0f;
	}
	else if(NumPlayers <= 16)
	{
		LineHeight = 20.0f;
		TeeSizeMod = 0.4f;
		Spacing = 0.0f;
		RoundRadius = 2.5f;
		FontSize = 12.0f;
	}
	else if(NumPlayers <= 24)
	{
		LineHeight = 13.5f;
		TeeSizeMod = 0.3f;
		Spacing = 0.0f;
		RoundRadius = 2.5f;
		FontSize = 10.0f;
	}
	else if(NumPlayers <= 32)
	{
		LineHeight = 10.0f;
		TeeSizeMod = 0.2f;
		Spacing = 0.0f;
		RoundRadius = 2.5f;
		FontSize = 8.0f;
	}
	else if(LowScoreboardWidth && NumPlayers <= 48)
	{
		LineHeight = 7.5f;
		TeeSizeMod = 0.125f;
		Spacing = 0.0f;
		RoundRadius = 1.0f;
		FontSize = 7.0f;
	}
	else
	{
		LineHeight = 5.0f;
		TeeSizeMod = 0.1f;
		Spacing = 0.0f;
		RoundRadius = 1.0f;
		FontSize = 5.0f;
	}

	const float ScoreOffset = Scoreboard.x + MARGIN;
	const float ScoreLength = TextRender()->TextWidth(FontSize, UseTime ? TIME_WIDTH_TEXT : "99999");
	const float TeeOffset = ScoreOffset + ScoreLength + MARGIN;
	const float TeeLength = 60.0f * TeeSizeMod;
	const float NameOffset = TeeOffset + TeeLength;
	const float CountryFlagSize = TeeSizeMod * 5.0f;
	const float CountryLength = (LineHeight - Spacing - CountryFlagSize) * 2.0f;
	constexpr float PingLength = 27.5f;
	const float PingOffset = Scoreboard.x + Scoreboard.w - PingLength - MARGIN;
	const float CountryOffset = PingOffset - CountryLength;

	float NameLength = (LowScoreboardWidth ? 90.0f : 150.0f) - TeeLength;
	const float MinMiddleGap = 5.0f; // 2.5 before and after clan
	const float AvailableMiddle = CountryOffset - NameOffset;
	if(NameLength + MinMiddleGap > AvailableMiddle)
	{
		const float Shrinkable = AvailableMiddle - MinMiddleGap;
		NameLength = std::max(0.0f, Shrinkable * 0.7f);
	}

	const float ClanOffset = NameOffset + NameLength + 2.5f;
	const float ClanLength = std::max(0.0f, CountryOffset - ClanOffset - 2.5f);

	// render headlines
	constexpr float HeadlineFontsize = 11.0f;
	CUIRect Headline;
	Scoreboard.HSplitTop(HeadlineFontsize * 2.0f, &Headline, &Scoreboard);
	const float HeadlineY = Headline.y + Headline.h / 2.0f - HeadlineFontsize / 2.0f;
	const ColorRGBA HeadlineColor = TextRender()->DefaultTextColor();
	m_HeadlineScore.Update(TextRender(), UseTime ? Localize("Time") : Localize("Score"), HeadlineFontsize);
	m_HeadlineName.Update(TextRender(), Localize("Name"), HeadlineFontsize);
	m_HeadlineClan.Update(TextRender(), Localize("Clan"), HeadlineFontsize);
	m_HeadlinePing.Update(TextRender(), Localize("Ping"), HeadlineFontsize);
	m_HeadlineScore.Render(TextRender(), vec2(ScoreOffset + ScoreLength - m_HeadlineScore.Width(), HeadlineY), HeadlineColor);
	m_HeadlineName.Render(TextRender(), vec2(NameOffset, HeadlineY), HeadlineColor);
	m_HeadlineClan.Render(TextRender(), vec2(ClanOffset + (ClanLength - m_HeadlineClan.Width()) / 2.0f, HeadlineY), HeadlineColor);
	m_HeadlinePing.Render(TextRender(), vec2(PingOffset + PingLength - m_HeadlinePing.Width(), HeadlineY), HeadlineColor);

	// render player entries
	int CountRendered = 0;
	int PrevDDTeam = -1;
	int &CurrentDDTeamSize = State.m_CurrentDDTeamSize;

	const CNetObj_PlayerInfo *apPlayers[MAX_CLIENTS];
	for(int i = 0; i < MAX_CLIENTS; i++)
		apPlayers[i] = GameClient()->m_Snap.m_apInfoByDDTeamScore[i];

	if(g_Config.m_FcScoreboardSort > 0)
	{
		struct SPlayerBlock
		{
			int m_Start;
			int m_End;
			int m_Priority;
		};

		static thread_local std::vector<SPlayerBlock> vBlocks;
		vBlocks.clear();
		for(int i = 0; i < MAX_CLIENTS;)
		{
			if(apPlayers[i] == nullptr)
			{
				i++;
				continue;
			}

			const int DDTeam = GameClient()->m_Teams.Team(apPlayers[i]->m_ClientId);
			int End = i + 1;
			while(DDTeam != TEAM_FLOCK && End < MAX_CLIENTS && apPlayers[End] != nullptr &&
				GameClient()->m_Teams.Team(apPlayers[End]->m_ClientId) == DDTeam)
				End++;

			int Priority = 2;
			for(int j = i; j < End; j++)
			{
				const int ClientId = apPlayers[j]->m_ClientId;
				const bool Friend = ClientId >= 0 && ClientId < MAX_CLIENTS &&
					(GameClient()->m_aClients[ClientId].m_Friend || GameClient()->m_HeartList.IsFriend(ClientId));
				int PlayerPriority = 1;
				if(Friend)
					PlayerPriority = 0;
				else if(g_Config.m_FcScoreboardSort >= 2 && g_Config.m_TcWarList && GameClient()->m_WarList.GetAnyWar(ClientId))
					PlayerPriority = 2;
				Priority = minimum(Priority, PlayerPriority);
			}

			vBlocks.push_back({i, End, Priority});
			i = End;
		}

		std::stable_sort(vBlocks.begin(), vBlocks.end(), [](const SPlayerBlock &Left, const SPlayerBlock &Right) { return Left.m_Priority < Right.m_Priority; });

		int Out = 0;
		for(const SPlayerBlock &Block : vBlocks)
		{
			for(int j = Block.m_Start; j < Block.m_End; j++)
				apPlayers[Out++] = GameClient()->m_Snap.m_apInfoByDDTeamScore[j];
		}
		while(Out < MAX_CLIENTS)
			apPlayers[Out++] = nullptr;
	}

	char aBuf[64];
	int MaxTeamSize = GameClient()->MaxTeamSize();

	for(int RenderDead = 0; RenderDead < 2; RenderDead++)
	{
		for(int i = 0; i < MAX_CLIENTS; i++)
		{
			// make sure that we render the correct team
			const CNetObj_PlayerInfo *pInfo = apPlayers[i];
			if(!pInfo || pInfo->m_Team != Team)
				continue;
			bool IsDead = Client()->m_TranslationContext.m_aClients[pInfo->m_ClientId].m_PlayerFlags7 & protocol7::PLAYERFLAG_DEAD;
			if(!RenderDead && IsDead)
				continue;
			if(RenderDead && !IsDead)
				continue;
			if(CountRendered++ < CountStart)
				continue;

			int DDTeam = GameClient()->m_Teams.Team(pInfo->m_ClientId);
			int NextDDTeam = 0;

			ColorRGBA TextColor = TextRender()->DefaultTextColor();
			TextColor.a = RenderDead ? 0.5f : 1.0f;
			TextRender()->TextColor(TextColor);

			for(int j = i + 1; j < MAX_CLIENTS; j++)
			{
				const CNetObj_PlayerInfo *pInfoNext = apPlayers[j];
				if(!pInfoNext || pInfoNext->m_Team != Team)
					continue;

				NextDDTeam = GameClient()->m_Teams.Team(pInfoNext->m_ClientId);
				break;
			}

			if(PrevDDTeam == -1)
			{
				for(int j = i - 1; j >= 0; j--)
				{
					const CNetObj_PlayerInfo *pInfoPrev = apPlayers[j];
					if(!pInfoPrev || pInfoPrev->m_Team != Team)
						continue;

					PrevDDTeam = GameClient()->m_Teams.Team(pInfoPrev->m_ClientId);
					break;
				}
			}

			CUIRect RowAndSpacing, Row;
			Scoreboard.HSplitTop(LineHeight + Spacing, &RowAndSpacing, &Scoreboard);
			RowAndSpacing.HSplitTop(LineHeight, &Row, nullptr);
			const float TextY = Row.y + (Row.h - FontSize) / 2.0f;

			// team background
			if(DDTeam != TEAM_FLOCK)
			{
				const ColorRGBA Color = GameClient()->GetDDTeamColor(DDTeam).WithAlpha(0.5f);
				int TeamRectCorners = 0;
				if(PrevDDTeam != DDTeam)
				{
					TeamRectCorners |= IGraphics::CORNER_T;
					State.m_TeamStartX = Row.x;
					State.m_TeamStartY = Row.y;
				}
				if(NextDDTeam != DDTeam)
					TeamRectCorners |= IGraphics::CORNER_B;
				if(g_Config.m_FcScoreboardGradientTeams)
				{
					const ColorRGBA FadeColor = Color.WithAlpha(0.1f);
					Graphics()->DrawRect4(RowAndSpacing.x, RowAndSpacing.y, RowAndSpacing.w, RowAndSpacing.h, Color, FadeColor, Color, FadeColor, TeamRectCorners, RoundRadius);
				}
				else
				{
					RowAndSpacing.Draw(Color, TeamRectCorners, RoundRadius);
				}
				CurrentDDTeamSize++;

				if(NextDDTeam != DDTeam)
				{
					const float TeamFontSize = FontSize / 1.5f;

					if(NumPlayers > 8)
					{
						if(DDTeam == GameClient()->m_Teams.TeamSuper())
							str_copy(aBuf, Localize("Super"));
						else if(CurrentDDTeamSize <= 1)
							str_format(aBuf, sizeof(aBuf), "%d", DDTeam);
						else
							str_format(aBuf, sizeof(aBuf), Localize("%d\n(%d/%d)", "Team and size"), DDTeam, CurrentDDTeamSize, MaxTeamSize);
						TextRender()->Text(State.m_TeamStartX, std::max(State.m_TeamStartY + Row.h / 2.0f - TeamFontSize, State.m_TeamStartY + 1.5f /* padding top */), TeamFontSize, aBuf);
					}
					else
					{
						if(DDTeam == GameClient()->m_Teams.TeamSuper())
							str_copy(aBuf, Localize("Super"));
						else if(CurrentDDTeamSize > 1)
							str_format(aBuf, sizeof(aBuf), Localize("Team %d (%d/%d)"), DDTeam, CurrentDDTeamSize, MaxTeamSize);
						else
							str_format(aBuf, sizeof(aBuf), Localize("Team %d"), DDTeam);
						TextRender()->Text(Row.x + Row.w / 2.0f - TextRender()->TextWidth(TeamFontSize, aBuf) / 2.0f + 5.0f, Row.y + Row.h, TeamFontSize, aBuf);
					}

					CurrentDDTeamSize = 0;
				}
			}
			PrevDDTeam = DDTeam;

			// background so it's easy to find the local player or the followed one in spectator mode
			if((!GameClient()->m_Snap.m_SpecInfo.m_Active && pInfo->m_Local) ||
				(GameClient()->m_Snap.m_SpecInfo.m_SpectatorId == SPEC_FREEVIEW && pInfo->m_Local) ||
				(GameClient()->m_Snap.m_SpecInfo.m_Active && pInfo->m_ClientId == GameClient()->m_Snap.m_SpecInfo.m_SpectatorId))
			{
				Row.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.25f), IGraphics::CORNER_ALL, RoundRadius);
			}

			const CGameClient::CClientData &ClientData = GameClient()->m_aClients[pInfo->m_ClientId];
			CPlayerElement &Player = m_aPlayers[pInfo->m_ClientId];

			if(m_MouseUnlocked)
			{
				const int ButtonResult = Ui()->DoButtonLogic(&Player.m_PlayerButtonId, 0, &Row, BUTTONFLAG_LEFT | BUTTONFLAG_RIGHT);
				if(ButtonResult != 0)
				{
					m_ScoreboardPopupContext.m_pScoreboard = this;
					m_ScoreboardPopupContext.m_ClientId = pInfo->m_ClientId;
					m_ScoreboardPopupContext.m_IsLocal = GameClient()->m_aLocalIds[0] == pInfo->m_ClientId ||
									     (Client()->DummyConnected() && GameClient()->m_aLocalIds[1] == pInfo->m_ClientId);
					m_ScoreboardPopupContext.m_IsSpectating = false;
					m_ScoreboardPopupContext.m_NoteInput.Set(PlayerNote(ClientData.m_aName));
					m_ScoreboardPopupContext.m_SkinInput.Set(PlayerGameSkin(ClientData.m_aName));

					Ui()->DoPopupMenu(&m_ScoreboardPopupContext, Ui()->MouseX(), Ui()->MouseY(), m_ScoreboardPopupContext.m_IsLocal ? 150.0f : 190.0f,
						m_ScoreboardPopupContext.m_IsLocal ? 168.0f : 258.0f, &m_ScoreboardPopupContext, CScoreboardPopupContext::Render);
				}

				if(Ui()->HotItem() == &Player.m_PlayerButtonId ||
					Ui()->HotItem() == &Player.m_TimeTooltipId ||
					(Ui()->IsPopupOpen(&m_ScoreboardPopupContext) && m_ScoreboardPopupContext.m_ClientId == pInfo->m_ClientId))
				{
					Row.Draw(ColorRGBA(0.7f, 0.7f, 0.7f, 0.7f), IGraphics::CORNER_ALL, RoundRadius);
				}
			}

			// score
			CUIRect ScorePosition;
			ScorePosition.x = ScoreOffset;
			ScorePosition.w = ScoreLength;
			ScorePosition.y = Row.y;
			ScorePosition.h = Row.h;

			auto DoMillisecondTooltip = [&](const CUIRect *pRect, int64_t TimeInMillis, float WidthHint) {
				if(m_MouseUnlocked && pRect->Inside(Ui()->MousePos()))
				{
					Ui()->SetHotItem(&Player.m_TimeTooltipId);
					str_time(TimeInMillis / 10, ETimeFormat::HOURS_CENTISECS, Player.m_aTimeTooltip, sizeof(Player.m_aTimeTooltip));
					Ui()->DoToolTip({&Player.m_TimeTooltipId,
						*pRect,
						Player.m_aTimeTooltip,
						WidthHint * 1.5f,
						FontSize,
						true});
				}
			};
			constexpr int SecondsPerHour = 60 * 60;

			if(Race7)
			{
				Ui()->RenderTime(ScorePosition, FontSize, pInfo->m_Score / 1000, pInfo->m_Score == protocol7::FinishTime::NOT_FINISHED, pInfo->m_Score % 1000, true,
					Player.m_Score, Player.m_ScoreMillis, TextColor);
				if(pInfo->m_Score / 1000 >= SecondsPerHour)
				{
					DoMillisecondTooltip(&ScorePosition, time_milliseconds_from_seconds(pInfo->m_Score / 1000.0f), Player.m_Score.Width());
				}
			}
			else if(MillisecondScore)
			{
				Ui()->RenderTime(ScorePosition, FontSize, ClientData.m_FinishTimeSeconds, ClientData.m_FinishTimeSeconds == FinishTime::NOT_FINISHED_MILLIS, ClientData.m_FinishTimeMillis, TrueMilliseconds,
					Player.m_Score, Player.m_ScoreMillis, TextColor);
				if(ClientData.m_FinishTimeSeconds >= SecondsPerHour)
				{
					DoMillisecondTooltip(&ScorePosition, static_cast<int64_t>(ClientData.m_FinishTimeSeconds) * 1000 + ClientData.m_FinishTimeMillis, Player.m_Score.Width());
				}
			}
			else if(TimeScore)
			{
				Ui()->RenderTime(ScorePosition, FontSize, pInfo->m_Score, pInfo->m_Score == FinishTime::NOT_FINISHED_TIMESCORE, -1, false,
					Player.m_Score, Player.m_ScoreMillis, TextColor);
			}
			else
			{
				str_format(aBuf, sizeof(aBuf), "%d", std::clamp(pInfo->m_Score, -999, 99999));
				Player.m_Score.Update(TextRender(), aBuf, FontSize);
				Player.m_Score.Render(TextRender(), vec2(ScoreOffset + ScoreLength - Player.m_Score.Width(), TextY), TextColor);
			}

			// CTF flag
			if(pGameInfoObj && (pGameInfoObj->m_GameFlags & GAMEFLAG_FLAGS) &&
				pGameDataObj && (pGameDataObj->m_FlagCarrierRed == pInfo->m_ClientId || pGameDataObj->m_FlagCarrierBlue == pInfo->m_ClientId))
			{
				Graphics()->TextureSet(pGameDataObj->m_FlagCarrierBlue == pInfo->m_ClientId ? GameClient()->m_GameSkin.m_SpriteFlagBlue : GameClient()->m_GameSkin.m_SpriteFlagRed);
				Graphics()->QuadsBegin();
				Graphics()->QuadsSetSubset(1.0f, 0.0f, 0.0f, 1.0f);
				IGraphics::CQuadItem QuadItem(TeeOffset, Row.y - 2.5f - Spacing / 2.0f, Row.h / 2.0f, Row.h);
				Graphics()->QuadsDrawTL(&QuadItem, 1);
				Graphics()->QuadsEnd();
			}

			// skin
			if(RenderDead)
			{
				Graphics()->TextureSet(m_DeadTeeTexture);
				Graphics()->QuadsBegin();
				if(GameClient()->IsTeamPlay())
				{
					Graphics()->SetColor(GameClient()->m_Skins7.GetTeamColor(true, 0, GameClient()->m_aClients[pInfo->m_ClientId].m_Team, protocol7::SKINPART_BODY));
				}
				CTeeRenderInfo TeeInfo = GameClient()->m_aClients[pInfo->m_ClientId].m_RenderInfo;
				TeeInfo.m_Size *= TeeSizeMod;
				IGraphics::CQuadItem QuadItem(TeeOffset, Row.y, TeeInfo.m_Size, TeeInfo.m_Size);
				Graphics()->QuadsDrawTL(&QuadItem, 1);
				Graphics()->QuadsEnd();
			}
			else
			{
				CTeeRenderInfo TeeInfo = ClientData.m_RenderInfo;
				TeeInfo.m_Size *= TeeSizeMod;
				RenderTools()->RenderIdleTeeAtCenter(&TeeInfo, vec2(TeeOffset + TeeLength / 2, Row.y + Row.h / 2.0f));

				if(m_MouseUnlocked)
				{
					const CUIRect SkinRect = {TeeOffset, Row.y, TeeLength, Row.h};
					Ui()->DoToolTip(&m_aPlayers[pInfo->m_ClientId].m_PlayerButtonId, &SkinRect, ClientData.m_aSkinName);
				}
			}

			// name
			{
				const bool ShowIds = g_Config.m_ClShowIds;
				if(ShowIds)
				{
					char aClientId[16];
					GameClient()->FormatClientId(pInfo->m_ClientId, aClientId, EClientIdFormat::INDENT_AUTO);
					str_copy(aBuf, aClientId);
					str_append(aBuf, ClientData.m_aName);
				}
				else
				{
					str_copy(aBuf, ClientData.m_aName);
				}
				ColorRGBA NameColor = TextColor;
				if(ClientData.m_AuthLevel)
				{
					NameColor = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClAuthedPlayerColor));
				}
				// TClient
				float NameTextOffset = NameOffset;

				if(g_Config.m_FcCustomClients && g_Config.m_FcCustomClientsScoreboard &&
					pInfo->m_ClientId >= 0 && pInfo->m_ClientId < MAX_CLIENTS)
				{
					const int CustomClient = GameClient()->m_aClients[pInfo->m_ClientId].m_CustomClient;
					if(CustomClient != CUSTOM_CLIENT_NONE &&
						(g_Config.m_FcCustomClientsOwn || pInfo->m_ClientId != GameClient()->m_Snap.m_LocalClientId))
					{
						const IGraphics::CTextureHandle Icon = GameClient()->CustomClientIcons().Texture(CustomClient);
						if(Icon.IsValid())
						{
							const float IconSize = std::min(CUSTOM_CLIENT_SCOREBOARD_ICON_SIZE * FontSize / CUSTOM_CLIENT_SCOREBOARD_FONT_SIZE, LineHeight - Spacing);
							const float IconY = Row.y + (Row.h - IconSize) / 2.0f;
							CustomClientRenderIcon(Graphics(), Icon, vec2(NameTextOffset, IconY), IconSize, TextColor.a);
							NameTextOffset += CustomClientIconWidth(IconSize);
						}
					}
				}
				const bool Muted = pInfo->m_ClientId >= 0 && (GameClient()->m_aClients[pInfo->m_ClientId].m_Foe || GameClient()->m_aClients[pInfo->m_ClientId].m_ChatIgnore);
				if(Muted)
				{
					TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
					Player.m_MuteMark.Update(TextRender(), FontIcon::COMMENT_SLASH, FontSize);
					TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
					Player.m_MuteMark.Render(TextRender(), vec2(NameTextOffset, TextY), NameColor);
					NameTextOffset += Player.m_MuteMark.Width();
				}

				CTextCursor Cursor;
				Cursor.SetPosition(vec2(NameTextOffset, TextY));
				Cursor.m_FontSize = FontSize;
				Cursor.m_LineWidth = std::max(NameLength - (NameTextOffset - NameOffset), 0.0f);
				Cursor.m_Flags |= TEXTFLAG_ELLIPSIS_AT_END;

				if(pInfo->m_ClientId >= 0 && pInfo->m_ClientId < MAX_CLIENTS && GameClient()->m_HeartList.IsFriend(pInfo->m_ClientId))
					TextRender()->TextColor(GameClient()->m_HeartList.GetFriendColor(pInfo->m_ClientId).WithAlpha(TextColor.a));
				else if(pInfo->m_ClientId >= 0 && g_Config.m_TcWarList && g_Config.m_TcWarListScoreboard && GameClient()->m_WarList.GetAnyWar(pInfo->m_ClientId))
					TextRender()->TextColor(GameClient()->m_WarList.GetNameplateColor(pInfo->m_ClientId));
				else if(pInfo->m_ClientId >= 0 && !ShowIds && g_Config.m_FcNameplateGradient)
				{
					const float Phase = CBcGradient::AnimatePhase(Client()->GlobalTime());
					const std::vector<STextColorSplit> vGradientSplits = CBcGradient::BuildAnimatedTextSplits(ClientData.m_aName, pInfo->m_ClientId, GameClient(), Phase);
					for(const STextColorSplit &Split : vGradientSplits)
						Cursor.m_vColorSplits.emplace_back(Cursor.m_CharCount + Split.m_CharIndex, Split.m_Length, Split.m_Color);
					TextRender()->TextColor(1.0f, 1.0f, 1.0f, TextColor.a);
				}
				else
					TextRender()->TextColor(NameColor);

				TextRender()->TextEx(&Cursor, ShowIds ? aBuf : ClientData.m_aName);
				Cursor.m_vColorSplits.clear();

				const char *pNote = PlayerNote(ClientData.m_aName);
				if(pNote[0] != '\0' && Cursor.m_X + 4.0f < NameOffset + NameLength)
				{
					Cursor.m_X += 4.0f;
					Cursor.m_LineWidth = NameOffset + NameLength - Cursor.m_X;
					TextRender()->TextColor(ColorRGBA(0.6f, 0.85f, 0.95f, TextColor.a));
					TextRender()->TextEx(&Cursor, pNote);
					TextRender()->TextColor(NameColor);
				}

				// ready / watching
				if(Client()->IsSixup() && Client()->m_TranslationContext.m_aClients[pInfo->m_ClientId].m_PlayerFlags7 & protocol7::PLAYERFLAG_READY)
				{
					Player.m_ReadyMark.Update(TextRender(), "✓", FontSize);
					Player.m_ReadyMark.Render(TextRender(), vec2(NameTextOffset + Player.m_Name.Width(), TextY), ColorRGBA(0.1f, 1.0f, 0.1f, TextColor.a));
				}
			}

			// clan
			{
				ColorRGBA ClanColor = TextColor;
				if(GameClient()->m_aLocalIds[g_Config.m_ClDummy] >= 0 && str_comp(ClientData.m_aClan, GameClient()->m_aClients[GameClient()->m_aLocalIds[g_Config.m_ClDummy]].m_aClan) == 0)
				{
					ClanColor = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClSameClanColor));
				}
				// TClient
				if(pInfo->m_ClientId >= 0 && g_Config.m_TcWarList && g_Config.m_TcWarListScoreboard && GameClient()->m_WarList.GetAnyWar(pInfo->m_ClientId))
				{
					ClanColor = GameClient()->m_WarList.GetClanColor(pInfo->m_ClientId);
				}

				CTextCursor Cursor;
				Cursor.SetPosition(vec2(ClanOffset + (ClanLength - minimum(TextRender()->TextWidth(FontSize, ClientData.m_aClan), ClanLength)) / 2.0f, Row.y + (Row.h - FontSize) / 2.0f));
				Cursor.m_FontSize = FontSize;
				Cursor.m_Flags |= TEXTFLAG_ELLIPSIS_AT_END;
				Cursor.m_LineWidth = ClanLength;

				if(pInfo->m_ClientId >= 0 && g_Config.m_FcNameplateGradientClan)
				{
					const bool WarColored = g_Config.m_TcWarList && g_Config.m_TcWarListScoreboard && GameClient()->m_WarList.GetAnyWar(pInfo->m_ClientId);
					if(!WarColored)
					{
						const float Phase = CBcGradient::AnimatePhase(Client()->GlobalTime());
						Cursor.m_vColorSplits = CBcGradient::BuildAnimatedTextSplits(ClientData.m_aClan, pInfo->m_ClientId, GameClient(), Phase);
						TextRender()->TextColor(1.0f, 1.0f, 1.0f, TextColor.a);
					}
				}
				TextRender()->TextEx(&Cursor, ClientData.m_aClan);
				Cursor.m_vColorSplits.clear();
			}

			// country flag
			GameClient()->m_CountryFlags.Render(ClientData.m_Country, ColorRGBA(1.0f, 1.0f, 1.0f, 0.5f),
				CountryOffset, Row.y + (Spacing + CountryFlagSize) / 2.0f, CountryLength, Row.h - Spacing - CountryFlagSize);

			// ping
			ColorRGBA PingColor = g_Config.m_ClEnablePingColor ? CRenderTools::GetPingTextColor(pInfo->m_Latency) : TextRender()->DefaultTextColor();
			str_format(aBuf, sizeof(aBuf), "%d", std::clamp(pInfo->m_Latency, 0, 999));
			Player.m_Ping.Update(TextRender(), aBuf, FontSize);
			Player.m_Ping.Render(TextRender(), vec2(PingOffset + PingLength - Player.m_Ping.Width(), TextY), PingColor);
			TextRender()->TextColor(TextRender()->DefaultTextColor());

			if(CountRendered == CountEnd)
				break;
		}
		if(CountRendered == CountEnd)
			break;
	}
}

void CScoreboard::RenderRecordingNotification(float x)
{
	char aBuf[512] = "";

	const auto &&AppendRecorderInfo = [&](int Recorder, const char *pName) {
		if(GameClient()->DemoRecorder(Recorder)->IsRecording())
		{
			char aTime[32];
			str_time((int64_t)GameClient()->DemoRecorder(Recorder)->Length() * 100, ETimeFormat::HOURS, aTime, sizeof(aTime));
			str_append(aBuf, pName);
			str_append(aBuf, " ");
			str_append(aBuf, aTime);
			str_append(aBuf, "  ");
		}
	};

	AppendRecorderInfo(RECORDER_MANUAL, Localize("Manual"));
	AppendRecorderInfo(RECORDER_RACE, Localize("Race"));
	AppendRecorderInfo(RECORDER_AUTO, Localize("Auto"));
	AppendRecorderInfo(RECORDER_REPLAYS, Localize("Replay"));

	if(aBuf[0] == '\0')
		return;

	constexpr float FontSize = 10.0f;
	constexpr float CircleSize = 10.0f;
	constexpr float Gap = 5.0f;

	CUIRect Rect = {x, 0.0f, TextRender()->TextWidth(FontSize, aBuf) + 30.0f, 25.0f};
	Rect.Draw(ColorRGBA(0.0f, 0.0f, 0.0f, 0.4f), IGraphics::CORNER_B, ROUNDING);
	Rect.VSplitLeft(CircleSize, nullptr, &Rect);
	Rect.VSplitRight(Gap, &Rect, nullptr);

	CUIRect Circle;
	Rect.VSplitLeft(CircleSize, &Circle, &Rect);
	Circle.HMargin((Circle.h - Circle.w) / 2.0f, &Circle);
	Circle.Draw(ColorRGBA(1.0f, 0.0f, 0.0f, 1.0f), IGraphics::CORNER_ALL, Circle.h / 2.0f);

	Rect.VSplitLeft(Gap, nullptr, &Rect);
	Ui()->DoLabel(&Rect, aBuf, FontSize, TEXTALIGN_ML);
}

void CScoreboard::OnRender()
{
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;

	if(!IsActive())
	{
		// lock mouse if scoreboard was opened by being dead or game pause
		if(m_MouseUnlocked)
		{
			LockMouse();
		}
		return;
	}

	if(!GameClient()->m_Menus.IsActive() && !GameClient()->m_Chat.IsActive())
	{
		Ui()->StartCheck();
		Ui()->Update();
	}

	// if the score board is active, then we should clear the motd message as well
	if(GameClient()->m_Motd.IsActive())
		GameClient()->m_Motd.Clear();

	const CUIRect Screen = *Ui()->Screen();
	Ui()->MapScreen();

	const CNetObj_GameInfo *pGameInfoObj = GameClient()->m_Snap.m_pGameInfoObj;
	const bool Teams = GameClient()->IsTeamPlay();
	const auto &aTeamSize = GameClient()->m_Snap.m_aTeamSize;
	const int NumPlayers = Teams ? std::max(aTeamSize[TEAM_RED], aTeamSize[TEAM_BLUE]) : aTeamSize[TEAM_RED];

	const float ScoreboardSmallWidth = 375.0f + 10.0f;
	constexpr float ScoreboardSpacing = 5.0f;
	const float ScoreboardWidth = !Teams && NumPlayers <= 16 ? ScoreboardSmallWidth : 750.0f;
	const float TitleHeight = 30.0f;

	CUIRect Scoreboard = {(Screen.w - ScoreboardWidth) / 2.0f, 75.0f, ScoreboardWidth, 355.0f + TitleHeight};
	CScoreboardRenderState RenderState{};


	if(Teams)
	{
		const char *pRedTeamName = GetTeamName(TEAM_RED);
		const char *pBlueTeamName = GetTeamName(TEAM_BLUE);

		// Game over title
		const CNetObj_GameData *pGameDataObj = GameClient()->m_Snap.m_pGameDataObj;
		if((pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_GAMEOVER) && pGameDataObj)
		{
			char aTitle[256];
			if(pGameDataObj->m_TeamscoreRed > pGameDataObj->m_TeamscoreBlue)
			{
				TextRender()->TextColor(TEAM_RED_TITLE_COLOR);
				if(pRedTeamName == nullptr)
				{
					str_copy(aTitle, Localize("Red team wins!"));
				}
				else
				{
					str_format(aTitle, sizeof(aTitle), Localize("%s wins!"), pRedTeamName);
				}
			}
			else if(pGameDataObj->m_TeamscoreBlue > pGameDataObj->m_TeamscoreRed)
			{
				TextRender()->TextColor(TEAM_BLUE_TITLE_COLOR);
				if(pBlueTeamName == nullptr)
				{
					str_copy(aTitle, Localize("Blue team wins!"));
				}
				else
				{
					str_format(aTitle, sizeof(aTitle), Localize("%s wins!"), pBlueTeamName);
				}
			}
			else
			{
				TextRender()->TextColor(ColorRGBA(0.91f, 0.78f, 0.33f, 1.0f));
				str_copy(aTitle, Localize("Draw!"));
			}

			const float TitleFontSize = 36.0f;
			CUIRect GameOverTitle = {Scoreboard.x, Scoreboard.y - TitleFontSize - 6.0f, Scoreboard.w, TitleFontSize};
			Ui()->DoLabel(&GameOverTitle, aTitle, TitleFontSize, TEXTALIGN_MC);
			TextRender()->TextColor(TextRender()->DefaultTextColor());
		}

		CUIRect RedScoreboard, BlueScoreboard, RedTitle, BlueTitle;
		Scoreboard.VSplitMid(&RedScoreboard, &BlueScoreboard, ROUNDING);
		RedScoreboard.HSplitTop(TitleHeight, &RedTitle, &RedScoreboard);
		BlueScoreboard.HSplitTop(TitleHeight, &BlueTitle, &BlueScoreboard);

		if(g_Config.m_FcScoreboardGradientTeams)
		{
			const ColorRGBA RedColor = TEAM_RED_TITLE_COLOR.WithAlpha(0.5f);
			const ColorRGBA BlueColor = TEAM_BLUE_TITLE_COLOR.WithAlpha(0.5f);
			Graphics()->DrawRect4(RedTitle.x, RedTitle.y, RedTitle.w, RedTitle.h, RedColor, RedColor, RedColor.WithAlpha(0.1f), RedColor.WithAlpha(0.1f), IGraphics::CORNER_T, ROUNDING);
			Graphics()->DrawRect4(BlueTitle.x, BlueTitle.y, BlueTitle.w, BlueTitle.h, BlueColor, BlueColor, BlueColor.WithAlpha(0.1f), BlueColor.WithAlpha(0.1f), IGraphics::CORNER_T, ROUNDING);
		}
		else
		{
			RedTitle.Draw(TEAM_RED_TITLE_COLOR.WithAlpha(0.5f), IGraphics::CORNER_T, ROUNDING);
			BlueTitle.Draw(TEAM_BLUE_TITLE_COLOR.WithAlpha(0.5f), IGraphics::CORNER_T, ROUNDING);
		}
		RedScoreboard.Draw(BACKGROUND_COLOR, IGraphics::CORNER_B, ROUNDING);
		BlueScoreboard.Draw(BACKGROUND_COLOR, IGraphics::CORNER_B, ROUNDING);

		RenderTitleBar(RedTitle, TEAM_RED, pRedTeamName == nullptr ? Localize("Red team") : pRedTeamName);
		RenderTitleBar(BlueTitle, TEAM_BLUE, pBlueTeamName == nullptr ? Localize("Blue team") : pBlueTeamName);

		auto RenderTeamScoreboard = [&](CUIRect TeamScoreboard, int Team, int TeamSize) {
			if(TeamSize <= 64)
			{
				RenderScoreboard(TeamScoreboard, Team, 0, TeamSize, RenderState);
			}
			else
			{
				const int FirstColumnSize = 64;
				CUIRect LeftColumn, RightColumn;
				TeamScoreboard.VSplitMid(&LeftColumn, &RightColumn, 2.5f);

				RenderScoreboard(LeftColumn, Team, 0, FirstColumnSize, RenderState, FirstColumnSize);
				RenderScoreboard(RightColumn, Team, FirstColumnSize, TeamSize, RenderState, FirstColumnSize);
			}
		};

		RenderTeamScoreboard(RedScoreboard, TEAM_RED, aTeamSize[TEAM_RED]);
		RenderTeamScoreboard(BlueScoreboard, TEAM_BLUE, aTeamSize[TEAM_BLUE]);
	}
	else
	{
		Scoreboard.Draw(BACKGROUND_COLOR, IGraphics::CORNER_ALL, ROUNDING);

		const char *pTitle;
		if(pGameInfoObj && (pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_GAMEOVER))
		{
			pTitle = Localize("Game over");
		}
		else
		{
			pTitle = GameClient()->Map()->BaseName();
		}

		CUIRect Title;
		Scoreboard.HSplitTop(TitleHeight, &Title, &Scoreboard);
		RenderTitleBar(Title, TEAM_GAME, pTitle);

		if(NumPlayers <= 16)
		{
			RenderScoreboard(Scoreboard, TEAM_GAME, 0, NumPlayers, RenderState);
		}
		else if(NumPlayers <= 64)
		{
			int PlayersPerSide;
			if(NumPlayers <= 24)
				PlayersPerSide = 12;
			else if(NumPlayers <= 32)
				PlayersPerSide = 16;
			else if(NumPlayers <= 48)
				PlayersPerSide = 24;
			else
				PlayersPerSide = 32;

			CUIRect LeftScoreboard, RightScoreboard;
			Scoreboard.VSplitMid(&LeftScoreboard, &RightScoreboard);
			RenderScoreboard(LeftScoreboard, TEAM_GAME, 0, PlayersPerSide, RenderState);
			RenderScoreboard(RightScoreboard, TEAM_GAME, PlayersPerSide, 2 * PlayersPerSide, RenderState);
		}
		else
		{
			const int NumColumns = 3;
			const int PlayersPerColumn = std::ceil(128.0f / NumColumns);
			CUIRect RemainingScoreboard = Scoreboard;
			for(int i = 0; i < NumColumns; ++i)
			{
				CUIRect Column;
				RemainingScoreboard.VSplitLeft(Scoreboard.w / NumColumns, &Column, &RemainingScoreboard);
				RenderScoreboard(Column, TEAM_GAME, i * PlayersPerColumn, (i + 1) * PlayersPerColumn, RenderState);
			}
		}
	}

	CUIRect Spectators = {(Screen.w - ScoreboardSmallWidth) / 2.0f, Scoreboard.y + Scoreboard.h + ScoreboardSpacing, ScoreboardSmallWidth, 100.0f};
	if(pGameInfoObj && (pGameInfoObj->m_ScoreLimit || pGameInfoObj->m_TimeLimit || (pGameInfoObj->m_RoundNum && pGameInfoObj->m_RoundCurrent)))
	{
		CUIRect Goals;
		Spectators.HSplitTop(25.0f, &Goals, &Spectators);
		Spectators.HSplitTop(5.0f, nullptr, &Spectators);
		RenderGoals(Goals);
	}
	RenderSpectators(Spectators);

	RenderRecordingNotification((Screen.w / 7) * 4 + 10);

	if(!Ui()->IsPopupOpen(&m_ScoreboardPopupContext))
	{
		if(m_NotesDirty)
		{
			SaveNotes();
			m_NotesDirty = false;
		}
		if(m_SkinsDirty)
		{
			SaveSkins();
			m_SkinsDirty = false;
		}
		if(m_AuraDirty)
		{
			SaveAura();
			m_AuraDirty = false;
		}
	}

	if(!GameClient()->m_Menus.IsActive() && !GameClient()->m_Chat.IsActive())
	{
		Ui()->RenderPopupMenus();

		if(m_MouseUnlocked)
			RenderTools()->RenderCursor(Ui()->MousePos(), 24.0f);

		Ui()->FinishCheck();
	}
}

bool CScoreboard::IsActive() const
{
	// if statboard is active don't show scoreboard
	if(GameClient()->m_Statboard.IsActive())
		return false;

	if(m_Active)
		return true;

	const CNetObj_GameInfo *pGameInfoObj = GameClient()->m_Snap.m_pGameInfoObj;
	if(GameClient()->m_Snap.m_pLocalInfo && !GameClient()->m_Snap.m_SpecInfo.m_Active)
	{
		// we are not a spectator, check if we are dead and the game isn't paused
		if(!GameClient()->m_Snap.m_pLocalCharacter && g_Config.m_ClScoreboardOnDeath &&
			!(pGameInfoObj && pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_PAUSED))
			return true;
	}

	// if the game is over
	if(pGameInfoObj && pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_GAMEOVER)
		return true;

	return false;
}

const char *CScoreboard::GetTeamName(int Team) const
{
	dbg_assert(Team == TEAM_RED || Team == TEAM_BLUE, "Team invalid");

	int ClanPlayers = 0;
	const char *pClanName = nullptr;
	for(const CNetObj_PlayerInfo *pInfo : GameClient()->m_Snap.m_apInfoByScore)
	{
		if(!pInfo || pInfo->m_Team != Team)
			continue;

		if(!pClanName)
		{
			pClanName = GameClient()->m_aClients[pInfo->m_ClientId].m_aClan;
			ClanPlayers++;
		}
		else
		{
			if(str_comp(GameClient()->m_aClients[pInfo->m_ClientId].m_aClan, pClanName) == 0)
				ClanPlayers++;
			else
				return nullptr;
		}
	}

	if(ClanPlayers > 1 && pClanName[0] != '\0')
		return pClanName;
	else
		return nullptr;
}

CUi::EPopupMenuFunctionResult CScoreboard::CScoreboardPopupContext::Render(void *pContext, CUIRect View, bool Active)
{
	CScoreboardPopupContext *pPopupContext = static_cast<CScoreboardPopupContext *>(pContext);
	CScoreboard *pScoreboard = pPopupContext->m_pScoreboard;
	CUi *pUi = pPopupContext->m_pScoreboard->Ui();

	CGameClient::CClientData &Client = pScoreboard->GameClient()->m_aClients[pPopupContext->m_ClientId];

	if(!Client.m_Active)
		return CUi::POPUP_CLOSE_CURRENT;

	constexpr float Margin = 5.0f;
	constexpr float ItemSpacing = 2.0f;
	constexpr float FontSize = 12.0f;
	constexpr float ButtonSize = 17.5f;

	View.Margin(Margin, &View);

	CUIRect Label, Container, Action;

	View.HSplitTop(FontSize, &Label, &View);
	pUi->DoLabel(&Label, Client.m_aName, FontSize, TEXTALIGN_ML);

	if(!pPopupContext->m_IsLocal)
	{
		constexpr int ActionsNum = 3;
		constexpr float ActionSize = 25.0f;
		const float ActionSpacing = (View.w - (ActionsNum * ActionSize)) / 2;
		const int ActionCorners = IGraphics::CORNER_ALL;

		// row 1: friend / mute / emoticons
		View.HSplitTop(ItemSpacing * 2, nullptr, &View);
		View.HSplitTop(ActionSize, &Container, &View);

		Container.VSplitLeft(ActionSize, &Action, &Container);

		ColorRGBA FriendActionColor = Client.m_Friend ? ColorRGBA(0.95f, 0.3f, 0.3f, 0.85f * pUi->ButtonColorMul(&pPopupContext->m_FriendAction)) :
								ColorRGBA(1.0f, 1.0f, 1.0f, 0.5f * pUi->ButtonColorMul(&pPopupContext->m_FriendAction));
		const char *pFriendActionIcon = pUi->HotItem() == &pPopupContext->m_FriendAction && Client.m_Friend ? FontIcon::HEART_CRACK : FontIcon::HEART;
		if(pUi->DoButton_FontIcon(&pPopupContext->m_FriendAction, pFriendActionIcon, Client.m_Friend, &Action, BUTTONFLAG_LEFT, ActionCorners, true, FriendActionColor))
		{
			if(Client.m_Friend)
			{
				pScoreboard->GameClient()->Friends()->RemoveFriend(Client.m_aName, Client.m_aClan);
				pScoreboard->GameClient()->m_HeartList.RemoveFriendBinding(Client.m_aName);
			}
			else
			{
				pScoreboard->GameClient()->Friends()->AddFriend(Client.m_aName, Client.m_aClan);
			}
		}

		pScoreboard->Ui()->DoToolTip(&pPopupContext->m_FriendAction, &Action, Client.m_Friend ? Localize("Remove friend") : Localize("Add friend"));

		Container.VSplitLeft(ActionSpacing, nullptr, &Container);
		Container.VSplitLeft(ActionSize, &Action, &Container);

		if(pUi->DoButton_FontIcon(&pPopupContext->m_MuteAction, FontIcon::BAN, Client.m_ChatIgnore, &Action, BUTTONFLAG_LEFT, ActionCorners))
		{
			Client.m_ChatIgnore ^= 1;
		}
		pScoreboard->Ui()->DoToolTip(&pPopupContext->m_MuteAction, &Action, Client.m_ChatIgnore ? Localize("Unmute") : Localize("Mute"));

		Container.VSplitLeft(ActionSpacing, nullptr, &Container);
		Container.VSplitLeft(ActionSize, &Action, &Container);

		const char *EmoticonActionIcon = Client.m_EmoticonIgnore ? FontIcon::COMMENT_SLASH : FontIcon::COMMENT;
		if(pUi->DoButton_FontIcon(&pPopupContext->m_EmoticonAction, EmoticonActionIcon, Client.m_EmoticonIgnore, &Action, BUTTONFLAG_LEFT, ActionCorners))
		{
			Client.m_EmoticonIgnore ^= 1;
		}
		pScoreboard->Ui()->DoToolTip(&pPopupContext->m_EmoticonAction, &Action, Client.m_EmoticonIgnore ? Localize("Unmute emoticons") : Localize("Mute emoticons"));

		// row 2: copy skin / copy colors / invite to team
		View.HSplitTop(ItemSpacing, nullptr, &View);
		View.HSplitTop(ActionSize, &Container, &View);

		Container.VSplitLeft(ActionSize, &Action, &Container);

		if(pUi->DoButton_FontIcon(&pPopupContext->m_CopySkinAction, FontIcon::USER, 0, &Action, BUTTONFLAG_LEFT, ActionCorners))
		{
			char aCommand[2 * MAX_NAME_LENGTH + 32];
			str_copy(aCommand, "tc_copy_skin ");
			char *pDst = aCommand + str_length(aCommand);
			str_escape(&pDst, Client.m_aName, aCommand + sizeof(aCommand));
			pScoreboard->Console()->ExecuteLine(aCommand, IConsole::CLIENT_ID_UNSPECIFIED);
		}
		pScoreboard->Ui()->DoToolTip(&pPopupContext->m_CopySkinAction, &Action, Localize("Copy skin"));

		Container.VSplitLeft(ActionSpacing, nullptr, &Container);
		Container.VSplitLeft(ActionSize, &Action, &Container);

		if(pUi->DoButton_FontIcon(&pPopupContext->m_CopyColorAction, FontIcon::BRUSH, 0, &Action, BUTTONFLAG_LEFT, ActionCorners))
		{
			char aCommand[2 * MAX_NAME_LENGTH + 32];
			str_copy(aCommand, "tc_copy_color ");
			char *pDst = aCommand + str_length(aCommand);
			str_escape(&pDst, Client.m_aName, aCommand + sizeof(aCommand));
			pScoreboard->Console()->ExecuteLine(aCommand, IConsole::CLIENT_ID_UNSPECIFIED);
		}
		pScoreboard->Ui()->DoToolTip(&pPopupContext->m_CopyColorAction, &Action, Localize("Copy colors"));

		Container.VSplitLeft(ActionSpacing, nullptr, &Container);
		Container.VSplitLeft(ActionSize, &Action, &Container);

		if(pUi->DoButton_FontIcon(&pPopupContext->m_InviteAction, FontIcon::ICON_USERS, 0, &Action, BUTTONFLAG_LEFT, ActionCorners))
		{
			char aCommand[2 * MAX_NAME_LENGTH + 32];
			str_copy(aCommand, "/invite ");
			char *pDst = aCommand + str_length(aCommand);
			str_escape(&pDst, Client.m_aName, aCommand + sizeof(aCommand));
			pScoreboard->GameClient()->m_Chat.SendChat(0, aCommand);
		}
		pScoreboard->Ui()->DoToolTip(&pPopupContext->m_InviteAction, &Action, Localize("Invite to team"));

		// join the targets ddrace team (chat /team, as the server expects)
		const int TargetTeam = pScoreboard->GameClient()->m_Teams.Team(pPopupContext->m_ClientId);
		const int LocalTeam = pScoreboard->GameClient()->m_Teams.Team(pScoreboard->GameClient()->m_Snap.m_LocalClientId);
		if(TargetTeam != LocalTeam && TargetTeam >= 0 && TargetTeam < TEAM_SUPER && Client.m_Team != TEAM_SPECTATORS)
		{
			View.HSplitTop(ItemSpacing * 2, nullptr, &View);
			View.HSplitTop(ButtonSize, &Container, &View);
			char aJoinText[64];
			if(TargetTeam == TEAM_FLOCK)
				str_copy(aJoinText, Localize("Leave team"), sizeof(aJoinText));
			else
				str_format(aJoinText, sizeof(aJoinText), Localize("Join team %d"), TargetTeam);
			if(pUi->DoButton_PopupMenu(&pPopupContext->m_JoinTeamButton, aJoinText, &Container, FontSize, TEXTALIGN_MC))
			{
				char aCommand[32];
				str_format(aCommand, sizeof(aCommand), "/team %d", TargetTeam);
				pScoreboard->GameClient()->m_Chat.SendChat(0, aCommand);
			}
			pScoreboard->Ui()->DoToolTip(&pPopupContext->m_JoinTeamButton, &Container, Localize("Join this player's team"));
		}
	}

	View.HSplitTop(ItemSpacing * 2, nullptr, &View);
	View.HSplitTop(ButtonSize, &Container, &View);

	bool IsSpectating = pScoreboard->GameClient()->m_Snap.m_SpecInfo.m_Active && pScoreboard->GameClient()->m_Snap.m_SpecInfo.m_SpectatorId == pPopupContext->m_ClientId;
	ColorRGBA SpectateButtonColor = ColorRGBA(1.0f, 1.0f, 1.0f, (IsSpectating ? 0.25f : 0.5f) * pUi->ButtonColorMul(&pPopupContext->m_SpectateButton));
	if(!pPopupContext->m_IsSpectating)
	{
		if(pUi->DoButton_PopupMenu(&pPopupContext->m_SpectateButton, Localize("Spectate"), &Container, FontSize, TEXTALIGN_MC, 0.0f, false, true, SpectateButtonColor))
		{
			if(IsSpectating)
			{
				pScoreboard->GameClient()->m_Spectator.Spectate(SPEC_FREEVIEW);
				pScoreboard->Console()->ExecuteLine("say /spec", IConsole::CLIENT_ID_UNSPECIFIED);
			}
			else
			{
				if(pScoreboard->GameClient()->m_Snap.m_SpecInfo.m_Active)
				{
					pScoreboard->GameClient()->m_Spectator.Spectate(pPopupContext->m_ClientId);
				}
				else
				{
					// escape the name
					char aEscapedCommand[2 * MAX_NAME_LENGTH + 32];
					str_copy(aEscapedCommand, "say /spec \"");
					char *pDst = aEscapedCommand + str_length(aEscapedCommand);
					str_escape(&pDst, Client.m_aName, aEscapedCommand + sizeof(aEscapedCommand));
					str_append(aEscapedCommand, "\"");

					pScoreboard->Console()->ExecuteLine(aEscapedCommand, IConsole::CLIENT_ID_UNSPECIFIED);
				}
			}
		}
	}

	// per-player halo / wings overrides
	SPlayerAuraSettings AuraSettings = pScoreboard->AuraSettings(Client.m_aName);

	View.HSplitTop(ItemSpacing * 2, nullptr, &View);
	View.HSplitTop(ButtonSize, &Container, &View);
	{
		const char *pHaloText = AuraSettings.m_Halo == 1 ? Localize("Halo: On") : (AuraSettings.m_Halo == 0 ? Localize("Halo: Off") : Localize("Halo: Auto"));
		if(pUi->DoButton_PopupMenu(&pPopupContext->m_HaloAction, pHaloText, &Container, FontSize, TEXTALIGN_MC))
		{
			SPlayerAuraSettings NewSettings = AuraSettings;
			NewSettings.m_Halo = AuraSettings.m_Halo == -1 ? 1 : (AuraSettings.m_Halo == 1 ? 0 : -1);
			pScoreboard->SetPlayerAuraSettings(Client.m_aName, NewSettings);
		}
	}

	View.HSplitTop(ItemSpacing * 2, nullptr, &View);
	View.HSplitTop(ButtonSize, &Container, &View);
	{
		const char *pWingsText = AuraSettings.m_Wings == 1 ? Localize("Wings: On") : (AuraSettings.m_Wings == 0 ? Localize("Wings: Off") : Localize("Wings: Auto"));
		if(pUi->DoButton_PopupMenu(&pPopupContext->m_WingsAction, pWingsText, &Container, FontSize, TEXTALIGN_MC))
		{
			SPlayerAuraSettings NewSettings = AuraSettings;
			NewSettings.m_Wings = AuraSettings.m_Wings == -1 ? 1 : (AuraSettings.m_Wings == 1 ? 0 : -1);
			pScoreboard->SetPlayerAuraSettings(Client.m_aName, NewSettings);
		}
	}

	View.HSplitTop(ItemSpacing * 2, nullptr, &View);
	View.HSplitTop(ButtonSize, &Container, &View);
	{
		static const char *s_StyleNames[4] = {Localize("Crimson"), Localize("Dragon"), Localize("Void"), Localize("Angel")};
		char aStyleText[64];
		if(AuraSettings.m_WingsType < 0)
		{
			str_copy(aStyleText, Localize("Style: Auto"));
		}
		else
		{
			str_format(aStyleText, sizeof(aStyleText), "%s: %s", Localize("Style"), s_StyleNames[AuraSettings.m_WingsType]);
		}
		if(pUi->DoButton_PopupMenu(&pPopupContext->m_WingStyleAction, aStyleText, &Container, FontSize, TEXTALIGN_MC))
		{
			SPlayerAuraSettings NewSettings = AuraSettings;
			if(NewSettings.m_WingsType < 0)
				NewSettings.m_WingsType = 0;
			else if(NewSettings.m_WingsType < 3)
				NewSettings.m_WingsType++;
			else
				NewSettings.m_WingsType = -1;
			pScoreboard->SetPlayerAuraSettings(Client.m_aName, NewSettings);
		}
	}

	View.HSplitTop(ItemSpacing * 2, nullptr, &View);
	View.HSplitTop(ButtonSize, &Container, &View);
	CUIRect NoteLabel, NoteBox;
	Container.VSplitLeft(30.0f, &NoteLabel, &NoteBox);
	pUi->DoLabel(&NoteLabel, Localize("Note"), FontSize, TEXTALIGN_ML);
	if(pUi->DoEditBox(&pPopupContext->m_NoteInput, &NoteBox, FontSize))
		pScoreboard->SetPlayerNote(Client.m_aName, pPopupContext->m_NoteInput.GetString());

	View.HSplitTop(ItemSpacing * 2, nullptr, &View);
	View.HSplitTop(ButtonSize, &Container, &View);
	CUIRect SkinLabel, SkinBox;
	Container.VSplitLeft(30.0f, &SkinLabel, &SkinBox);
	pUi->DoLabel(&SkinLabel, Localize("Game skin"), FontSize, TEXTALIGN_ML);
	if(pUi->DoEditBox(&pPopupContext->m_SkinInput, &SkinBox, FontSize))
		pScoreboard->SetPlayerGameSkin(Client.m_aName, pPopupContext->m_SkinInput.GetString());

	return CUi::POPUP_KEEP_OPEN;
}

CUi::EPopupMenuFunctionResult CScoreboard::CMapTitlePopupContext::Render(void *pContext, CUIRect View, bool Active)
{
	CMapTitlePopupContext *pPopupContext = static_cast<CMapTitlePopupContext *>(pContext);
	CScoreboard *pScoreboard = pPopupContext->m_pScoreboard;

	pScoreboard->TextRender()->Text(View.x, View.y, pPopupContext->m_FontSize, pScoreboard->GameClient()->m_aMapDescription, View.w);

	return CUi::POPUP_KEEP_OPEN;
}
