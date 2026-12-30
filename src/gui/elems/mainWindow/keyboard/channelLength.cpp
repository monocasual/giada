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

#include "src/gui/elems/mainWindow/keyboard/channelLength.h"
#include "src/deps/geompp/src/rect.hpp"
#include "src/glue/channel.h"
#include "src/gui/const.h"
#include "src/gui/drawing.h"
#include <algorithm>

namespace giada::v
{
geChannelLength::geChannelLength(const c::channel::Channel& c)
: Fl_Box(0, 0, 0, 0)
, m_channel(c)
{
}

/* -------------------------------------------------------------------------- */

void geChannelLength::draw()
{
	const geompp::Rect<int> bounds = {x(), y(), w(), h()};

	drawRectf(bounds, G_COLOR_GREY_2);

	const int currentBeat = getCurrentBeat();

	const int left  = x() + (currentBeat * w()) / m_channel.length;
	const int right = x() + ((currentBeat + 1) * w()) / m_channel.length;

	drawRectf({left, y(), right - left, h()}, G_COLOR_LIGHT_2);
}

/* -------------------------------------------------------------------------- */

int geChannelLength::getCurrentBeat() const
{
	/* Bar moves only if channel is PLAY or ENDING status. */

	if (!m_channel.isPlaying())
		return 0;

	/* For sample channels, also respect loop mode and read actions. */

	if (m_channel.sampleChannel && !m_channel.sampleChannel->isLoop && !m_channel.getReadActions())
		return 0;

	return m_channel.getCurrentBeat();
}
} // namespace giada::v
