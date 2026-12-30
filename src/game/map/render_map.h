#ifndef GAME_MAP_RENDER_MAP_H
#define GAME_MAP_RENDER_MAP_H

#include <base/color.h>

#include <game/map/render_interfaces.h>
#include <game/mapitems.h>

#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

enum
{
	LAYERRENDERFLAG_OPAQUE = 1,
	LAYERRENDERFLAG_TRANSPARENT = 2,

	TILERENDERFLAG_EXTEND = 4,

	OVERLAYRENDERFLAG_TEXT = 1,
	OVERLAYRENDERFLAG_EDITOR = 2,
	OVERLAYRENDERFLAG_NO_SPRITE = 4,
};

inline constexpr bool TileLayerHasOpaquePass(float Alpha) { return Alpha > 254.0f / 255.0f; }

class CEditorTileQuadBatch
{
public:
	static constexpr int MAX_BATCH_QUADS = 1024;
	// threaded renderer holds 32768 vertices, so 4096 six-vertex quads still fit
	static constexpr int MAX_STREAM_QUADS = 4096;

private:
	std::array<IGraphics::CQuadItem, MAX_BATCH_QUADS> m_aItems;
	int m_NumItems = 0;
	int m_SubmittedQuads = MAX_STREAM_QUADS;
	unsigned char m_Index = 0;
	unsigned char m_Flags = 0;

public:
	template<typename TFlush>
	void Add(unsigned char Index, unsigned char Flags, IGraphics::CQuadItem Item, TFlush &FlushItems)
	{
		if(m_NumItems > 0 && (Index != m_Index || Flags != m_Flags || m_NumItems == MAX_BATCH_QUADS))
			Flush(FlushItems);
		if(m_NumItems == 0)
		{
			m_Index = Index;
			m_Flags = Flags;
		}
		m_aItems[m_NumItems++] = Item;
	}

	template<typename TFlush>
	void Flush(TFlush &FlushItems)
	{
		if(m_NumItems == 0)
			return;
		const bool ResetStream = m_SubmittedQuads + m_NumItems > MAX_STREAM_QUADS;
		if(ResetStream)
			m_SubmittedQuads = 0;
		m_SubmittedQuads += m_NumItems;
		FlushItems(m_Index, m_Flags, m_aItems.data(), m_NumItems, ResetStream);
		m_NumItems = 0;
	}
};

// skip only complete empty runs, with MaxCount bounded to the visible row
inline int SkipEmptyTileRun(const CTile *pTiles, int MaxCount)
{
	static_assert(sizeof(CTile) == 4 && offsetof(CTile, m_Index) == 0 && offsetof(CTile, m_Skip) == 2);
	constexpr auto IndexAndSkipMask = std::bit_cast<uint64_t>(std::array<uint8_t, 8>{255, 0, 255, 0, 255, 0, 255, 0});
	int Skipped = 0;
	while(MaxCount - Skipped >= 4)
	{
		uint64_t First, Second;
		std::memcpy(&First, pTiles + Skipped, sizeof(First));
		std::memcpy(&Second, pTiles + Skipped + 2, sizeof(Second));
		if(((First | Second) & IndexAndSkipMask) != 0)
			break;
		Skipped += 4;
	}
	return Skipped;
}

class IEnvelopePointAccess
{
public:
	virtual ~IEnvelopePointAccess() = default;
	virtual int NumPoints() const = 0;
	virtual const CEnvPoint *GetPoint(int Index) const = 0;
	virtual const CEnvPointBezier *GetBezier(int Index) const = 0;
	int FindPointIndex(CFixedTime Time) const;
};

class CMapBasedEnvelopePointAccess : public IEnvelopePointAccess
{
	std::vector<const CMapItemEnvelope *> m_vpEnvelopes;
	int m_StartPoint;
	int m_NumPoints;
	int m_NumPointsMax;
	CEnvPoint *m_pPoints;
	CEnvPointBezier *m_pPointsBezier;
	CEnvPointBezier_upstream *m_pPointsBezierUpstream;

public:
	CMapBasedEnvelopePointAccess(class IMap *pMap);
	const std::vector<const CMapItemEnvelope *> &Envelopes() const;
	void SetPointsRange(int StartPoint, int NumPoints);
	int StartPoint() const;
	int NumPoints() const override;
	int NumPointsMax() const;
	const CEnvPoint *GetPoint(int Index) const override;
	const CEnvPointBezier *GetBezier(int Index) const override;
};

class IGraphics;
class ITextRender;

class CTuneColorMapper
{
public:
	CTuneColorMapper();
	uint8_t TuneNumberToColorIndex(uint8_t TuneNumber);
	ColorRGBA TuneColorIndexToColor(uint8_t TuneColorIndex) const;
	void Reset();

private:
	std::array<uint8_t, 255> m_aTuneNumberToColorIndex;
	uint8_t m_NextTuneNumberIndex = 0;
};

class CRenderMap
{
	IGraphics *m_pGraphics;
	ITextRender *m_pTextRender;

public:
	void Init(IGraphics *pGraphics, ITextRender *pTextRender);
	IGraphics *Graphics() { return m_pGraphics; }
	ITextRender *TextRender() { return m_pTextRender; }

	// map render methods (render_map.cpp)
	static void RenderEvalEnvelope(const IEnvelopePointAccess *pPoints, std::chrono::nanoseconds TimeNanos, ColorRGBA &Result, size_t Channels);
	void ForceRenderQuads(const CQuad *pQuads, int NumQuads, const IEnvelopeEval *pEnvEval, float Alpha);
	void RenderTile(int x, int y, unsigned char Index, float Scale, ColorRGBA Color);
	void RenderTilemap(const CTile *pTiles, int w, int h, float Scale, ColorRGBA Color, int RenderFlags);

	// render a rectangle made of IndexIn tiles, over a background made of IndexOut tiles
	// the rectangle include all tiles in [RectX, RectX+RectW-1] x [RectY, RectY+RectH-1]
	void RenderTileRectangle(int RectX, int RectY, int RectW, int RectH, unsigned char IndexIn, unsigned char IndexOut, float Scale, ColorRGBA Color);

	// DDRace
	void RenderTeleOverlay(const CTeleTile *pTele, int w, int h, float Scale, int OverlayRenderFlags, float Alpha = 1.0f);
	void RenderSpeedupOverlay(const CSpeedupTile *pSpeedup, int w, int h, float Scale, int OverlayRenderFlags, float Alpha = 1.0f);
	void RenderSwitchOverlay(const CSwitchTile *pSwitch, int w, int h, float Scale, int OverlayRenderFlags, float Alpha = 1.0f);
	void RenderTuneOverlay(const CTuneTile *pTune, int w, int h, float Scale, int OverlayRenderFlags, float Alpha = 1.0f);
	void RenderTelemap(const CTeleTile *pTele, int w, int h, float Scale, ColorRGBA Color, bool ExtendTiles);
	void RenderSwitchmap(const CSwitchTile *pSwitch, int w, int h, float Scale, ColorRGBA Color, bool ExtendTiles);
	void RenderTunemap(const CTuneTile *pTune, int w, int h, float Scale, ColorRGBA Color, bool ExtendTiles, CTuneColorMapper *pTuneColorMapper);

	void RenderDebugClip(float ClipX, float ClipY, float ClipW, float ClipH, ColorRGBA Color, float Zoom, const char *pLabel);

private:
	using CTileInfo = std::pair<unsigned char, unsigned char>;
	template<typename T, typename FFetchTile, typename FSetTileColor, typename FAdvanceX>
	void RenderTilemapImpl(const T *pTiles, int w, int h, float Scale, ColorRGBA Color, const FFetchTile &FetchTile, const FSetTileColor &SetTileColor, const FAdvanceX &AdvanceX, bool ExtendTiles);

	// rendertile is called for every tile that is on the screen
	template<typename T, typename FRenderTile>
	void RenderOverlay(const T *pTiles, int w, int h, float Scale, const FRenderTile &RenderTile, float Alpha);
};

#endif
