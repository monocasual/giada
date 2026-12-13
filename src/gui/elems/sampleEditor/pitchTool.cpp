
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

#include "src/gui/elems/sampleEditor/pitchTool.h"
#include "src/deps/mcl-utils/src/string.hpp"
#include "src/glue/channel.h"
#include "src/gui/dialogs/sampleEditor.h"
#include "src/gui/elems/basics/box.h"
#include "src/gui/elems/basics/choice.h"
#include "src/gui/elems/basics/divider.h"
#include "src/gui/elems/basics/input.h"
#include "src/gui/elems/basics/menu.h"
#include "src/gui/elems/basics/textButton.h"
#include "src/gui/graphics.h"
#include "src/gui/ui.h"
#include "src/utils/gui.h"
#include <fmt/core.h>
#include <fmt/format.h>

extern giada::v::Ui* g_ui;

namespace utils = mcl::utils;

namespace giada::v
{
namespace
{
enum class AdjustMenu
{
	SPREAD_TO_BAR = 1,
	SPREAD_TO_SONG,
	INCREASE_SEMITONE,
	DECREASE_SEMITONE,
	RESET_ALL
};
} // namespace

/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */

gePitchTool::gePitchTool(const c::sampleEditor::Data& d)
: geFlex(Direction::HORIZONTAL, G_GUI_INNER_MARGIN)
, m_data(d)
{
	m_playbackModeLabel = new geBox("Mode", FL_ALIGN_CENTER);
	m_playbackMode      = new geChoice();
	m_quality           = new geChoice();
	m_pitchLabel        = new geBox(g_ui->getI18Text(LangMap::SAMPLEEDITOR_PITCH), FL_ALIGN_CENTER);
	m_pitch             = new geInput();
	m_timeLabel         = new geBox("Time", FL_ALIGN_CENTER);
	m_time              = new geInput();
	m_adjust            = new geTextButton("Adjust...");

	addWidget(m_playbackModeLabel, 50);
	addWidget(m_playbackMode, 70);
	addWidget(new geBox("Quality", FL_ALIGN_CENTER), 50);
	addWidget(m_quality, 70);
	addWidget(m_pitchLabel, 50);
	addWidget(m_pitch, 70);
	addWidget(m_timeLabel, 50);
	addWidget(m_time, 70);
	addWidget(new geBox(), G_GUI_INNER_MARGIN);
	addWidget(new geDivider(G_COLOR_GREY_3), 1);
	addWidget(new geBox(), G_GUI_INNER_MARGIN);
	addWidget(m_adjust, 70);

	end();

	m_pitch->setType(FL_FLOAT_INPUT);
	m_pitch->setWhen(FL_WHEN_RELEASE | FL_WHEN_ENTER_KEY); // on focus lost or enter key
	m_pitch->onChange = [this](const std::string& val)
	{
		c::channel::setChannelPitch(m_data.channelId, utils::string::toFloat(val), Thread::MAIN);
	};

	m_adjust->onClick = [this]()
	{
		geMenu menu;
		menu.addItem(ID{AdjustMenu::SPREAD_TO_BAR}, "Spread sample to bar");
		menu.addItem(ID{AdjustMenu::SPREAD_TO_SONG}, "Spread sample to song");
		menu.addItem(ID{AdjustMenu::INCREASE_SEMITONE}, "+1 Semitone");
		menu.addItem(ID{AdjustMenu::DECREASE_SEMITONE}, "−1 Semitone");
		menu.addItem(ID{AdjustMenu::RESET_ALL}, "Reset all");

		menu.onSelect = [this](ID id)
		{
			if (id == AdjustMenu::SPREAD_TO_BAR)
				spreadSampleToLength(m_data.getFramesInBar());
			else if (id == AdjustMenu::SPREAD_TO_SONG)
				spreadSampleToLength(m_data.getFramesInLoop());
			else if (id == AdjustMenu::INCREASE_SEMITONE)
				c::channel::increasePitchBySemitone(m_data.channelId);
			else if (id == AdjustMenu::DECREASE_SEMITONE)
				c::channel::decreasePitchBySemitone(m_data.channelId);
			else if (id == AdjustMenu::RESET_ALL)
			{
				c::channel::setChannelPitch(m_data.channelId, G_DEFAULT_PITCH, Thread::MAIN);
				c::channel::setChannelTime(m_data.channelId, G_DEFAULT_TIME);
			}
		};

		menu.popup();
	};

	m_playbackMode->addItem("Tape", static_cast<int>(PlaybackMode::TAPE));
	m_playbackMode->addItem("Elastic", static_cast<int>(PlaybackMode::ELASTIC));
	m_playbackMode->onChange = [this](int id)
	{
		c::channel::setChannelPlaybackMode(m_data.channelId, static_cast<PlaybackMode>(id));
		updateInputStates();
	};

	m_quality->onChange = [this](int id)
	{
		if (m_data.playbackMode == PlaybackMode::ELASTIC)
			c::channel::setStretcherQuality(m_data.channelId, static_cast<StretcherQuality>(id));
		else
			c::channel::setResamplerQuality(m_data.channelId, static_cast<ResamplerQuality>(id));
		updateInputStates();
	};

	m_time->setType(FL_FLOAT_INPUT);
	m_time->setWhen(FL_WHEN_RELEASE | FL_WHEN_ENTER_KEY); // on focus lost or enter key
	m_time->onChange = [this](const std::string& val)
	{
		c::channel::setChannelTime(m_data.channelId, utils::string::toFloat(val));
	};

	update(m_data);
}

/* -------------------------------------------------------------------------- */

void gePitchTool::update(const c::sampleEditor::Data& data)
{
	const Sample& sample = data.getSample();
	m_playbackMode->showItem(static_cast<int>(data.playbackMode));

	m_quality->clear();
	if (data.playbackMode == PlaybackMode::ELASTIC)
	{
		m_quality->addItem("Fast", static_cast<int>(StretcherQuality::FAST));
		m_quality->addItem("Normal", static_cast<int>(StretcherQuality::NORMAL));
		m_quality->addItem("High", static_cast<int>(StretcherQuality::HIGH));
		m_quality->addItem("Best", static_cast<int>(StretcherQuality::BEST));
		m_quality->showItem(static_cast<int>(data.stretcherQuality));
	}
	else
	{
		m_quality->addItem(g_ui->getI18Text(LangMap::CONFIG_AUDIO_RESAMPLING_SINCBEST), static_cast<int>(ResamplerQuality::SINC_BEST));
		m_quality->addItem(g_ui->getI18Text(LangMap::CONFIG_AUDIO_RESAMPLING_SINCMEDIUM), static_cast<int>(ResamplerQuality::SINC_MEDIUM));
		m_quality->addItem(g_ui->getI18Text(LangMap::CONFIG_AUDIO_RESAMPLING_SINCBASIC), static_cast<int>(ResamplerQuality::SINC_FASTEST));
		m_quality->addItem(g_ui->getI18Text(LangMap::CONFIG_AUDIO_RESAMPLING_ZEROORDER), static_cast<int>(ResamplerQuality::ZERO_ORDER_HOLD));
		m_quality->addItem(g_ui->getI18Text(LangMap::CONFIG_AUDIO_RESAMPLING_LINEAR), static_cast<int>(ResamplerQuality::LINEAR));
		m_quality->showItem(static_cast<int>(data.resamplerQuality));
	}

	m_pitch->setValue(fmt::format("{:.4f}", sample.pitch)); // 4 digits
	m_time->setValue(fmt::format("{:.4f}", sample.time));   // 4 digits
	updateInputStates();
}

/* -------------------------------------------------------------------------- */

void gePitchTool::updateInputStates()
{
	const auto currentPlaybackMode = static_cast<PlaybackMode>(m_playbackMode->getSelectedId());
	u::gui::setActive(m_time, currentPlaybackMode == PlaybackMode::ELASTIC);
}

/* -------------------------------------------------------------------------- */

void gePitchTool::spreadSampleToLength(Frame length)
{
	const auto currentPlaybackMode = static_cast<PlaybackMode>(m_playbackMode->getSelectedId());
	if (currentPlaybackMode == PlaybackMode::TAPE)
	{
		const float value = m_data.getSample().range.getLength() / static_cast<float>(length);
		c::channel::setChannelPitch(m_data.channelId, value, Thread::MAIN);
	}
	else
	{
		const float value = length / static_cast<float>(m_data.getSample().range.getLength());
		c::channel::setChannelTime(m_data.channelId, value);
	}
}

} // namespace giada::v
