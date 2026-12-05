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

#include "src/core/quantizer.h"
#include "src/utils/log.h"
#include "src/utils/time.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace giada::m
{
namespace
{
int getQuantizerDivisor_(int value)
{
	switch (value)
	{
	case 0:
	case 1:
	case 2:
	case 3:
	case 4:
		return value;
	case 5:
		return 6;
	case 6:
		return 8;
	default:
		assert(false && "Invalid quantizer value");
		return 1;
	}
}
} // namespace

/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */

void Quantizer::enqueue(Action action)
{
	if (!m_queue.try_enqueue(action))
		u::log::print("[Quantizer::enqueue] Unable to enqueue action\n");
}

/* -------------------------------------------------------------------------- */

std::optional<Quantizer::Action> Quantizer::advance(FrameRange block,
    Tick loopLength, int sampleRate, float bpm, int value)
{
	const int divisor = getQuantizerDivisor_(value);

	/* Keep the first queued action in m_pending and discard the rest. We are
	only interested in the first enqueue()d action. */

	Action action;
	while (m_queue.try_dequeue(action))
		if (!m_pending)
			m_pending = action;

	/* Just quit if there is no pending action to quantize or the quantizer is
	disabled (value == 0). */

	if (!m_pending || divisor == 0)
		return {};

	assert(block.isValid());
	assert(loopLength > Tick{0});
	assert(sampleRate > 0 && bpm > 0);

	/* Convert to frames what's needed for the computation. */

	const Frame  loopLengthInFrames  = u::time::tickToFrame(loopLength, sampleRate, bpm);
	const double gridSpacingInFrames = sampleRate * 60.0 / (static_cast<double>(bpm) * divisor);

	/* Find the index of the grid line at or before the block start, and convert
	it to frames. The 'grid line' here means a point in musical time that an
	action can snap to. It's basically the vertical line you would see in an
	editor when the grid is enabled. */

	auto gridLineIndex    = static_cast<std::int64_t>(block.getA() / gridSpacingInFrames);
	auto gridLinePosition = std::llround(gridLineIndex * gridSpacingInFrames);

	/* If the grid line we found is before the current block, let's move it to
	the next one. For example, if the block starts at frame 1500 and the line is
	at 1000, we select the next line at 2000. If the line is already within the
	the current block, it stays there. */

	if (gridLinePosition < block.getA())
		gridLinePosition = std::llround((gridLineIndex + 1) * gridSpacingInFrames);

	assert(loopLengthInFrames > 0 && block.getA() >= 0 && block.getA() < loopLengthInFrames);

	/* If the grid line is past the loop, use the loop boundary. Then, compute
	the gird line offset within the block. If the grid line falls in this block,
	return the action with its offset. */

	if (gridLinePosition >= loopLengthInFrames)
		gridLinePosition = loopLengthInFrames;

	const auto offsetInBlock = gridLinePosition - block.getA();
	if (offsetInBlock >= block.getLength())
		return {};

	m_pending->offset = static_cast<Frame>(offsetInBlock);
	const auto out    = m_pending;
	m_pending.reset();
	return out;
}

/* -------------------------------------------------------------------------- */

void Quantizer::clear()
{
	m_pending.reset();
	Action action;
	while (m_queue.try_dequeue(action))
	{
	}
}
} // namespace giada::m
