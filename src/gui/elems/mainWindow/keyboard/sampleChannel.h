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

#ifndef GE_SAMPLE_CHANNEL_H
#define GE_SAMPLE_CHANNEL_H

#include "src/glue/channel.h"
#include "src/gui/elems/mainWindow/keyboard/channel.h"

namespace giada::v
{
class geImageButton;
class geSampleChannelMode;
class geSampleChannel : public geChannel
{
public:
	geSampleChannel(int x, int y, int w, int h, const c::channel::Channel&);

	void resize(int x, int y, int w, int h) override;

	int  getMinimumHeight() const override;
	void refresh() override;
	void update() override;

	geSampleChannelMode* modeBox;
	geImageButton*       readActionsBtn;

private:
	void openMenu();
	void readActions();
};
} // namespace giada::v

#endif
