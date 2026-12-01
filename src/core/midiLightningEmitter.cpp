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

#include "src/core/midiLightningEmitter.h"
#include "src/core/kernelMidi.h"
#include "src/core/model/modelView.h"
#include "src/core/rendering/midiOutput.h"
#ifdef WITH_TESTS
#include "tests/mocks/kernelMidiMock.h"
#endif
#include <unordered_set>

namespace giada::m
{
template <typename KernelMidiI>
MidiLightningEmitter<KernelMidiI>::MidiLightningEmitter(model::Model& model, MidiMapper<KernelMidiI>& midiMapper)
: m_model(model)
, m_midiMapper(midiMapper)
{
}

/* -------------------------------------------------------------------------- */

template <typename KernelMidiI>
void MidiLightningEmitter<KernelMidiI>::emit()
{
	const model::ModelView view = m_model.read();
	std::unordered_set<ID> seen;

	for (const model::Channel* ch : view.getDocument().tracks.getChannels())
	{
		seen.insert(ch->id);

		if (!ch->midiLightning.enabled)
			continue;

		const LightState now{
		    view.getAssets().channelsParameters.get(ch->id)->getPlayStatus(),
		    ch->isMuted(),
		    ch->isSoloed()};

		const auto [it, isNew] = m_lastStates.try_emplace(ch->id, now);
		if (isNew)
			continue;

		const LightState& before = it->second;

		if (now.muted != before.muted)
			rendering::sendMidiLightningMute(ch->id, ch->midiLightning, now.muted, m_midiMapper);
		if (now.soloed != before.soloed)
			rendering::sendMidiLightningSolo(ch->id, ch->midiLightning, now.soloed, m_midiMapper);
		if (now.status != before.status)
			rendering::sendMidiLightningStatus(ch->id, ch->midiLightning, now.status, m_midiMapper);

		it->second = now;
	}

	/* Forget channels that don't exist anymore. */

	std::erase_if(m_lastStates, [&seen](const auto& kv)
	{ return !seen.contains(kv.first); });
}

/* -------------------------------------------------------------------------- */

template class MidiLightningEmitter<KernelMidi>;
#ifdef WITH_TESTS
template class MidiLightningEmitter<KernelMidiMock>;
#endif
} // namespace giada::m
