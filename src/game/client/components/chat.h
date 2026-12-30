/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#ifndef GAME_CLIENT_COMPONENTS_CHAT_H
#define GAME_CLIENT_COMPONENTS_CHAT_H

#include <base/str.h>

#include <engine/console.h>
#include <engine/shared/config.h>
#include <engine/shared/protocol.h>
#include <engine/shared/ringbuffer.h>

#include <generated/protocol7.h>

#include <game/client/component.h>
#include <game/client/components/tclient/chat_log_file.h>
#include <game/client/lineinput.h>
#include <game/client/render.h>
#include <game/client/ui.h>

#include <vector>

class CTranslateResponse
{
public:
	bool m_Error = false;
	char m_Text[1024] = "";
	char m_Language[16] = "";
};

constexpr auto SAVES_FILE = "ddnet-saves.txt";

class CChat : public CComponent
{
	static constexpr float CHAT_HEIGHT_FULL = 200.0f;
	static constexpr float CHAT_HEIGHT_MIN = 50.0f;
	static constexpr float CHAT_FONTSIZE_WIDTH_RATIO = 2.5f;

	enum
	{
		MAX_LINES = 64,
	};

	CLineInputBuffered<MAX_CHAT_LENGTH> m_Input;
	CLineInputBuffered<64> m_SearchInput;
	bool m_SearchActive = false;
	class CLine
	{
	public:
		CLine();
		void Reset(CChat &This);

		bool m_Initialized;
		int64_t m_Time;
		float m_aYOffset[2];
		int m_ClientId;
		int m_TeamNumber;
		bool m_Team;
		bool m_Whisper;
		int m_NameColor;
		char m_aName[64];
		char m_aText[MAX_CHAT_LENGTH];
		bool m_Friend;
		bool m_Highlighted;
		bool m_SpecRequest;
		float m_RowWidth;
		std::optional<ColorRGBA> m_CustomColor;

		STextContainerIndex m_TextContainerIndex;
		int m_QuadContainerIndex;

		std::shared_ptr<CManagedTeeRenderInfo> m_pManagedTeeRenderInfo;

		float m_TextYOffset;

		int m_TimesRepeated;

		std::shared_ptr<CTranslateResponse> m_pTranslateResponse;

		int m_GifChatId = -1;
	};

	bool m_PrevScoreBoardShowed;
	bool m_PrevShowChat;

	CLine m_aLines[MAX_LINES];
	int m_CurrentLine;

	int m_HistoryScrollOffset = 0;

	struct SSmoothGhost
	{
		char m_aText[8];
		float m_X;
		int m_Line;
		float m_Time;
	};

	std::vector<SSmoothGhost> m_vSmoothGhosts;
	std::vector<float> m_vSmoothCharSpawnTime;
	std::string m_SmoothText;
	float m_SmoothDeleteTimer = 0.0f;
	float m_SmoothCaretX = -1.0f;
	float m_SmoothCaretY = -1.0f;
	float m_SmoothSlotScale = 1.0f;
	float m_SmoothSendTime = -1.0f;
	float m_SmoothSendX = -1.0f;
	float m_SmoothSendY = 0.0f;
	float m_SmoothLastInputX = 0.0f;
	float m_SmoothLastInputY = 0.0f;
	bool m_SmoothWasDeleting = false;
	char m_aSmoothSentText[MAX_CHAT_LENGTH] = "";
	std::vector<STextColorSplit> m_vSmoothSentGradientSplits;
	std::string m_GhostHint;
	int64_t m_GhostHintChangeTime = -1;

	float m_ChatSlide = 0.0f;
	float m_LastGradientPhase = -1.0f;
	bool m_WasRevealing = false;

	enum
	{
		// client IDs for special messages
		CLIENT_MSG = -2,
		SERVER_MSG = -1,
	};

	enum
	{
		MODE_NONE = 0,
		MODE_ALL,
		MODE_TEAM,
	};

	enum
	{
		CHAT_SERVER = 0,
		CHAT_HIGHLIGHT,
		CHAT_CLIENT,
		CHAT_NUM,
	};

	int m_Mode;
	vec2 m_ChatCursorPos = vec2(0.0f, 0.0f);
	CUi::CTouchState m_TouchState;
	bool m_MouseIsPress = false;
	bool m_Show;
	bool m_CompletionUsed;
	int m_CompletionChosen;
	char m_aCompletionBuffer[MAX_CHAT_LENGTH];
	int m_PlaceholderOffset;
	int m_PlaceholderLength;
	static char ms_aDisplayText[MAX_CHAT_LENGTH];
	class CRateablePlayer
	{
	public:
		int m_ClientId;
		int m_Score;
	};
	CRateablePlayer m_aPlayerCompletionList[MAX_CLIENTS];
	int m_PlayerCompletionListLength;

	struct CCommand
	{
		char m_aName[IConsole::TEMPCMD_NAME_LENGTH];
		char m_aParams[IConsole::TEMPCMD_PARAMS_LENGTH];
		char m_aHelpText[IConsole::TEMPCMD_HELP_LENGTH];

		CCommand() = default;
		CCommand(const char *pName, const char *pParams, const char *pHelpText)
		{
			str_copy(m_aName, pName);
			str_copy(m_aParams, pParams);
			str_copy(m_aHelpText, pHelpText);
		}

		bool operator<(const CCommand &Other) const { return str_comp(m_aName, Other.m_aName) < 0; }
		bool operator<=(const CCommand &Other) const { return str_comp(m_aName, Other.m_aName) <= 0; }
		bool operator==(const CCommand &Other) const { return str_comp(m_aName, Other.m_aName) == 0; }
	};

	std::vector<CCommand> m_vServerCommands;
	bool m_ServerCommandsNeedSorting;

	struct CHistoryEntry
	{
		int m_Team;
		char m_aText[1];
	};
	CHistoryEntry *m_pHistoryEntry;
	CStaticRingBuffer<CHistoryEntry, 64 * 1024, CRingBufferBase::FLAG_RECYCLE> m_History;
	int m_PendingChatCounter;
	int64_t m_LastChatSend;
	int64_t m_aLastSoundPlayed[CHAT_NUM];
	bool m_IsInputCensored;
	char m_aCurrentInputText[MAX_CHAT_LENGTH];
	bool m_EditingNewLine;

	bool m_ServerSupportsCommandInfo;
	SChatLogChain m_ChatLogChain = {};

	static void ConSay(IConsole::IResult *pResult, void *pUserData);
	static void ConSayTeam(IConsole::IResult *pResult, void *pUserData);
	static void ConChat(IConsole::IResult *pResult, void *pUserData);
	static void ConShowChat(IConsole::IResult *pResult, void *pUserData);
	static void ConEcho(IConsole::IResult *pResult, void *pUserData);
	static void ConEchoConfig(IConsole::IResult *pResult, void *pUserData);
	static void ConClearChat(IConsole::IResult *pResult, void *pUserData);

	static void ConchainChatOld(IConsole::IResult *pResult, void *pUserData, IConsole::FCommandCallback pfnCallback, void *pCallbackUserData);
	static void ConchainChatFontSize(IConsole::IResult *pResult, void *pUserData, IConsole::FCommandCallback pfnCallback, void *pCallbackUserData);
	static void ConchainChatWidth(IConsole::IResult *pResult, void *pUserData, IConsole::FCommandCallback pfnCallback, void *pCallbackUserData);

	bool LineShouldHighlight(const char *pLine, const char *pName);
	bool LineMatchesSearch(const CLine &Line) const;
	void StoreSave(const char *pText);
	void LogChatLine(int ClientId, int Team, const char *pText);
	static int ChatLogCleanupCallback(const char *pFilename, int IsDir, int StorageType, void *pUser);
	int GetInitializedLineCount() const;
	void SpectatePlayer(int ClientId);

	friend class CBindChat;
	friend class CTranslate;
	friend class CTClient;

public:
	CChat();
	int Sizeof() const override { return sizeof(*this); }

	static constexpr float MESSAGE_TEE_PADDING_RIGHT = 0.5f;

	bool IsActive() const { return m_Mode != MODE_NONE; }
	void AddLine(int ClientId, int Team, const char *pLine);
	void EnableMode(int Team);
	void DisableMode();
	void RegisterCommand(const char *pName, const char *pParams, const char *pHelpText);
	void UnregisterCommand(const char *pName);
	void Echo(const char *pString);
	void EchoConfig(const char *pName);

	void OnWindowResize() override;
	void OnConsoleInit() override;
	void OnStateChange(int NewState, int OldState) override;
	void OnRender() override;
	void OnPrepareLines(float y);
	void Reset();
	void OnRelease() override;
	void OnMessage(int MsgType, void *pRawMsg) override;
	bool OnInput(const IInput::CEvent &Event) override;
	bool OnCursorMove(float x, float y, IInput::ECursorType CursorType) override;
	void OnInit() override;

	void RebuildChat();
	void ClearLines();
	void InvalidateGifLines();

	void EnsureCoherentFontSize() const;
	void EnsureCoherentWidth() const;

	float FontSize() const { return g_Config.m_ClChatFontSize / 10.0f; }
	float MessagePaddingX() const { return FontSize() * (5 / 6.f); }
	float MessagePaddingY() const { return FontSize() * (1 / 6.f); }
	float MessageTeeSize() const { return FontSize() * (7 / 6.f); }
	float MessageRounding() const { return FontSize() * (1 / 2.f); }

	// ----- send functions -----

	// sends a chat message to the server, running it through the ai redactor first when enabled. @param Team mode_all=0 mode_team=1 @param pLine the chat message
	void SendChat(int Team, const char *pLine);
	// sends a chat message directly, bypassing the ai redactor. used once the redactor has approved the message and for internal client expansions.
	void SendChatDirect(int Team, const char *pLine);
	void SendChatToConn(int Conn, int Team, const char *pLine);

	// Sends a chat message to the server.
	//
	// It uses a queue with a maximum of 3 entries
	// that ensures there is a minimum delay of one second
	// between sent messages.
	//
	// It uses team or public chat depending on m_Mode.
	void SendChatQueued(const char *pLine);

	void StartSmoothSend(const char *pText);
	void AddSmoothGhost(int CharIndex, float FontSize, float Now, float X, int Line);
	STextBoundingBox RenderSmoothInput(const CUIRect *pRect, float FontSize, float LineWidth, float ScrollOffset, vec2 *pCaretPos = nullptr);

	bool GetLayoutFixCommand(char *pOut, int OutSize) const;
	const char *FindCommandByPrefix(const char *pName) const;
	void GetGhostHint(const char **ppText, int *pSkip, int *pAnchorOffset) const;
	// fills pTags with the nicknames currently in the game (for UwuChat::Transform)
	int UwuTagList(const char **pTags, int MaxTags) const;
	void TagPlayerUnderCursor();
	bool TagChatNameUnderCursor(const CLine &Line, const CUIRect &RowRect, float LineWidth, const vec2 &MousePos);
	void InsertChatTag(const char *pName);
};
#endif
