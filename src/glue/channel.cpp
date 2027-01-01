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

#include "src/gui/elems/mainWindow/keyboard/channel.h"
#include "src/core/channels/channelFactory.h"
#include "src/core/engine.h"
#include "src/core/mixer.h"
#include "src/core/patch.h"
#include "src/glue/channel.h"
#include "src/glue/main.h"
#include "src/gui/dialogs/sampleEditor.h"
#include "src/gui/dialogs/warnings.h"
#include "src/gui/elems/basics/dial.h"
#include "src/gui/elems/basics/input.h"
#include "src/gui/elems/mainWindow/keyboard/channelButton.h"
#include "src/gui/elems/mainWindow/keyboard/keyboard.h"
#include "src/gui/elems/sampleEditor/pitchTool.h"
#include "src/gui/elems/sampleEditor/rangeTool.h"
#include "src/gui/elems/sampleEditor/waveTools.h"
#include "src/gui/elems/sampleEditor/waveform.h"
#include "src/gui/ui.h"
#include "src/utils/fs.h"
#include "src/utils/gui.h"
#include <functional>

extern giada::v::Ui*     g_ui;
extern giada::m::Engine* g_engine;

namespace giada::c::channel
{
namespace
{
void printLoadError_(int res)
{
	if (res == G_RES_ERR_WRONG_DATA)
		v::gdAlert(g_ui->getI18Text(v::LangMap::MESSAGE_CHANNEL_MULTICHANNOTSUPPORTED));
	else if (res == G_RES_ERR_IO)
		v::gdAlert(g_ui->getI18Text(v::LangMap::MESSAGE_CHANNEL_CANTREADSAMPLE));
	else if (res == G_RES_ERR_PATH_TOO_LONG)
		v::gdAlert(g_ui->getI18Text(v::LangMap::MESSAGE_CHANNEL_PATHTOOLONG));
	else if (res == G_RES_ERR_NO_DATA)
		v::gdAlert(g_ui->getI18Text(v::LangMap::MESSAGE_CHANNEL_NOFILESPECIFIED));
}

/* -------------------------------------------------------------------------- */

Channel makeChannel_(
    ID                                                   channelId,
    std::shared_ptr<const m::model::Channel::Parameters> params,
    const m::model::Track&                               track,
    const m::model::Mixer&                               mixer,
    Scene                                                scene)
{
	const std::size_t channelIndex = track.getChannelIndex(channelId);
	const std::size_t trackIndex   = track.getIndex();
	const auto        channel      = track.findChannel(channelId);
	assert(channel != nullptr);
	return Channel(*channel, mixer, params, scene, trackIndex, channelIndex);
}

/* -------------------------------------------------------------------------- */

Track makeTrack_(
    const m::model::Track&  modelTrack,
    const m::model::Assets& assets,
    const m::model::Mixer&  mixer,
    Scene                   scene)
{
	Track track{modelTrack.getIndex(), modelTrack.width, {}};

	for (const m::model::Channel& channel : modelTrack.getChannels().getAll())
		track.channels.push_back(makeChannel_(channel.id, assets.channelsParameters.find(channel.id), modelTrack, mixer, scene));

	return track;
}
} // namespace

/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */

SampleChannel::SampleChannel(
    const m::model::Channel&                             c,
    std::shared_ptr<const m::model::Channel::Parameters> params,
    Scene                                                scene)
: m_params(params)
{
	update(c, scene);
}

/* -------------------------------------------------------------------------- */

void SampleChannel::update(const m::model::Channel& c, Scene scene)
{
	waveId            = c.sampleChannel->getWaveId(scene);
	mode              = c.sampleChannel->mode;
	isLoop            = c.sampleChannel->isAnyLoopMode();
	pitch             = c.sampleChannel->getPitch(scene);
	range             = c.sampleChannel->getRange(scene);
	inputMonitor      = c.sampleChannel->inputMonitor;
	overdubProtection = c.sampleChannel->overdubProtection;
	canBeArmed        = !overdubProtection || !waveId.isValid();
}

/* -------------------------------------------------------------------------- */

Frame SampleChannel::getTracker() const
{
	return m_params ? m_params->getTracker() : 0;
}

/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */

MidiChannel::MidiChannel(const m::model::Channel& c)
{
	update(c);
}

/* -------------------------------------------------------------------------- */

void MidiChannel::update(const m::model::Channel& c)
{
	isOutputEnabled = c.midiChannel->outputEnabled;
	filter          = c.midiChannel->outputFilter;
}

/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */

Channel::Channel(
    const m::model::Channel&                             c,
    const m::model::Mixer&                               mixer,
    std::shared_ptr<const m::model::Channel::Parameters> params,
    Scene                                                scene,
    std::size_t                                          trackIndex,
    std::size_t                                          channelIndex)
: id(c.id)
, trackIndex(trackIndex)
, channelIndex(channelIndex)
, type(c.type)
, m_params(std::move(params))
{
	if (type == ChannelType::SAMPLE)
		sampleChannel.emplace(c, m_params, scene);
	else if (type == ChannelType::MIDI)
		midiChannel.emplace(c);

	update(c, mixer, scene);
}

/* -------------------------------------------------------------------------- */

void Channel::update(const m::model::Channel& c, const m::model::Mixer& mixer, Scene scene)
{
	/* Make sure we are updating the right channel: same Id and type. */

	assert(id == c.id);
	assert(type == c.type);

	length             = c.getLength(scene);
	plugins            = c.plugins;
	height             = c.height;
	name               = c.getName(scene);
	volume             = c.volume;
	pan                = c.pan.asFloat();
	key                = c.key;
	mute               = c.isMuted();
	solo               = c.isSoloed();
	armed              = c.armed;
	isRecordingInput   = mixer.isRecordingInput;
	isRecordingActions = mixer.isRecordingActions;
	hasActions         = g_engine->getChannelsApi().hasActions(c.id);
	sendToMaster       = c.sendToMaster;
	extraOutputsCount  = c.extraOutputs.size();

	if (sampleChannel)
		sampleChannel->update(c, scene);
	else if (midiChannel)
		midiChannel->update(c);
}

/* -------------------------------------------------------------------------- */

ChannelStatus Channel::getPlayStatus() const
{
	return m_params ? m_params->getPlayStatus() : ChannelStatus::OFF;
}

ChannelStatus Channel::getRecStatus() const
{
	return m_params ? m_params->getRecStatus() : ChannelStatus::OFF;
}

bool Channel::getReadActions() const
{
	return m_params ? m_params->getReadActions() : false;
}

bool Channel::isActive() const
{
	return m_params ? m_params->isActive() : false;
}

bool Channel::isPlaying() const
{
	return m_params ? m_params->isPlaying() : false;
}

int Channel::getCurrentBeat() const
{
	if (!isActive())
		return 0;
	return g_engine->getMainApi().getCurrentBeat() % length;
}

int Channel::getTotalBeatsInSeq() const
{
	return g_engine->getMainApi().getTimeSignature().beats;
}

/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */

void Track::update(const m::model::Track& track, const m::model::Mixer& mixer, Scene scene)
{
	assert(index == track.getIndex());

	const auto& modelChannels = track.getChannels().getAll();
	assert(channels.size() == modelChannels.size());

	width = track.width;
	for (std::size_t i = 0; i < channels.size(); ++i)
		channels[i].update(modelChannels[i], mixer, scene);
}

/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */

RoutingData::RoutingData(const m::model::Channel& ch, const m::KernelAudio::Device& outDevice)
: id(ch.id)
, isGroup(ch.type == ChannelType::GROUP)
, volume(ch.volume)
, pan(ch.pan.asFloat())
, sendToMaster(ch.sendToMaster)
, outputMaxNumChannels(outDevice.maxOutputChannels)
, extraOutputs(ch.extraOutputs)
, outputDeviceName(outDevice.name)
{
}

/* -------------------------------------------------------------------------- */

void RoutingData::update(const m::model::Channel& ch, const m::KernelAudio::Device& outDevice)
{
	assert(id == ch.id);

	volume               = ch.volume;
	pan                  = ch.pan.asFloat();
	sendToMaster         = ch.sendToMaster;
	outputMaxNumChannels = outDevice.maxOutputChannels;
	extraOutputs         = ch.extraOutputs;
	outputDeviceName     = outDevice.name;
}

/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */

std::vector<Track> getTracks(
    const m::model::Document& doc,
    const m::model::Assets&   assets,
    Scene                     scene)
{
	std::vector<Track> out;
	for (const m::model::Track& modelTrack : doc.tracks.getAll())
		if (!modelTrack.isInternal())
			out.push_back(makeTrack_(modelTrack, assets, doc.mixer, scene));
	return out;
}

/* -------------------------------------------------------------------------- */

RoutingData getRoutingData(ID channelId)
{
	const auto view = g_engine->readModel();

	return RoutingData(
	    view.getDocument().tracks.getChannel(channelId),
	    g_engine->getConfigApi().audio_getCurrentOutDevice());
}

/* -------------------------------------------------------------------------- */

void updateRoutingData(RoutingData& data)
{
	const auto view = g_engine->readModel();

	data.update(view.getDocument().tracks.getChannel(data.id),
	    g_engine->getConfigApi().audio_getCurrentOutDevice());
}

/* -------------------------------------------------------------------------- */

void loadChannel(ID channelId, const std::string& fname)
{
	auto progress = g_ui->mainWindow->getScopedProgress(g_ui->getI18Text(v::LangMap::MESSAGE_CHANNEL_LOADINGSAMPLES));

	int res = g_engine->getChannelsApi().loadSampleChannel(channelId, fname);
	if (res != G_RES_OK)
		printLoadError_(res);
}

/* -------------------------------------------------------------------------- */

void addChannel(std::size_t trackIndex, ChannelType type)
{
	g_engine->getChannelsApi().add(type, trackIndex);
}

/* -------------------------------------------------------------------------- */

void addAndLoadChannels(std::size_t trackIndex, const std::vector<std::string>& fnames)
{
	auto progress    = g_ui->mainWindow->getScopedProgress(g_ui->getI18Text(v::LangMap::MESSAGE_CHANNEL_LOADINGSAMPLES));
	auto channelsApi = g_engine->getChannelsApi();

	int  i      = 0;
	bool errors = false;
	for (const std::string& f : fnames)
	{
		progress.setProgress(++i / static_cast<float>(fnames.size()));

		const ID  channelId = channelsApi.add(ChannelType::SAMPLE, trackIndex);
		const int res       = channelsApi.loadSampleChannel(channelId, f);
		if (res != G_RES_OK)
			errors = true;
	}

	if (errors)
		v::gdAlert(g_ui->getI18Text(v::LangMap::MESSAGE_CHANNEL_LOADINGSAMPLESERROR));
}

/* -------------------------------------------------------------------------- */

void deleteChannel(ID channelId)
{
	if (!v::gdConfirmWin(g_ui->getI18Text(v::LangMap::COMMON_WARNING), g_ui->getI18Text(v::LangMap::MESSAGE_CHANNEL_DELETE)))
		return;
	g_ui->closeAllSubwindows();
	g_engine->getChannelsApi().remove(channelId);
}

/* -------------------------------------------------------------------------- */

void freeChannel(ID channelId, bool allScenes)
{
	if (!v::gdConfirmWin(g_ui->getI18Text(v::LangMap::COMMON_WARNING), g_ui->getI18Text(v::LangMap::MESSAGE_CHANNEL_FREE)))
		return;
	g_ui->closeAllSubwindows();
	g_engine->getChannelsApi().freeSampleChannel(channelId, allScenes);
}

/* -------------------------------------------------------------------------- */

void setInputMonitor(ID channelId, bool value)
{
	g_engine->getChannelsApi().setInputMonitor(channelId, value);
}

/* -------------------------------------------------------------------------- */

void setOverdubProtection(ID channelId, bool value)
{
	g_engine->getChannelsApi().setOverdubProtection(channelId, value);
}

/* -------------------------------------------------------------------------- */

void cloneChannel(ID channelId)
{
	g_engine->getChannelsApi().clone(channelId);
}

/* -------------------------------------------------------------------------- */

void copyChannelToScene(ID channelId, Scene dstScene)
{
	g_engine->getChannelsApi().copyToScene(channelId, dstScene);
}

/* -------------------------------------------------------------------------- */

void moveChannel(ID channelId, std::size_t trackIndex, int newPosition)
{
	g_engine->getChannelsApi().move(channelId, trackIndex, newPosition);
}

/* -------------------------------------------------------------------------- */

void addTrack()
{
	g_engine->getChannelsApi().addTrack();
}

/* -------------------------------------------------------------------------- */

void deleteTrack(std::size_t index)
{
	if (g_engine->getChannelsApi().canRemoveTrack(index)) // One track must stay
		g_engine->getChannelsApi().removeTrack(index);
}

/* -------------------------------------------------------------------------- */

void setTrackWidth(std::size_t index, int w)
{
	g_engine->getChannelsApi().setTrackWidth(index, w);
}

/* -------------------------------------------------------------------------- */

bool canRemoveTrack(std::size_t trackIndex)
{
	return g_engine->getChannelsApi().canRemoveTrack(trackIndex);
}

/* -------------------------------------------------------------------------- */

void setSamplePlayerMode(ID channelId, SamplePlayerMode mode)
{
	g_engine->getChannelsApi().setSamplePlayerMode(channelId, mode);
	g_ui->refreshActionEditor();
}

/* -------------------------------------------------------------------------- */

void setHeight(ID channelId, int p)
{
	g_engine->getChannelsApi().setHeight(channelId, p);
}

/* -------------------------------------------------------------------------- */

void setSendToMaster(ID channelId, bool value)
{
	g_engine->getChannelsApi().setSendToMaster(channelId, value);
}

/* -------------------------------------------------------------------------- */

void addExtraOutput(ID channelId, int offset)
{
	g_engine->getChannelsApi().addExtraOutput(channelId, offset);
}

void removeExtraOutput(ID channelId, int offset)
{
	g_engine->getChannelsApi().removeExtraOutput(channelId, offset);
}

/* -------------------------------------------------------------------------- */

void setName(ID channelId, const std::string& name, bool allScenes)
{
	g_engine->getChannelsApi().setName(channelId, name, allScenes);
}

/* -------------------------------------------------------------------------- */

void setLength(ID channelId, int length, bool allScenes)
{
	g_engine->getChannelsApi().setLength(channelId, length, allScenes);
}

/* -------------------------------------------------------------------------- */

void clearAllActions(ID channelId, bool allScenes)
{
	if (!v::gdConfirmWin(g_ui->getI18Text(v::LangMap::COMMON_WARNING),
	        g_ui->getI18Text(v::LangMap::MESSAGE_MAIN_CLEARALLACTIONS)))
		return;

	g_engine->getChannelsApi().clearAllActions(channelId, allScenes);
	g_ui->refreshActionEditor();
}

/* -------------------------------------------------------------------------- */

void pressChannel(ID channelId, float velocity, Thread t)
{
	g_engine->getChannelsApi().press(channelId, velocity);
	notifyChannelForMidiIn(t, channelId);
}

void releaseChannel(ID channelId, Thread t)
{
	g_engine->getChannelsApi().release(channelId);
	notifyChannelForMidiIn(t, channelId);
}

void killChannel(ID channelId, Thread t)
{
	g_engine->getChannelsApi().kill(channelId);
	notifyChannelForMidiIn(t, channelId);
}

/* -------------------------------------------------------------------------- */

float setChannelVolume(ID channelId, float v, Thread t, bool repaintMainUi)
{
	g_engine->getChannelsApi().setVolume(channelId, v);
	notifyChannelForMidiIn(t, channelId);

	if (t != Thread::MAIN || repaintMainUi)
		g_ui->pumpEvent([channelId, v]()
		{ g_ui->mainWindow->keyboard->setChannelVolume(channelId, v); });

	return v;
}

/* -------------------------------------------------------------------------- */

float setChannelPitch(ID channelId, float v, Thread t)
{
	g_engine->getChannelsApi().setPitch(channelId, v);
	notifyChannelForMidiIn(t, channelId);
	return v;
}

/* -------------------------------------------------------------------------- */

void increasePitchBySemitone(ID channelId)
{
	g_engine->getChannelsApi().increasePitchBySemitone(channelId);
}

void decreasePitchBySemitone(ID channelId)
{
	g_engine->getChannelsApi().decreasePitchBySemitone(channelId);
}

/* -------------------------------------------------------------------------- */

void setChannelTime(ID channelId, float v)
{
	g_engine->getChannelsApi().setTime(channelId, v);
}

/* -------------------------------------------------------------------------- */

void setChannelPlaybackMode(ID channelId, PlaybackMode mode)
{
	g_engine->getChannelsApi().setPlaybackMode(channelId, mode);
}

/* -------------------------------------------------------------------------- */

void setStretcherQuality(ID channelId, StretcherQuality q)
{
	g_engine->getSampleEditorApi().setStretcherQuality(channelId, q);
}

/* -------------------------------------------------------------------------- */

void setResamplerQuality(ID channelId, ResamplerQuality q)
{
	g_engine->getSampleEditorApi().setResamplerQuality(channelId, q);
}

/* -------------------------------------------------------------------------- */

float setChannelPan(ID channelId, float v)
{
	g_engine->getChannelsApi().setPan(channelId, v);
	notifyChannelForMidiIn(Thread::MAIN, channelId); // Currently triggered only by the main thread
	return v;
}

/* -------------------------------------------------------------------------- */

void toggleMuteChannel(ID channelId, Thread t)
{
	g_engine->getChannelsApi().toggleMute(channelId);
	notifyChannelForMidiIn(t, channelId);
}

void toggleSoloChannel(ID channelId, Thread t)
{
	g_engine->getChannelsApi().toggleSolo(channelId);
	notifyChannelForMidiIn(t, channelId);
}

/* -------------------------------------------------------------------------- */

void toggleArmChannel(ID channelId, Thread t)
{
	g_engine->getChannelsApi().toggleArm(channelId);
	notifyChannelForMidiIn(t, channelId);
}

void toggleReadActionsChannel(ID channelId, Thread t)
{
	g_engine->getChannelsApi().toggleReadActions(channelId);
	notifyChannelForMidiIn(t, channelId);
}

void killReadActionsChannel(ID channelId, Thread t)
{
	g_engine->getChannelsApi().killReadActions(channelId);
	notifyChannelForMidiIn(t, channelId);
}

/* -------------------------------------------------------------------------- */

void sendMidiToChannel(ID channelId, const m::MidiEvent& e, Thread t)
{
	g_engine->getChannelsApi().sendMidi(channelId, e);
	notifyChannelForMidiIn(t, channelId);
}

/* -------------------------------------------------------------------------- */

void notifyChannelForMidiIn(Thread t, ID channelId)
{
	if (t == Thread::MIDI)
		g_ui->pumpEvent([channelId]()
		{ g_ui->mainWindow->keyboard->notifyMidiIn(channelId); });
}

} // namespace giada::c::channel
