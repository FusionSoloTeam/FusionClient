/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#ifndef GAME_CLIENT_COMPONENTS_SCOREBOARD_H
#define GAME_CLIENT_COMPONENTS_SCOREBOARD_H

#include <engine/console.h>
#include <engine/graphics.h>

#include <game/client/component.h>
#include <game/client/lineinput.h>
#include <game/client/ui.h>
#include <game/client/ui_rect.h>

#include <map>
#include <string>

// Per-player overrides for the celestial aura: halo/wings on/off and wing style.
// -1 means "follow the global config", otherwise the forced value.
struct SPlayerAuraSettings
{
	int m_Halo = -1;
	int m_Wings = -1;
	int m_WingsType = -1;
};

class CScoreboard : public CComponent
{
	struct CScoreboardRenderState
	{
		float m_TeamStartX;
		float m_TeamStartY;
		int m_CurrentDDTeamSize;

		CScoreboardRenderState() :
			m_TeamStartX(0), m_TeamStartY(0), m_CurrentDDTeamSize(0) {}
	};

	void RenderTitleScore(CUIRect ScoreLabel, int Team, float TitleFontSize);
	void RenderTitle(CUIRect TitleLabel, int Team, const char *pTitle, float TitleFontSize);
	void RenderTitleBar(CUIRect TitleBar, int Team, const char *pTitle);
	void RenderGoals(CUIRect Goals);
	void RenderSpectators(CUIRect Spectators);
	void RenderScoreboard(CUIRect Scoreboard, int Team, int CountStart, int CountEnd, CScoreboardRenderState &State, int NumPlayersForSize = -1);
	void RenderRecordingNotification(float x);

	static void ConKeyScoreboard(IConsole::IResult *pResult, void *pUserData);
	static void ConToggleScoreboardCursor(IConsole::IResult *pResult, void *pUserData);

	const char *GetTeamName(int Team) const;

	const char *PlayerNote(const char *pName) const;
	void SetPlayerNote(const char *pName, const char *pNote);
	void LoadNotes();
	void SaveNotes() const;

	void SetPlayerGameSkin(const char *pName, const char *pSkin);
	void LoadSkins();
	void SaveSkins() const;

	void SetPlayerAuraSettings(const char *pName, const SPlayerAuraSettings &Settings);
	void LoadAura();
	void SaveAura() const;

	std::map<std::string, std::string> m_Notes;
	bool m_NotesDirty = false;
	std::map<std::string, std::string> m_Skins;
	bool m_SkinsDirty = false;
	std::map<std::string, SPlayerAuraSettings> m_AuraSettings;
	bool m_AuraDirty = false;

	bool m_Active;

	IGraphics::CTextureHandle m_DeadTeeTexture;

	std::optional<vec2> m_LastMousePos;
	bool m_MouseUnlocked = false;

	void SetUiMousePos(vec2 Pos);
	void LockMouse();

	class CScoreboardPopupContext : public SPopupMenuId
	{
	public:
		CScoreboard *m_pScoreboard = nullptr;
		CButtonContainer m_FriendAction;
		CButtonContainer m_MuteAction;
		CButtonContainer m_EmoticonAction;
		CButtonContainer m_CopySkinAction;
		CButtonContainer m_CopyColorAction;
		CButtonContainer m_InviteAction;

		CButtonContainer m_SpectateButton;
		CButtonContainer m_JoinTeamButton;
		CButtonContainer m_HaloAction;
		CButtonContainer m_WingsAction;
		CButtonContainer m_WingStyleAction;

		int m_ClientId;
		bool m_IsLocal;
		bool m_IsSpectating;

		CLineInputBuffered<128> m_NoteInput;
		CLineInputBuffered<64> m_SkinInput;

		static CUi::EPopupMenuFunctionResult Render(void *pContext, CUIRect View, bool Active);
	} m_ScoreboardPopupContext;

	class CMapTitlePopupContext : public SPopupMenuId
	{
	public:
		CScoreboard *m_pScoreboard = nullptr;

		float m_FontSize;

		static CUi::EPopupMenuFunctionResult Render(void *pContext, CUIRect View, bool Active);
	} m_MapTitlePopupContext;
	char m_MapTitleButtonId;

	class CPlayerElement
	{
	public:
		char m_PlayerButtonId;
		char m_TimeTooltipId;
		char m_SpectatorSecondLineButtonId;
		char m_aTimeTooltip[32];

		CCachedText m_Score;
		CCachedText m_ScoreMillis;
		CCachedText m_Name;
		CCachedText m_MuteMark;
		CCachedText m_ReadyMark;
		CCachedText m_Clan;
		CCachedText m_Ping;
	};
	CPlayerElement m_aPlayers[MAX_CLIENTS];

	CCachedText m_TitleScore;
	CCachedText m_TitleScoreMillis;
	CCachedText m_HeadlineScore;
	CCachedText m_HeadlineName;
	CCachedText m_HeadlineClan;
	CCachedText m_HeadlinePing;

	void ResetTexts();

public:
	CScoreboard();
	int Sizeof() const override { return sizeof(*this); }
	void OnConsoleInit() override;
	void OnInit() override;
	void OnReset() override;
	void OnShutdown() override;
	void OnWindowResize() override;
	void OnRender() override;
	void OnRelease() override;
	bool OnCursorMove(float x, float y, IInput::ECursorType CursorType) override;
	bool OnInput(const IInput::CEvent &Event) override;

	bool IsActive() const;
	const char *PlayerGameSkin(const char *pName) const;
	SPlayerAuraSettings AuraSettings(const char *pName) const;
};

#endif
