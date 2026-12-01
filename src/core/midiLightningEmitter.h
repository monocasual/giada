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

#ifndef G_MIDI_LIGHTNING_EMITTER_H
#define G_MIDI_LIGHTNING_EMITTER_H

#include "src/core/midiMapper.h"
#include "src/core/model/model.h"
#include "src/core/types.h"
#include <unordered_map>

namespace giada::m
{
class KernelMidi;
class KernelMidiMock;

/* MidiLightningEmitter
Sends MIDI lightning messages to the outside world when the play status, mute
or solo of a channel changes. It works by polling: each call to emit() compares
the current state of every channel with the one seen on the previous call. If a
channel changes more than once between two calls, only the latest state is
sent. */

template <typename KernelMidiI>
class MidiLightningEmitter final
{
public:
	MidiLightningEmitter(model::Model&, MidiMapper<KernelMidiI>&);

	/* emit
	Sends MIDI lightning for each channel whose state has changed since the
	last call. Channels seen for the first time are only recorded. Call it always
	from the same non-realtime thread. */

	void emit();

private:
	struct LightState
	{
		ChannelStatus status;
		bool          muted;
		bool          soloed;
	};

	model::Model&            m_model;
	MidiMapper<KernelMidiI>& m_midiMapper;

	/* m_lastStates
	Last state seen for each channel. Used to detect changes between calls. */

	std::unordered_map<ID, LightState> m_lastStates;
};

extern template class MidiLightningEmitter<KernelMidi>;
#ifdef WITH_TESTS
extern template class MidiLightningEmitter<KernelMidiMock>;
#endif
} // namespace giada::m

#endif
