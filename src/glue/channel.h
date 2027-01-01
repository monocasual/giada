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

#ifndef G_GLUE_CHANNEL_H
#define G_GLUE_CHANNEL_H

#include "src/core/kernelAudio.h"
#include "src/core/model/channel.h"
#include "src/core/types.h"
#include "src/deps/geompp/src/range.hpp"
#include "src/scene.h"
#include "src/types.h"
#include <optional>
#include <string>
#include <vector>

/* giada::c::channel
Functions to interact with channels. */

namespace giada::m
{
class MidiEvent;
} // namespace giada::m

namespace giada::m::model
{
class Mixer;
class Track;
struct Document;
struct Parameters;
struct Assets;
} // namespace giada::m::model

namespace giada::c::channel
{
class SampleChannel
{
public:
	SampleChannel(
	    const m::model::Channel&,
	    std::shared_ptr<const m::model::Channel::Parameters>,
	    Scene);

	void update(const m::model::Channel&, Scene);

	Frame getTracker() const;

	ID               waveId;
	SamplePlayerMode mode;
	bool             isLoop;
	float            pitch;
	FrameRange       range;
	bool             inputMonitor;
	bool             overdubProtection;
	bool             canBeArmed;

private:
	std::shared_ptr<const m::model::Channel::Parameters> m_params;
};

class MidiChannel
{
public:
	MidiChannel(const m::model::Channel&);

	void update(const m::model::Channel&);

	bool isOutputEnabled;
	int  filter;
};

class Channel
{
public:
	Channel(
	    const m::model::Channel&,
	    const m::model::Mixer&,
	    std::shared_ptr<const m::model::Channel::Parameters>,
	    Scene,
	    std::size_t trackIndex,
	    std::size_t channelIndex);

	void update(const m::model::Channel&, const m::model::Mixer&, Scene);

	ChannelStatus getPlayStatus() const;
	ChannelStatus getRecStatus() const;
	bool          getReadActions() const;
	bool          isActive() const;
	bool          isPlaying() const;
	int           getCurrentBeat() const;
	int           getTotalBeatsInSeq() const;

	ID              id;
	std::size_t     trackIndex;
	std::size_t     channelIndex;
	std::vector<ID> plugins;
	ChannelType     type;
	int             length;
	int             height;
	std::string     name;
	float           volume;
	float           pan;
	int             key;
	bool            mute;
	bool            solo;
	bool            armed;
	bool            isRecordingInput;
	bool            isRecordingActions;
	bool            hasActions;
	bool            sendToMaster;
	std::size_t     extraOutputsCount;

	std::optional<SampleChannel> sampleChannel;
	std::optional<MidiChannel>   midiChannel;

private:
	std::shared_ptr<const m::model::Channel::Parameters> m_params;
};

class Track
{
public:
	void update(const m::model::Track&, const m::model::Mixer&, Scene);

	std::size_t          index;
	int                  width;
	std::vector<Channel> channels;
};

class RoutingData
{
public:
	RoutingData(const m::model::Channel&, const m::KernelAudio::Device& outDevice);

	void update(const m::model::Channel&, const m::KernelAudio::Device& outDevice);

	ID               id;
	bool             isGroup;
	float            volume;
	float            pan;
	bool             sendToMaster;
	int              outputMaxNumChannels;
	std::vector<int> extraOutputs;
	std::string      outputDeviceName;
};

/* getTracks
Returns a vector of Track's filled with Data objects, which reflects the layout
described by m::model::Tracks. */

std::vector<Track> getTracks(const m::model::Document&, const m::model::Assets&, Scene);

/* getRoutingData
Returns a single data object for the channel's 'Routing' window. */

RoutingData getRoutingData(ID channelId);

/* updateRoutingData
Updates an existing RoutingData object with model data. */

void updateRoutingData(RoutingData&);

/* addChannel
Adds an empty new channel to the stack. */

void addChannel(std::size_t trackIndex, ChannelType type);

/* loadChannel
Fills an existing channel with a wave. */

void loadChannel(ID channelId, const std::string& fname);

/* addAndLoadChannels
As above, with multiple audio file paths in input. */

void addAndLoadChannels(std::size_t trackIndex, const std::vector<std::string>& fpaths);

/* deleteChannel
Removes a channel from Mixer. */

void deleteChannel(ID channelId);

/* freeChannel
Unloads the sample from a sample channel. */

void freeChannel(ID channelId, bool allScenes);

/* cloneChannel
Makes an exact copy of a channel. */

void cloneChannel(ID channelId);

/* copyChannelToScene
Copies channel's content (Wave, actions, ...) from the current scene to dstScene. */

void copyChannelToScene(ID channelId, Scene dstScene);

/* moveChannel
Moves channel with channelId to track at 'trackIndex' at 'position'. */

void moveChannel(ID channelId, std::size_t trackIndex, int position);

/* addTrack
Adds a new track at the end of the list. */

void addTrack();

/* deleteTrack
Deletes track by index. */

void deleteTrack(std::size_t);

/* setTrackWidth
Set the width to 'w' pixel of track at index 'index'. */

void setTrackWidth(std::size_t index, int w);

/* canRemoveTrack
True if the track is removable (only one Group channel contained). */

bool canRemoveTrack(std::size_t trackIndex);

/* set*
Sets several channel properties. */

void setInputMonitor(ID channelId, bool value);
void setOverdubProtection(ID channelId, bool value);
void setName(ID channelId, const std::string& name, bool allScenes);
void setLength(ID channelId, int length, bool allScenes);
void setHeight(ID channelId, int p);
void setSendToMaster(ID channelId, bool value);
void addExtraOutput(ID channelId, int);
void removeExtraOutput(ID channelId, int);

/* clearAllActions
Deletes all recorded actions on channel 'channelId'. Pass false as 'allScenes' to
delete only actions in the current scene. */

void clearAllActions(ID channelId, bool allScenes);

void  setSamplePlayerMode(ID channelId, SamplePlayerMode m);
void  pressChannel(ID channelId, float velocity, Thread t);
void  releaseChannel(ID channelId, Thread t);
void  killChannel(ID channelId, Thread t);
float setChannelVolume(ID channelId, float v, Thread t, bool repaintMainUi = false);
float setChannelPitch(ID channelId, float v, Thread t);
void  increasePitchBySemitone(ID channelId);
void  decreasePitchBySemitone(ID channelId);
void  setChannelTime(ID channelId, float v);
void  setChannelPlaybackMode(ID channelId, PlaybackMode);
void  setStretcherQuality(ID channelId, StretcherQuality);
void  setResamplerQuality(ID channelId, ResamplerQuality);
float setChannelPan(ID channelId, float v);
void  toggleMuteChannel(ID channelId, Thread t);
void  toggleSoloChannel(ID channelId, Thread t);
void  toggleArmChannel(ID channelId, Thread t);
void  toggleReadActionsChannel(ID channelId, Thread t);
void  killReadActionsChannel(ID channelId, Thread t);
void  sendMidiToChannel(ID channelId, const m::MidiEvent&, Thread t);

/* notifyChannelForMidiIn
Tells Channel with ID that a MIDI event has been received. */

void notifyChannelForMidiIn(Thread, ID channelId);
} // namespace giada::c::channel

#endif
