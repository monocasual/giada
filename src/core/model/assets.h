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

#ifndef G_MODEL_ASSETS_H
#define G_MODEL_ASSETS_H

#include "src/core/model/channel.h"
#include "src/core/model/loadState.h"
#include "src/core/model/mixer.h"
#include "src/core/model/plugin.h"
#include "src/core/model/wave.h"
#include "src/deps/realtime-model/RealtimeAssetMap.hpp"

namespace giada::m
{
class PluginManager;
}

namespace giada::m::model
{
class Tracks;

struct Assets
{
	void init();

	LoadState load(
	    const Patch&,
	    std::vector<std::shared_ptr<Plugin>>& plugins,
	    int                                   sampleRate,
	    int                                   bufferSize,
	    Resampler::Quality);

	void store(Patch&, const Tracks&) const;

	mcl::RealtimeAssetMap<ID, Wave>                waves;
	mcl::RealtimeAssetMap<ID, Plugin>              plugins;
	mcl::RealtimeAssetMap<ID, Channel::Parameters> channelsParameters;
	mcl::RealtimeAssetMap<ID, Channel::Rendering>  channelsRendering;
	std::shared_ptr<const Mixer::Rendering>        mixerRendering;
};
} // namespace giada::m::model

#endif
