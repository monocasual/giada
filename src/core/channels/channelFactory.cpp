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

#include "src/core/channels/channelFactory.h"
#include "src/core/conf.h"
#include "src/core/patch.h"
#include "src/core/plugins/pluginHost.h"
#include "src/deps/mcl-utils/src/container.hpp"
#include <cassert>
#include <memory>

namespace utils = mcl::utils;

namespace giada::m::channelFactory
{
namespace
{
IdManager channelId_;

/* -------------------------------------------------------------------------- */

std::tuple<
    std::shared_ptr<model::Channel::Parameters>,
    std::shared_ptr<model::Channel::Rendering>>
makeShared_(ChannelType type, int sampleRate, int bufferSize, ResamplerQuality resamplerQuality,
    StretcherQuality stretcherQuality)
{
	auto parameters = std::make_shared<model::Channel::Parameters>();
	auto rendering  = std::make_shared<model::Channel::Rendering>(type, sampleRate, bufferSize, resamplerQuality, stretcherQuality);

	return {parameters, rendering};
}
} // namespace

/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */

ID getNextId()
{
	return channelId_.getNext();
}

/* -------------------------------------------------------------------------- */

void reset()
{
	channelId_ = IdManager();
}

/* -------------------------------------------------------------------------- */

Data create(ID channelId, ChannelType type, int length, int sampleRate, int bufferSize,
    bool overdubProtection)
{
	channelId = channelId_.generate(channelId);

	model::Channel         ch               = model::Channel(type, channelId, length);
	const StretcherQuality stretcherQuality = ch.sampleChannel ? ch.sampleChannel->stretcherQuality : StretcherQuality::FAST;
	const ResamplerQuality resamplerQuality = ch.sampleChannel ? ch.sampleChannel->resamplerQuality : ResamplerQuality::LINEAR;
	auto [parameters, rendering]            = makeShared_(type, sampleRate, bufferSize, resamplerQuality, stretcherQuality);

	if (ch.sampleChannel)
		ch.sampleChannel->overdubProtection = overdubProtection;

	return {ch, parameters, rendering};
}

/* -------------------------------------------------------------------------- */

Data create(const model::Channel& o, int sampleRate, int bufferSize)
{
	const StretcherQuality stretcherQuality = o.sampleChannel ? o.sampleChannel->stretcherQuality : StretcherQuality::FAST;
	const ResamplerQuality resamplerQuality = o.sampleChannel ? o.sampleChannel->resamplerQuality : ResamplerQuality::LINEAR;
	auto [parameters, rendering]            = makeShared_(o.type, sampleRate, bufferSize, resamplerQuality, stretcherQuality);
	model::Channel ch                       = model::Channel(o);

	ch.id = channelId_.generate();

	return {ch, parameters, rendering};
}

/* -------------------------------------------------------------------------- */

model::Channel deserializeChannel(const Patch::Channel& pch, float samplerateRatio,
    const SceneArray<Sample>& samples)
{
	channelId_.set(pch.id);
	return model::Channel(pch, samplerateRatio, samples);
}

/* -------------------------------------------------------------------------- */

const Patch::Channel serializeChannel(const model::Channel& c)
{
	Patch::Channel pc;

	for (const ID id : c.plugins)
		pc.pluginIds.push_back(id);

	pc.id                = c.id;
	pc.type              = c.type;
	pc.height            = c.height;
	pc.key               = c.key;
	pc.mute              = c.isMuted();
	pc.solo              = c.isSoloed();
	pc.volume            = c.volume;
	pc.pan               = c.pan.asFloat();
	pc.readActions       = false; // TODO - c.shared->readActions.load();
	pc.armed             = c.armed;
	pc.sendToMaster      = c.sendToMaster;
	pc.extraOutputs      = c.extraOutputs;
	pc.midiIn            = c.midiInput.enabled;
	pc.midiInFilter      = c.midiInput.filter;
	pc.midiInKeyPress    = c.midiInput.keyPress.getValue();
	pc.midiInKeyRel      = c.midiInput.keyRelease.getValue();
	pc.midiInKill        = c.midiInput.kill.getValue();
	pc.midiInArm         = c.midiInput.arm.getValue();
	pc.midiInVolume      = c.midiInput.volume.getValue();
	pc.midiInMute        = c.midiInput.mute.getValue();
	pc.midiInSolo        = c.midiInput.solo.getValue();
	pc.midiInReadActions = c.midiInput.readActions.getValue();
	pc.midiInPitch       = c.midiInput.pitch.getValue();
	pc.midiOutL          = c.midiLightning.enabled;
	pc.midiOutLplaying   = c.midiLightning.playing.getValue();
	pc.midiOutLmute      = c.midiLightning.mute.getValue();
	pc.midiOutLsolo      = c.midiLightning.solo.getValue();
	pc.names             = c.getNames();

	if (c.type == ChannelType::SAMPLE)
	{
		for (const std::size_t i : utils::container::range(G_MAX_NUM_SCENES))
		{
			const Sample& sample = c.sampleChannel->getSample(Scene{i});
			pc.samples[i]        = {
			           .waveId = sample.waveId,
			           .range  = sample.range,
			           .shift  = sample.shift,
			           .pitch  = sample.pitch,
			           .time   = sample.time};
		}
		pc.mode              = c.sampleChannel->mode;
		pc.playbackMode      = c.sampleChannel->playbackMode;
		pc.stretcherQuality  = c.sampleChannel->stretcherQuality;
		pc.resamplerQuality  = c.sampleChannel->resamplerQuality;
		pc.midiInVeloAsVol   = c.sampleChannel->velocityAsVol;
		pc.inputMonitor      = c.sampleChannel->inputMonitor;
		pc.overdubProtection = c.sampleChannel->overdubProtection;
	}
	else if (c.type == ChannelType::MIDI)
	{
		pc.midiOut     = c.midiChannel->outputEnabled;
		pc.midiOutChan = c.midiChannel->outputFilter;
	}

	return pc;
}
} // namespace giada::m::channelFactory
