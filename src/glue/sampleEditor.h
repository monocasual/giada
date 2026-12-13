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

#ifndef G_GLUE_SAMPLE_EDITOR_H
#define G_GLUE_SAMPLE_EDITOR_H

#include "src/core/model/channelView.h"
#include "src/core/model/modelView.h"
#include "src/core/types.h"
#include "src/core/waveFx.h"
#include "src/deps/geompp/src/range.hpp"
#include "src/scene.h"
#include "src/types.h"
#include <optional>
#include <string>

/* giada::c::sampleEditor
Functions to interact with the Sample Editor. */

namespace giada::m
{
class Wave;
} // namespace giada::m

namespace giada::v
{
class gdSampleEditor;
}

namespace giada::c::sampleEditor
{
struct Data
{
	Data(const m::model::ModelView&, ID channelId);

	bool                  isValid() const;
	ChannelStatus         getPreviewStatus() const;
	Frame                 getPreviewTracker() const;
	Frame                 getFramesInBar() const;
	Frame                 getFramesInLoop() const;
	Sample                getSample() const;
	const m::model::Wave* getWave() const;

	ID               channelId;
	Scene            scene;
	std::string      name;
	float            volume;
	float            pan;
	PlaybackMode     playbackMode;
	StretcherQuality stretcherQuality;
	ResamplerQuality resamplerQuality;
	Frame            waveSize;
	int              waveBits;
	float            waveDuration;
	int              waveRate;
	std::string      wavePath;
	bool             isLogical;

private:
	friend void update(Data&);

	void update(const m::model::ModelView&);

	std::optional<m::model::ModelView>         m_view;
	std::optional<m::model::SampleChannelView> m_sampleChannelView;
	std::optional<m::model::SampleChannelView> m_previewChannelView;
};

/* getData
Returns a Data object filled with data from a channel. */

Data getData(ID channelId);

/* update
Updates an existing Data object with current model data. */

void update(Data&);

/* getWindow
Returns a pointer to the Sample Editor window. Null if window is not visible. */

v::gdSampleEditor* getWindow();

/* setRange
Sets start/end points in the sample editor. */

void setRange(ID channelId, FrameRange);

void cut(ID channelId, Frame a, Frame b);
void copy(ID channelId, Frame a, Frame b);
void paste(ID channelId, Frame a);

void trim(ID channelId, Frame a, Frame b);
void reverse(ID channelId, Frame a, Frame b);
void normalize(ID channelId, Frame a, Frame b);
void silence(ID channelId, Frame a, Frame b);
void fade(ID channelId, Frame a, Frame b, m::wfx::Fade type);
void smoothEdges(ID channelId, Frame a, Frame b);
void shift(ID channelId, Frame offset);
void reload(ID channelId);
void setStretcherQuality(ID channelId, StretcherQuality);

void setLoop(bool);
void preparePreview(ID channelId);
void togglePreview();
void setPreviewTracker(Frame f);
void cleanupPreview();

/* toNewChannel
Copies the selected range into a new sample channel. */

void toNewChannel(ID channelId, Frame a, Frame b);
} // namespace giada::c::sampleEditor

#endif
