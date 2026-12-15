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

#ifndef GE_CHANNEL_BUTTON_H
#define GE_CHANNEL_BUTTON_H

#include "src/gui/elems/playButton.h"
#include <FL/Fl_SVG_Image.H>
#include <memory>

namespace giada::c::channel
{
class Channel;
}

namespace giada::v
{
class geChannelButton : public gePlayButton
{
public:
	geChannelButton(const c::channel::Channel&);

	virtual void refresh();
	virtual void update() {};

	void draw() override;

	void setInputRecordState();
	void setActionRecordState();

protected:
	const c::channel::Channel& m_channel;

private:
	std::unique_ptr<Fl_SVG_Image> m_imgExtraOuputs;
};
} // namespace giada::v

#endif
