#ifndef GAME_CLIENT_COMPONENTS_TCLIENT_AI_REDACTOR_H
#define GAME_CLIENT_COMPONENTS_TCLIENT_AI_REDACTOR_H

#include <engine/http.h>

#include <game/client/component.h>

#include <deque>
#include <memory>
#include <string>

// rewrites outgoing chat messages through an openai-compatible endpoint before they are sent. purely client-side: the original message never reaches the server when redaction is active and the request fails (fail closed).
class CAiRedactor : public CComponent
{
	struct SJob
	{
		int m_Team = 0;
		std::string m_Prefix;
		std::string m_OriginalText;
		std::shared_ptr<IHttpRequest> m_pRequest;
		bool m_Started = false;
	};

	std::deque<SJob> m_vQueue;

	void StartRequest(SJob &Job);
	void EchoFailure(const char *pError);

public:
	int Sizeof() const override { return sizeof(*this); }

	void OnReset() override;
	void OnRender() override;

	// returns true if the message was taken over for redaction (or blocked because redaction could not be started), false if the caller should send it unchanged.
	bool ChatDoRedact(int Team, const char *pLine);
};

#endif
