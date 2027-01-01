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

#include "src/core/api/channelsApi.h"
#include "src/core/channels/channelManager.h"
#include "src/core/engine.h"
#include "src/core/kernelAudio.h"
#include "src/core/midiSynchronizer.h"
#include "src/core/mixer.h"
#include "src/core/model/model.h"
#include "src/utils/fs.h"

namespace giada::m
{
ChannelsApi::ChannelsApi(model::Model& m, KernelAudio& k, Sequencer& s,
    ChannelManager& cm, Recorder& r, ActionManager& ar, PluginHost& ph, PluginManager& pm,
    rendering::Reactor& re)
: m_model(m)
, m_kernelAudio(k)
, m_sequencer(s)
, m_channelManager(cm)
, m_recorder(r)
, m_actionManager(ar)
, m_pluginHost(ph)
, m_pluginManager(pm)
, m_reactor(re)
{
}

/* -------------------------------------------------------------------------- */

bool ChannelsApi::hasChannelsWithAudioData() const
{
	return m_channelManager.hasAudioData(m_sequencer.getCurrentScene());
}

/* -------------------------------------------------------------------------- */

bool ChannelsApi::canRemoveTrack(std::size_t trackIndex) const
{
	return m_channelManager.canRemoveTrack(trackIndex);
}

/* -------------------------------------------------------------------------- */

bool ChannelsApi::hasActions(ID channelId) const
{
	return m_recorder.hasActions(channelId);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::addTrack()
{
	const int sampleRate = m_kernelAudio.getSampleRate();
	const int bufferSize = m_kernelAudio.getBufferSize();
	m_channelManager.addTrack(sampleRate, bufferSize);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::removeTrack(std::size_t trackIndex)
{
	m_channelManager.removeTrack(trackIndex);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::setTrackWidth(std::size_t trackIndex, int width)
{
	m_channelManager.setTrackWidth(trackIndex, width);
}

/* -------------------------------------------------------------------------- */

ID ChannelsApi::add(ChannelType type, std::size_t trackIndex)
{
	const int sampleRate = m_kernelAudio.getSampleRate();
	const int bufferSize = m_kernelAudio.getBufferSize();
	const int beatLength = m_sequencer.getTimeSignature().beats;
	return m_channelManager.addChannel(type, beatLength, trackIndex, sampleRate, bufferSize);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::move(ID channelId, std::size_t newTrackIndex, std::size_t newPosition)
{
	m_channelManager.moveChannel(channelId, newTrackIndex, newPosition);
}

/* -------------------------------------------------------------------------- */

int ChannelsApi::loadSampleChannel(ID channelId, const std::string& filePath)
{
	const Scene            scene       = m_sequencer.getCurrentScene();
	const int              sampleRate  = m_kernelAudio.getSampleRate();
	const ResamplerQuality rsmpQuality = m_kernelAudio.getResamplerQuality();
	return m_channelManager.loadSampleChannel(channelId, filePath, sampleRate, rsmpQuality, scene);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::remove(ID channelId)
{
	m_actionManager.clearChannel(channelId, {});
	m_pluginHost.freePlugins(channelId);
	m_channelManager.deleteChannel(channelId);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::freeSampleChannel(ID channelId, bool allScenes)
{
	const Scene scene = allScenes ? Scene{} : m_sequencer.getCurrentScene();
	m_channelManager.freeSampleChannel(channelId, scene);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::clone(ID channelId)
{
	/* Plug-in cloning must be done in the main thread, due to JUCE and VST3
	internal workings. */

	const Scene           scene            = m_sequencer.getCurrentScene();
	const int             bufferSize       = m_kernelAudio.getBufferSize();
	const int             sampleRate       = m_kernelAudio.getSampleRate();
	const ID              nextChannelId    = channelFactory::getNextId();
	const std::vector<ID> clonedPluginsIds = cloneChannelPlugins(channelId);

	m_channelManager.cloneChannel(channelId, scene, sampleRate, bufferSize, clonedPluginsIds);
	m_actionManager.cloneActions(channelId, scene, nextChannelId);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::copyToScene(ID channelId, Scene dstScene)
{
	const auto            view     = m_model.read();
	const model::Channel& ch       = view.getDocument().tracks.getChannel(channelId);
	const Scene           srcScene = m_sequencer.getCurrentScene();

	if (ch.type == ChannelType::GROUP)
		for (const model::Channel& child : view.getDocument().tracks.getByChannel(ch.id).getChannels().getAll())
			if (child.type != ChannelType::GROUP)
				copyToScene(child.id, dstScene);

	m_channelManager.copyChannelToScene(channelId, srcScene, dstScene);
	m_actionManager.copyActionsToScene(channelId, srcScene, dstScene);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::press(ID channelId, float velocity)
{
	const bool  canRecordActions = m_recorder.canRecordActions();
	const bool  canQuantize      = m_sequencer.canQuantize();
	const Tick  currentTickQ     = m_sequencer.getCurrentTickQuantized();
	const Scene scene            = m_sequencer.getCurrentScene();
	m_reactor.keyPress(channelId, scene, velocity, canRecordActions, canQuantize, currentTickQ);
}

void ChannelsApi::release(ID channelId)
{
	const bool  canRecordActions = m_recorder.canRecordActions();
	const Tick  currentTickQ     = m_sequencer.getCurrentTickQuantized();
	const Scene scene            = m_sequencer.getCurrentScene();
	m_reactor.keyRelease(channelId, scene, canRecordActions, currentTickQ);
}

void ChannelsApi::kill(ID channelId)
{
	const bool  canRecordActions = m_recorder.canRecordActions();
	const Tick  currentTickQ     = m_sequencer.getCurrentTickQuantized();
	const Scene scene            = m_sequencer.getCurrentScene();
	m_reactor.keyKill(channelId, scene, canRecordActions, currentTickQ);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::setVolume(ID channelId, float v)
{
	m_channelManager.setVolume(channelId, v);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::setPitch(ID channelId, float v)
{
	m_channelManager.setPitch(channelId, v, m_sequencer.getCurrentScene());
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::increasePitchBySemitone(ID channelId)
{
	m_channelManager.increasePitchBySemitone(channelId, m_sequencer.getCurrentScene());
}

void ChannelsApi::decreasePitchBySemitone(ID channelId)
{
	m_channelManager.decreasePitchBySemitone(channelId, m_sequencer.getCurrentScene());
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::setTime(ID channelId, float v)
{
	m_channelManager.setTime(channelId, v, m_sequencer.getCurrentScene());
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::setPlaybackMode(ID channelId, PlaybackMode mode)
{
	m_channelManager.setPlaybackMode(channelId, mode);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::setPan(ID channelId, float v)
{
	m_channelManager.setPan(channelId, v);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::toggleMute(ID channelId)
{
	m_reactor.toggleMute(channelId);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::toggleSolo(ID channelId)
{
	m_reactor.toggleSolo(channelId);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::toggleArm(ID channelId)
{
	m_channelManager.toggleArm(channelId);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::toggleReadActions(ID channelId)
{
	m_reactor.toggleReadActions(channelId, m_sequencer.isRunning());
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::killReadActions(ID channelId)
{
	m_reactor.killReadActions(channelId);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::setInputMonitor(ID channelId, bool value)
{
	m_channelManager.setInputMonitor(channelId, value);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::setOverdubProtection(ID channelId, bool value)
{
	m_channelManager.setOverdubProtection(channelId, value);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::setSamplePlayerMode(ID channelId, SamplePlayerMode mode)
{
	m_channelManager.setSamplePlayerMode(channelId, mode);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::setHeight(ID channelId, int h)
{
	m_channelManager.setHeight(channelId, h);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::setName(ID channelId, const std::string& name, bool allScenes)
{
	const Scene scene = allScenes ? Scene{} : m_sequencer.getCurrentScene();
	m_channelManager.renameChannel(channelId, name, scene);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::setLength(ID channelId, int length, bool allScenes)
{
	const Scene scene         = allScenes ? Scene{} : m_sequencer.getCurrentScene();
	const int   maxBeats      = m_sequencer.getTimeSignature().beats;
	const int   clampedLength = std::clamp(length, 1, maxBeats);

	m_channelManager.setChannelLength(channelId, clampedLength, scene);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::setSendToMaster(ID channelId, bool value)
{
	m_channelManager.setSendToMaster(channelId, value);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::addExtraOutput(ID channelId, int offset)
{
	m_channelManager.addExtraOutput(channelId, offset);
}

void ChannelsApi::removeExtraOutput(ID channelId, std::size_t index)
{
	m_channelManager.removeExtraOutput(channelId, index);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::clearAllActions(ID channelId, bool allScenes)
{
	const Scene scene = allScenes ? Scene{} : m_sequencer.getCurrentScene();
	if (channelId.isValid())
		m_actionManager.clearChannel(channelId, scene);
	else
		m_actionManager.clearAllActions(scene);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::freeAllSampleChannels(bool allScenes)
{
	const Scene scene = allScenes ? Scene{} : m_sequencer.getCurrentScene();
	m_channelManager.freeAllSampleChannels(scene);
}

/* -------------------------------------------------------------------------- */

void ChannelsApi::sendMidi(ID channelId, const MidiEvent& e)
{
	const bool  canRecordActions = m_recorder.canRecordActions();
	const Tick  currentTickQ     = m_sequencer.getCurrentTickQuantized();
	const Scene scene            = m_sequencer.getCurrentScene();
	m_reactor.processMidiEvent(channelId, scene, e, canRecordActions, currentTickQ);
}

/* -------------------------------------------------------------------------- */

std::vector<ID> ChannelsApi::cloneChannelPlugins(ID channelId)
{
	const auto            view       = m_model.read();
	const model::Channel& ch         = view.getDocument().tracks.getChannel(channelId);
	const int             bufferSize = m_kernelAudio.getBufferSize();
	const int             sampleRate = m_kernelAudio.getSampleRate();

	std::vector<std::shared_ptr<const model::Plugin>> originalPlugins;
	for (const ID id : ch.plugins)
		originalPlugins.push_back(view.getAssets().plugins.get(id));

	const auto clonedPlugins = m_pluginManager.clonePlugins(originalPlugins, sampleRate, bufferSize);

	m_model.write(model::SwapType::NONE, [clonedPlugins](model::AssetsEdit& e)
	{
		for (const auto& plugin : clonedPlugins)
		{
			const ID id = plugin->id;
			e.get().plugins.set(id, plugin);
		}
	});
	m_model.flush();

	std::vector<ID> clonedPluginsIds;
	for (const auto& plugin : clonedPlugins)
		clonedPluginsIds.push_back(plugin->id);

	return clonedPluginsIds;
}

} // namespace giada::m
