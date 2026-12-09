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

#include "src/core/model/model.h"
#include "src/core/plugins/pluginFactory.h"
#include "src/core/plugins/pluginManager.h"
#include "src/core/waveFactory.h"
#include <unordered_set>
#include <utility>

namespace giada::m::model
{
ModelView Model::read() const
{
	return ModelView(m_realtimeModel.getSnapshot());
}

/* -------------------------------------------------------------------------- */

void Model::reset()
{
	m_realtimeModel.getParameters().reset();

	m_realtimeModel.writeDocumentAndAssets(SwapType::HARD,
	    [](Document& document, Assets& assets)
	{
		const auto kernelAudio = document.kernelAudio;
		const auto kernelMidi  = document.kernelMidi;
		const auto midiIn      = document.midiIn;
		const auto behaviors   = document.behaviors;

		document = {};

		document.kernelAudio = kernelAudio;
		document.kernelMidi  = kernelMidi;
		document.midiIn      = midiIn;
		document.behaviors   = behaviors;

		assets = {};
	});

	m_realtimeModel.flush();
}

/* -------------------------------------------------------------------------- */

void Model::load(const Conf& conf)
{
	m_realtimeModel.writeDocument(SwapType::HARD, [&conf](Document& document)
	{
		document.load(conf);
	});
}

/* -------------------------------------------------------------------------- */

LoadState Model::load(
    const Patch&       patch,
    PluginManager&     pluginManager,
    int                sampleRate,
    int                bufferSize,
    Resampler::Quality rsmpQuality)
{
	const float sampleRateRatio = sampleRate / static_cast<float>(patch.samplerate);

	/* Load document. */

	write(SwapType::NONE, [&patch, sampleRateRatio](DocumentEdit& e)
	{
		e.get().load(patch, sampleRateRatio);
	});
	flush();

	/* Load assets. Plug-ins are created here, on the main thread (JUCE's message
	thread), because some of their setup (e.g. VST3 prepareToPlay) must not run
	on the model writer thread. */

	std::vector<std::shared_ptr<Plugin>> plugins;
	for (const Patch::Plugin& pplugin : patch.plugins)
	{
		auto                    jucePlugin = pluginManager.makeJucePlugin(pplugin.juceId, sampleRate, bufferSize);
		std::shared_ptr<Plugin> plugin     = pluginFactory::deserializePlugin(pplugin, std::move(jucePlugin), sampleRate, bufferSize);

		plugins.push_back(std::move(plugin));
	}

	LoadState state;
	write(SwapType::HARD, [&state, &patch, &plugins, sampleRate, bufferSize, rsmpQuality](AssetsEdit& e)
	{
		state = e.get().load(patch, plugins, sampleRate, bufferSize, rsmpQuality);
	});
	flush();

	return state;
}

/* -------------------------------------------------------------------------- */

void Model::store(Conf& conf) const
{
	m_realtimeModel.getSnapshot().getDocument().store(conf);
}

/* -------------------------------------------------------------------------- */

void Model::store(Patch& patch, const std::string& projectPath)
{
	/* Update all wave paths according to the current project path before
	storing them into the Patch. */

	write(SwapType::NONE, [projectPath](DocumentEdit& e)
	{
		std::unordered_set<std::string> chosenPaths;

		e.get().tracks.forEachSample([&projectPath, &chosenPaths](Sample& sample)
		{
			if (!sample.waveId.isValid())
				return;

			/* Give each sample its own file, even if a clone has the same path. */

			const std::string oldWavePath = sample.wavePath;
			const std::string newWavePath = waveFactory::getUniqueWavePath(oldWavePath, projectPath, chosenPaths);

			chosenPaths.insert(newWavePath);
			sample.wavePath = newWavePath;
		});
	});

	flush();

	const auto view = read();
	view.getDocument().store(patch);
	view.getAssets().store(patch, view.getDocument().tracks);
}

/* -------------------------------------------------------------------------- */

void Model::saveAssets(const std::string& projectPath) const
{
	const auto view = read();

	view.getDocument().tracks.forEachSample([&view, projectPath](const Sample& sample)
	{
		if (!sample.waveId.isValid())
			return;

		const auto&       wave     = view.getAssets().waves.get(sample.waveId);
		const std::string wavePath = sample.wavePath;

		waveFactory::save(*wave, wavePath, projectPath);
	});
}

/* -------------------------------------------------------------------------- */

void Model::write(SwapType type, DocumentWriteCallback callback)
{
	m_realtimeModel.writeDocument(type, [this, callback = std::move(callback)](Document& document)
	{
		const auto      snapshot = m_realtimeModel.getSnapshot();
		const ModelView view(document, snapshot.getAssets(), snapshot.getParameters());
		DocumentEdit    edit(document, view);
		callback(edit);
	});
}

/* -------------------------------------------------------------------------- */

void Model::write(SwapType type, AssetsWriteCallback callback)
{
	m_realtimeModel.writeAssets(type, [this, callback = std::move(callback)](Assets& assets)
	{
		const auto      snapshot = m_realtimeModel.getSnapshot();
		const ModelView view(snapshot.getDocument(), assets, snapshot.getParameters());
		AssetsEdit      edit(assets, view);
		callback(edit);
	});
}

/* -------------------------------------------------------------------------- */

void Model::write(SwapType type, ModelWriteCallback callback)
{
	m_realtimeModel.writeDocumentAndAssets(type, [this, callback = std::move(callback)](Document& document, Assets& assets)
	{
		const ModelView view(document, assets, m_realtimeModel.getParameters());
		ModelEdit       edit(document, assets, view);
		callback(edit);
	});
}

/* -------------------------------------------------------------------------- */

ModelView Model::readRealtime()
{
	const auto lock = m_realtimeModel.read();
	return ModelView(lock.getDocument(), lock.getAssets(), lock.getParameters());
}

/* -------------------------------------------------------------------------- */

void Model::flush()
{
	m_realtimeModel.flush();
}

/* -------------------------------------------------------------------------- */

void Model::clearAssets()
{
	m_realtimeModel.clearAssets();
}

/* -------------------------------------------------------------------------- */

SwapType Model::pollDocumentChanges()
{
	return m_realtimeModel.documentChanges.take();
}

/* -------------------------------------------------------------------------- */

SwapType Model::pollAssetsChanges()
{
	return m_realtimeModel.assetsChanges.take();
}
} // namespace giada::m::model
