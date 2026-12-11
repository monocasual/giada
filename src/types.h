/* -----------------------------------------------------------------------------
 *
 * Giada - Your Hardcore Loopmachine
 *
 * -----------------------------------------------------------------------------
 *
 * Copyright (C) 2010-2026 Giovanni A. Zuliani | Monocasual Laboratories
 *
 * This file is part of Giada - Your Hardcore Loopmachine.
 *
 * Giada - Your Hardcore Loopmachine is free software: you can
 * redistribute it and/or modify it under the terms of the GNU General
 * Public License as published by the Free Software Foundation, either
 * version 3 of the License, or (at your option) any later version.
 *
 * Giada - Your Hardcore Loopmachine is distributed in the hope that it
 * will be useful, but WITHOUT ANY WARRANTY; without even the implied
 * warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Giada - Your Hardcore Loopmachine. If not, see
 * <http://www.gnu.org/licenses/>.
 *
 * -------------------------------------------------------------------------- */

#ifndef G_TYPES_H
#define G_TYPES_H

#include "src/const.h"
#include <array>
#include <string>

namespace giada::m
{
class Wave;
}

namespace giada
{
template <typename T>
using SceneArray = std::array<T, G_MAX_NUM_SCENES>;

enum class PluginSortMethod : int
{
	NAME = 0,
	CATEGORY,
	MANUFACTURER,
	FORMAT
};

enum class PluginSortDir : int
{
	ASC = 0,
	DESC
};

enum class SceneStatus
{
	IDLE,
	CHANGING
};

enum class PlaybackMode
{
	TAPE,
	ELASTIC
};

enum class ResamplerQuality
{
	SINC_BEST       = 0,
	SINC_MEDIUM     = 1,
	SINC_FASTEST    = 2,
	ZERO_ORDER_HOLD = 3,
	LINEAR          = 4
};

enum class StretcherQuality
{
	FAST = 0, // Cheapest pitch mode, lowest CPU, for scrubbing/preview only
	NORMAL,   // Safe for live pitch changes, good realtime default
	HIGH,     // Safe for live pitch changes, higher quality, more CPU
	BEST      // Max quality, assumes pitch is held steady during a given stretch
};

struct PluginSortMode
{
	PluginSortMethod method;
	PluginSortDir    dir;
};

struct PluginInfo
{
	std::string juceId;
	std::string name;
	std::string category;
	std::string manufacturerName;
	std::string format;
	bool        isInstrument;
	bool        exists;
	bool        isKnown;
};

/* Peak
Audio peak information for two In/Out channels. */

struct Peak
{
	float left;
	float right;
};

/* Sample
Struct that represents a single Wave and its properties. No wave and invalid
range by default. */

struct Sample
{
	ID           waveId;
	std::string  wavePath;
	FrameRange   range;
	Frame        shift        = 0;
	float        pitch        = 1.0;
	float        time         = 1.0;
	PlaybackMode playbackMode = PlaybackMode::TAPE;
};

struct TimeSignature
{
	int beats = G_DEFAULT_BEATS;
	int bars  = G_DEFAULT_BARS;
};
} // namespace giada

#endif
