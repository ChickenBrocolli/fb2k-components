#include "stdafx.h"

#include <map>
#include <memory>
#include <string>
#include <utility>

#include "preset_editor/sample_albums.h"
#include "preset_editor/sample_album_list.h"

namespace {

std::unique_ptr<SampleTrack> MakeTrack(const SampleAlbum& album, size_t albumIndex, size_t songIndex) {
	auto made = std::make_unique<SampleTrack>();
	const SampleSong& song = album.songs[songIndex];
	file_info_impl& info = made->info;
	for (const auto& [name, value] : SampleSongTags(album, songIndex)) info.meta_set(name, value.c_str());
	info.info_set("codec", album.codec);
	info.info_set_int("bitrate", song.bitrate);
	info.info_set_int("samplerate", song.sampleRate ? song.sampleRate : album.sampleRate);
	if (const int bits = song.bits ? song.bits : album.bits) info.info_set_int("bitspersample", bits);
	info.info_set_int("channels", 2);
	info.set_length(song.seconds);
	made->location.set_path(SampleSongPath(album, songIndex).c_str());
	made->album = albumIndex;
	return made;
}

// ---- Covers ----

// Drawn four times larger and shrunk, so curves and slants have smooth edges.
constexpr int kOversample = 4;

struct Painter {
	mutable CDCHandle dc;
	int size;

	int X(double units) const { return static_cast<int>(units * size / 100.0 + 0.5); }
	CRect Box(double left, double top, double right, double bottom) const { return CRect(X(left), X(top), X(right), X(bottom)); }

	void Fill(const CRect& rect, COLORREF color) const { dc.FillSolidRect(rect, color); }
	void Circle(double x, double y, double radius, COLORREF color) const {
		CBrush brush;
		brush.CreateSolidBrush(color);
		const HBRUSH oldBrush = dc.SelectBrush(brush);
		const HPEN oldPen = dc.SelectPen(static_cast<HPEN>(GetStockObject(NULL_PEN)));
		dc.Ellipse(Box(x - radius, y - radius, x + radius, y + radius));
		dc.SelectPen(oldPen);
		dc.SelectBrush(oldBrush);
	}
	void Polygon(const std::vector<POINT>& points, COLORREF color) const {
		CBrush brush;
		brush.CreateSolidBrush(color);
		const HBRUSH oldBrush = dc.SelectBrush(brush);
		const HPEN oldPen = dc.SelectPen(static_cast<HPEN>(GetStockObject(NULL_PEN)));
		dc.Polygon(points.data(), static_cast<int>(points.size()));
		dc.SelectPen(oldPen);
		dc.SelectBrush(oldBrush);
	}
	static TRIVERTEX Vertex(int x, int y, COLORREF color) {
		return { x, y, static_cast<COLOR16>(GetRValue(color) << 8), static_cast<COLOR16>(GetGValue(color) << 8), static_cast<COLOR16>(GetBValue(color) << 8), 0 };
	}
	// From the top colour to the bottom one, or from left to right.
	void Gradient(COLORREF from, COLORREF to, bool vertical) const {
		TRIVERTEX vertices[] = { Vertex(0, 0, from), Vertex(size, size, to) };
		GRADIENT_RECT rect = { 0, 1 };
		dc.GradientFill(vertices, 2, &rect, 1, vertical ? GRADIENT_FILL_RECT_V : GRADIENT_FILL_RECT_H);
	}
	// From the top left corner to the bottom right one.
	void DiagonalGradient(COLORREF from, COLORREF to) const {
		const COLORREF middle = RGB((GetRValue(from) + GetRValue(to)) / 2, (GetGValue(from) + GetGValue(to)) / 2, (GetBValue(from) + GetBValue(to)) / 2);
		TRIVERTEX vertices[] = { Vertex(0, 0, from), Vertex(size, 0, middle), Vertex(size, size, to), Vertex(0, size, middle) };
		GRADIENT_TRIANGLE triangles[] = { { 0, 1, 2 }, { 0, 2, 3 } };
		dc.GradientFill(vertices, 4, triangles, 2, GRADIENT_FILL_TRIANGLE);
	}
};

// One picture per album of SampleAlbumList, in its order.
void PaintCover(const Painter& p, size_t album) {
	switch (album % 13) {
	case 0:  // Driftwood: weathered planks over pale water.
		p.Gradient(RGB(0xd8, 0xe8, 0xe6), RGB(0x9f, 0xc4, 0xc4), true);
		p.Polygon({ { p.X(0), p.X(58) }, { p.X(100), p.X(44) }, { p.X(100), p.X(56) }, { p.X(0), p.X(70) } }, RGB(0x8a, 0x6a, 0x4f));
		p.Polygon({ { p.X(12), p.X(78) }, { p.X(100), p.X(68) }, { p.X(100), p.X(75) }, { p.X(12), p.X(85) } }, RGB(0xb0, 0x8d, 0x6b));
		p.Polygon({ { p.X(0), p.X(36) }, { p.X(70), p.X(27) }, { p.X(70), p.X(32) }, { p.X(0), p.X(41) } }, RGB(0x6b, 0x51, 0x3e));
		break;
	case 1:  // Harbor Lights: a sun going down over the sea.
		p.Gradient(RGB(0x1d, 0x35, 0x57), RGB(0x2a, 0x9d, 0x8f), true);
		p.Circle(50, 60, 22, RGB(0xf4, 0xd5, 0x8d));
		p.Fill(p.Box(0, 62, 100, 100), RGB(0x14, 0x21, 0x3d));
		p.Fill(p.Box(0, 62, 100, 63.5), RGB(0x45, 0x7b, 0x9d));
		break;
	case 2:  // Low Tide EP: bands of wet sand, a small moon.
		p.Fill(p.Box(0, 0, 100, 100), RGB(0x5c, 0x6b, 0x7a));
		p.Circle(74, 24, 9, RGB(0xf2, 0xee, 0xe3));
		p.Fill(p.Box(0, 48, 100, 62), RGB(0x8d, 0x99, 0xa3));
		p.Fill(p.Box(0, 62, 100, 78), RGB(0xc2, 0xb2, 0x9a));
		p.Fill(p.Box(0, 78, 100, 100), RGB(0xa8, 0x92, 0x76));
		break;
	case 3:  // Long Way Home: warm stripes on cream.
		p.Fill(p.Box(0, 0, 100, 100), RGB(0xf6, 0xe7, 0xcb));
		p.Fill(p.Box(0, 16, 100, 24), RGB(0xe7, 0x6f, 0x51));
		p.Fill(p.Box(0, 32, 100, 43), RGB(0xf4, 0xa2, 0x61));
		p.Fill(p.Box(0, 51, 100, 64), RGB(0xe7, 0x6f, 0x51));
		p.Fill(p.Box(0, 72, 100, 88), RGB(0x9c, 0x3d, 0x2e));
		break;
	case 4:  // Paper Moon: a crescent cut from paper.
		p.Fill(p.Box(0, 0, 100, 100), RGB(0x22, 0x2b, 0x45));
		p.Circle(48, 50, 30, RGB(0xf6, 0xe7, 0xcb));
		p.Circle(61, 43, 26, RGB(0x22, 0x2b, 0x45));
		p.Circle(78, 74, 2, RGB(0xf6, 0xe7, 0xcb));
		p.Circle(18, 20, 2, RGB(0xf6, 0xe7, 0xcb));
		break;
	case 5:  // Summer Mix: rings, bright and loud.
		p.Fill(p.Box(0, 0, 100, 100), RGB(0xff, 0x4f, 0x8b));
		p.Circle(50, 50, 40, RGB(0xff, 0xd2, 0x3f));
		p.Circle(50, 50, 30, RGB(0xff, 0x4f, 0x8b));
		p.Circle(50, 50, 20, RGB(0xff, 0xd2, 0x3f));
		p.Circle(50, 50, 10, RGB(0x3a, 0x0c, 0xa3));
		break;
	case 6: {  // Live at the Grand Hall: gold organ pipes on deep purple.
		p.DiagonalGradient(RGB(0x2b, 0x0f, 0x45), RGB(0x7b, 0x2c, 0xbf));
		const double heights[] = { 40, 55, 68, 80, 68, 55, 40 };
		for (int pipe = 0; pipe < 7; ++pipe) {
			const double left = 13 + pipe * 11.5;
			p.Fill(p.Box(left, 90 - heights[pipe], left + 6, 90), RGB(0xe9, 0xc4, 0x6a));
		}
		p.Fill(p.Box(8, 90, 92, 93), RGB(0xe9, 0xc4, 0x6a));
		break;
	}
	case 7:  // Midnight Atlas: a globe at night.
		p.Gradient(RGB(0x07, 0x0b, 0x1f), RGB(0x1b, 0x2a, 0x56), true);
		p.Circle(50, 52, 33, RGB(0x4c, 0xc9, 0xf0));
		p.Circle(50, 52, 31, RGB(0x12, 0x1d, 0x42));
		p.Fill(p.Box(19, 51, 81, 53), RGB(0x4c, 0xc9, 0xf0));
		p.Fill(p.Box(24, 35, 76, 36.5), RGB(0x2f, 0x7f, 0xa8));
		p.Fill(p.Box(24, 67.5, 76, 69), RGB(0x2f, 0x7f, 0xa8));
		p.Fill(p.Box(49, 21, 51, 83), RGB(0x4c, 0xc9, 0xf0));
		p.Circle(66, 40, 3, RGB(0xf7, 0x25, 0x85));
		break;
	case 8:  // Greatest Hits of Coral Kids: coral bubbles.
		p.Fill(p.Box(0, 0, 100, 100), RGB(0xff, 0x7f, 0x6b));
		p.Circle(32, 66, 26, RGB(0xff, 0xe5, 0xd9));
		p.Circle(70, 36, 18, RGB(0x2e, 0xc4, 0xb6));
		p.Circle(76, 80, 9, RGB(0xff, 0xe5, 0xd9));
		p.Circle(24, 20, 7, RGB(0x2e, 0xc4, 0xb6));
		break;
	case 9:  // Greatest Hits of Juno Park: a slice of neon.
		p.Fill(p.Box(0, 0, 100, 100), RGB(0x10, 0x10, 0x18));
		p.Polygon({ { p.X(50), p.X(14) }, { p.X(90), p.X(84) }, { p.X(10), p.X(84) } }, RGB(0x9d, 0x4e, 0xdd));
		p.Polygon({ { p.X(50), p.X(36) }, { p.X(72), p.X(74) }, { p.X(28), p.X(74) } }, RGB(0x10, 0x10, 0x18));
		p.Fill(p.Box(0, 56, 100, 59), RGB(0x00, 0xf5, 0xd4));
		break;
	case 10:  // A red postbox under a summer sky.
		p.Gradient(RGB(0x6f, 0xc3, 0xf0), RGB(0xdf, 0xf4, 0xfd), true);
		p.Fill(p.Box(0, 84, 100, 100), RGB(0x7f, 0xb0, 0x69));
		p.Circle(50, 42, 16, RGB(0xd6, 0x28, 0x28));
		p.Fill(p.Box(34, 42, 66, 76), RGB(0xd6, 0x28, 0x28));
		p.Fill(p.Box(46, 76, 54, 90), RGB(0x8f, 0x1d, 0x1d));
		p.Fill(p.Box(41, 46, 59, 49), RGB(0x5a, 0x10, 0x10));
		break;
	case 11:  // Untitled Demos: grey slants, as on a plain demo sleeve.
		p.Fill(p.Box(0, 0, 100, 100), RGB(0xd9, 0xd9, 0xd9));
		for (int stripe = -100; stripe < 100; stripe += 18) {
			p.Polygon({ { p.X(stripe), p.X(100) }, { p.X(stripe + 8), p.X(100) }, { p.X(stripe + 108), p.X(0) }, { p.X(stripe + 100), p.X(0) } }, RGB(0xb8, 0xb8, 0xb8));
		}
		break;
	default:  // Pale Comet: a pale ring rising in a green corner.
		p.Gradient(RGB(0x0b, 0x6e, 0x4f), RGB(0x52, 0xb7, 0x88), false);
		p.Circle(0, 100, 64, RGB(0xf1, 0xfa, 0xee));
		p.Circle(0, 100, 44, RGB(0x0b, 0x6e, 0x4f));
		p.Circle(82, 22, 8, RGB(0xf1, 0xfa, 0xee));
		break;
	}
}

// A 32-bit DIB section the size of the square.
HBITMAP MakeBitmap(CDCHandle dc, int size) {
	BITMAPINFO info = {};
	info.bmiHeader = { sizeof(BITMAPINFOHEADER), size, -size, 1, 32, BI_RGB };
	void* bits = nullptr;
	return CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
}

HBITMAP RenderCover(CDCHandle dc, size_t album, int size) {
	const int large = size * kOversample;
	CDC drawing;
	drawing.CreateCompatibleDC(dc);
	CBitmap big(MakeBitmap(dc, large));
	const HBITMAP oldBig = drawing.SelectBitmap(big);
	PaintCover(Painter{ drawing.m_hDC, large }, album);

	CDC shrinking;
	shrinking.CreateCompatibleDC(dc);
	CBitmap result(MakeBitmap(dc, size));
	const HBITMAP oldResult = shrinking.SelectBitmap(result);
	shrinking.SetStretchBltMode(HALFTONE);
	shrinking.SetBrushOrg(0, 0);
	shrinking.StretchBlt(0, 0, size, size, drawing, 0, 0, large, large, SRCCOPY);
	shrinking.SelectBitmap(oldResult);
	drawing.SelectBitmap(oldBig);
	return result.Detach();
}

} // namespace

const PreviewTracks& SampleAlbumTracks() {
	static const std::vector<std::unique_ptr<SampleTrack>> made = [] {
		std::vector<std::unique_ptr<SampleTrack>> tracks;
		const std::vector<SampleAlbum>& albums = SampleAlbumList();
		for (size_t album = 0; album < albums.size(); ++album) {
			for (size_t song = 0; song < albums[album].songs.size(); ++song) tracks.push_back(MakeTrack(albums[album], album, song));
		}
		return tracks;
	}();
	static const PreviewTracks tracks = [] {
		PreviewTracks list;
		for (const std::unique_ptr<SampleTrack>& track : made) list.emplace_back(track.get());
		return list;
	}();
	return tracks;
}

// Each cover is drawn once per size and kept while the component runs, a size or two for each album.
void DrawSampleCover(CDCHandle dc, size_t album, const CRect& square) {
	static std::map<std::pair<size_t, int>, CBitmap> covers;
	const int size = square.Width();
	if (size <= 0) return;
	CBitmap& cover = covers[{ album, size }];
	if (cover.IsNull()) cover.Attach(RenderCover(dc, album, size));
	if (cover.IsNull()) return;
	CDC memory;
	memory.CreateCompatibleDC(dc);
	const HBITMAP old = memory.SelectBitmap(cover);
	dc.BitBlt(square.left, square.top, size, size, memory, 0, 0, SRCCOPY);
	memory.SelectBitmap(old);
}
