//       _________ __                 __
//      /   _____//  |_____________ _/  |______     ____  __ __  ______
//      \_____  \\   __\_  __ \__  \\   __\__  \   / ___\|  |  \/  ___/
//      /        \|  |  |  | \// __ \|  |  / __ \_/ /_/  >  |  /\___ |
//     /_______  /|__|  |__|  (____  /__| (____  /\___  /|____//____  >
//             \/                  \/          \//_____/            \/
//  ______________________                           ______________________
//                        T H E   W A R   B E G I N S
//         Stratagus - A free fantasy real time strategy game engine
//
/**@name qol_autocast_draw.cpp - The look of a QoL autocast button (QOL-AUTOCAST). */
//
//      This program is free software; you can redistribute it and/or modify
//      it under the terms of the GNU General Public License as published by
//      the Free Software Foundation; only version 2 of the License.
//
//      This program is distributed in the hope that it will be useful,
//      but WITHOUT ANY WARRANTY; without even the implied warranty of
//      MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//      GNU General Public License for more details.
//

#include "stratagus.h"

#include "qol_autocast.h"

#include "video.h"

#include <SDL.h>

#include <algorithm>
#include <cmath>

// Owner decision 102.8 (look B): a gold dashed frame running round the button and gold sparks
// rising from the picture while autocast is on; a dark sector, shrinking clockwise, while the
// autocast cooldown runs; the hold ring while a finger fills it. UI only: the time is the wall
// clock (SDL_GetTicks), never the game's random numbers.

namespace
{

constexpr SDL_Color Gold = {239, 159, 39, 255};
constexpr SDL_Color Spark = {250, 199, 117, 255};
constexpr Uint32 FrameLoopMs = 1200;  /// one dash travels once round the button
constexpr Uint32 SparkLifeMs = 900;   /// a spark rises half the button and fades
constexpr int SparkCount = 8;

/// Fill a stretch [from, to) of the button's edge, measured clockwise from the top-left corner,
/// as a band `th` thick on the inside of the edge.
void FillEdgeStretch(const SDL_Rect &r, int th, int from, int to)
{
	const int top = r.w;
	const int right = top + r.h;
	const int bottom = right + r.w;
	const int perimeter = bottom + r.h;
	from = std::clamp(from, 0, perimeter);
	to = std::clamp(to, 0, perimeter);
	auto fill = [](int x, int y, int w, int h) {
		if (w > 0 && h > 0) {
			const SDL_Rect band{x, y, w, h};
			SDL_RenderFillRect(TheRenderer, &band);
		}
	};
	// top, left to right
	if (from < top) {
		fill(r.x + from, r.y, std::min(to, top) - from, th);
	}
	// right, top to bottom
	if (to > top && from < right) {
		const int a = std::max(from, top) - top;
		const int b = std::min(to, right) - top;
		fill(r.x + r.w - th, r.y + a, th, b - a);
	}
	// bottom, right to left
	if (to > right && from < bottom) {
		const int a = std::max(from, right) - right;
		const int b = std::min(to, bottom) - right;
		fill(r.x + r.w - b, r.y + r.h - th, b - a, th);
	}
	// left, bottom to top
	if (to > bottom) {
		const int a = std::max(from, bottom) - bottom;
		const int b = std::min(to, perimeter) - bottom;
		fill(r.x, r.y + r.h - b, th, b - a);
	}
}

/// The clockwise angle of a point from 12 o'clock round the button's centre, 0..1
double TurnOf(const SDL_Rect &r, int x, int y)
{
	const double dx = x + 0.5 - (r.x + r.w / 2.0);
	const double dy = y + 0.5 - (r.y + r.h / 2.0);
	double turn = std::atan2(dx, -dy) / (2.0 * M_PI);
	return turn < 0 ? turn + 1.0 : turn;
}

/// Fill, in blocks of `step` pixels, the part of the button whose turn passes `inside`; with
/// `band` > 0 only the outer band of that width
template <typename Inside>
void FillByTurn(const SDL_Rect &r, int step, int band, Inside inside)
{
	for (int y = r.y; y < r.y + r.h; y += step) {
		int runStart = -1;
		for (int x = r.x; x <= r.x + r.w; x += step) {
			bool in = false;
			if (x < r.x + r.w) {
				const bool inBand = band <= 0 || x < r.x + band || x >= r.x + r.w - band
				                    || y < r.y + band || y >= r.y + r.h - band;
				in = inBand && inside(TurnOf(r, x, y));
			}
			if (in && runStart < 0) {
				runStart = x;
			} else if (!in && runStart >= 0) {
				const SDL_Rect run{runStart, y, std::min(x, r.x + r.w) - runStart, std::min(step, r.y + r.h - y)};
				SDL_RenderFillRect(TheRenderer, &run);
				runStart = -1;
			}
		}
	}
}

} // namespace

void QolDrawAutoCastOverlay(const SDL_Rect &cell, bool on, int coolLeft, int coolTotal, int ringProgress)
{
	if (TheRenderer == nullptr || cell.w <= 4 || cell.h <= 4) {
		return;
	}
	Uint8 oldR;
	Uint8 oldG;
	Uint8 oldB;
	Uint8 oldA;
	SDL_BlendMode oldMode = SDL_BLENDMODE_NONE;
	SDL_GetRenderDrawColor(TheRenderer, &oldR, &oldG, &oldB, &oldA);
	SDL_GetRenderDrawBlendMode(TheRenderer, &oldMode);
	SDL_SetRenderDrawBlendMode(TheRenderer, SDL_BLENDMODE_BLEND);

	const Uint32 now = SDL_GetTicks();
	const int th = std::max(2, cell.w / 22);
	const int step = std::max(1, cell.w / 48);

	if (coolLeft > 0 && coolTotal > 0) {
		// The part still to wait: from where the sweep has reached, clockwise to 12 o'clock.
		const double done = 1.0 - std::min(1.0, double(coolLeft) / coolTotal);
		SDL_SetRenderDrawColor(TheRenderer, 0, 0, 0, 150);
		FillByTurn(cell, step, 0, [done](double turn) { return turn >= done; });
	}
	if (on) {
		const int perimeter = 2 * (cell.w + cell.h);
		const int dash = std::max(4, cell.w * 30 / 100);
		const int period = dash + std::max(3, cell.w * 18 / 100);
		const int offset = static_cast<int>((now % FrameLoopMs) * perimeter / FrameLoopMs);
		SDL_SetRenderDrawColor(TheRenderer, Gold.r, Gold.g, Gold.b, Gold.a);
		for (int start = offset - perimeter; start < perimeter; start += period) {
			// a dash that crosses the top-left corner is drawn in its two parts
			const int a = start;
			const int b = start + dash;
			if (b <= 0) {
				continue;
			}
			FillEdgeStretch(cell, th, a, b);
			if (a < 0) {
				FillEdgeStretch(cell, th, perimeter + a, perimeter);
			}
		}
		for (int k = 0; k < SparkCount; ++k) {
			const Uint32 phase = now + static_cast<Uint32>(k) * (SparkLifeMs / SparkCount);
			const double life = double(phase % SparkLifeMs) / SparkLifeMs;
			const Uint32 round = phase / SparkLifeMs;
			const int span = std::max(1, cell.w - 2 * th - th);
			const int x = cell.x + th + static_cast<int>((round * 53 + k * 37) % span);
			const int y = cell.y + cell.h - th - static_cast<int>(life * cell.h / 2);
			SDL_SetRenderDrawColor(TheRenderer, Spark.r, Spark.g, Spark.b, static_cast<Uint8>(255 * (1.0 - life)));
			const SDL_Rect spark{x, y, th, th};
			SDL_RenderFillRect(TheRenderer, &spark);
		}
	} else {
		// Off: still gold corners, so the button shows it can autocast (the WC3 corners, owner 2026-11-04).
		const int perimeter = 2 * (cell.w + cell.h);
		const int arm = std::max(3, cell.w * 22 / 100);
		SDL_SetRenderDrawColor(TheRenderer, Gold.r, Gold.g, Gold.b, Gold.a);
		for (const int corner : {0, cell.w, cell.w + cell.h, 2 * cell.w + cell.h}) {
			if (corner == 0) {
				FillEdgeStretch(cell, th, 0, arm);
				FillEdgeStretch(cell, th, perimeter - arm, perimeter);
			} else {
				FillEdgeStretch(cell, th, corner - arm, corner + arm);
			}
		}
	}
	if (ringProgress >= 0) {
		const double full = std::min(1000, ringProgress) / 1000.0;
		SDL_SetRenderDrawColor(TheRenderer, 255, 255, 255, 220);
		FillByTurn(cell, step, th + th / 2, [full](double turn) { return turn < full; });
	}

	SDL_SetRenderDrawColor(TheRenderer, oldR, oldG, oldB, oldA);
	SDL_SetRenderDrawBlendMode(TheRenderer, oldMode);
}
