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

#include "src/core/model/assets.h"
#include "src/core/model/tracks.h"
#include "src/core/plugins/pluginFactory.h"
#include "src/core/plugins/pluginManager.h"
#include "src/core/waveFactory.h"

namespace giada::m::model
{
void Assets::init()
{
	waves.clear();
	plugins.clear();
	channelsParameters.clear();
	channelsRendering.clear();
}

/* -------------------------------------------------------------------------- */

LoadState Assets::load(
    const Patch&                          patch,
    std::vector<std::shared_ptr<Plugin>>& pluginsPtrs,
    int                                   sampleRate,
    int                                   bufferSize,
    ResamplerQuality                      rsmpQuality)
{
	init();

	LoadState state{patch};

	for (const Patch::Channel& pchannel : patch.channels)
	{
		channelsParameters.set(pchannel.id, std::make_shared<model::Channel::Parameters>(pchannel));
		channelsRendering.set(pchannel.id, std::make_shared<model::Channel::Rendering>(
		    pchannel.type, sampleRate, bufferSize, pchannel.resamplerQuality, pchannel.stretcherQuality));
	}

	for (std::size_t i = 0; const Patch::Plugin& pplugin : patch.plugins)
	{
		const auto plugin   = pluginsPtrs.at(i++);
		const ID   pluginId = plugin->id;

		if (!plugin->valid)
			state.missingPlugins.emplace(pplugin.juceId);
		plugins.set(pluginId, std::move(plugin));
	}

	for (const Patch::Wave& pwave : patch.waves)
	{
		std::shared_ptr<Wave> wave = waveFactory::deserializeWave(pwave, sampleRate, rsmpQuality);
		if (wave != nullptr)
		{
			const ID waveId = wave->id;
			waves.set(waveId, std::move(wave));
		}
		else
			state.missingWaves.push_back(pwave.path);
	}

	return state;
}

/* -------------------------------------------------------------------------- */

void Assets::store(Patch& patch, const Tracks& tracks) const
{
	for (const auto& [_, plugin] : plugins)
		patch.plugins.push_back(pluginFactory::serializePlugin(*plugin));

	tracks.forEachSample([&patch](const Sample& sample)
	{
		if (sample.waveId.isValid())
			patch.waves.push_back(waveFactory::serializeWave(sample.waveId, sample.wavePath));
	});
}
} // namespace giada::m::model
