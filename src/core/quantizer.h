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

#ifndef G_QUANTIZER_H
#define G_QUANTIZER_H

#include "src/deps/concurrentqueue/concurrentqueue.h"
#include "src/types.h"
#include <optional>

namespace giada::m
{
/* Quantizer
Aligns actions to the sequencer grid. */

class Quantizer
{
public:
	enum class ActionType
	{
		SAMPLE_START = 1, // Start a sample
		SAMPLE_RETRIGGER, // Restart a playing sample
		SEQUENCER_REWIND  // Rewind the sequencer
	};

	struct Action
	{
		ActionType type;
		float      velocity = 1.0f;
		Frame      offset   = 0;
	};

	/* enqueue
	Adds an action to the queue. Logs an error if it cannot be added. */

	void enqueue(Action);

	/* advance
	Keeps the first queued action pending and discards subsequent actions.
	block starts at the sequencer frame and spans the current audio buffer;
	loopLength is in ticks. Value selects the grid: 0 is disabled, 1-4 are beat
	divisors, 5 selects 1/6 and 6 selects 1/8. Returns the action when its grid
	line is in the block, otherwise returns an empty optional. */

	std::optional<Action> advance(FrameRange block, Tick loopLength, int sampleRate, float bpm, int value);

	/* clear
	Discards the pending action and empties the queue. Call from the audio thread. */

	void clear();

private:
	static constexpr int QUEUE_MIN_CAPACITY     = 32;
	static constexpr int MAX_EXPLICIT_PRODUCERS = 0;
	static constexpr int MAX_IMPLICIT_PRODUCERS = 2;

	moodycamel::ConcurrentQueue<Action> m_queue{QUEUE_MIN_CAPACITY, MAX_EXPLICIT_PRODUCERS, MAX_IMPLICIT_PRODUCERS};
	std::optional<Action>               m_pending;
};
} // namespace giada::m

#endif
