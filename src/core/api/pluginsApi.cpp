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

#include "src/core/api/pluginsApi.h"
#include "src/core/channels/channelManager.h"
#include "src/core/engine.h"
#include "src/core/kernelAudio.h"
#include "src/core/mixer.h"
#include "src/core/model/model.h"
#include "src/core/plugins/pluginFactory.h"
#include "src/deps/mcl-utils/src/container.hpp"
#include "src/deps/mcl-utils/src/fs.hpp"
#include "src/utils/fs.h"

namespace utils = mcl::utils;

namespace giada::m
{
PluginsApi::PluginsApi(model::Model& m, PluginManager& pm, PluginHost& ph)
: m_model(m)
, m_pluginManager(pm)
, m_pluginHost(ph)
{
}

/* -------------------------------------------------------------------------- */

bool PluginsApi::hasEditor(ID pluginId) const
{
	return m_model.read().getAssets().plugins.get(pluginId)->hasEditor();
}

/* -------------------------------------------------------------------------- */

std::vector<PluginInfo> PluginsApi::getInfo() const
{
	return m_pluginManager.getPluginsInfo();
}

/* -------------------------------------------------------------------------- */

int PluginsApi::countAvailablePlugins() const
{
	return m_pluginManager.countAvailablePlugins();
}

/* -------------------------------------------------------------------------- */

void PluginsApi::add(const std::string& juceId, ID channelId)
{
	const auto view       = m_model.read();
	const int  sampleRate = view.getDocument().kernelAudio.samplerate;
	const int  bufferSize = view.getDocument().kernelAudio.buffersize;

	/* Plug-ins must be created on the main thread. */

	auto     plugin   = m_pluginManager.makePlugin(juceId, sampleRate, bufferSize);
	const ID pluginId = plugin->id;

	m_model.write(model::SwapType::HARD, [channelId, pluginId, plugin](model::ModelEdit& edit)
	{
		auto& doc    = edit.getDocument();
		auto& assets = edit.getAssets();

		if (pluginId.isValid())
		{
			doc.pluginMidiMapping.init(*plugin);
			assets.plugins.set(pluginId, plugin);
		}

		doc.tracks.getChannel(channelId).plugins.push_back(pluginId);
	});
}

/* -------------------------------------------------------------------------- */

void PluginsApi::swap(ID pluginId1, ID pluginId2, ID channelId)
{
	m_pluginHost.swapPlugins(pluginId1, pluginId2, channelId);
}

/* -------------------------------------------------------------------------- */

void PluginsApi::sort(PluginSortMode mode)
{
	m_pluginManager.sortPlugins(mode);
}

/* -------------------------------------------------------------------------- */

void PluginsApi::free(ID pluginId, ID channelId)
{
	m_model.write(model::SwapType::HARD,
	    [pluginId, channelId](model::ModelEdit& edit)
	{
		model::Document& doc    = edit.getDocument();
		model::Assets&   assets = edit.getAssets();
		utils::container::removeIf(doc.tracks.getChannel(channelId).plugins, [pluginId](ID id)
		{ return id == pluginId; });

		assets.plugins.remove(pluginId);
		doc.pluginMidiMapping.remove(pluginId);
	});
}

/* -------------------------------------------------------------------------- */

void PluginsApi::setProgram(ID pluginId, int programIndex)
{
	m_pluginHost.setPluginProgram(pluginId, programIndex);
}

/* -------------------------------------------------------------------------- */

void PluginsApi::toggleBypass(ID pluginId)
{
	m_pluginHost.toggleBypass(pluginId);
}

/* -------------------------------------------------------------------------- */

void PluginsApi::setParameter(ID pluginId, int paramIndex, float value)
{
	m_pluginHost.setPluginParameter(pluginId, paramIndex, value);
}

/* -------------------------------------------------------------------------- */

void PluginsApi::scan(const std::string& dir, const std::function<bool(float)>& progress)
{
	m_pluginManager.scanDirs(dir, progress);
	m_pluginManager.saveList(utils::fs::join(u::fs::getConfigDirPath(), "plugins.xml"));
}
} // namespace giada::m
