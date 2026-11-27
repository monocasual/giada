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

#include "src/core/model/sampleChannel.h"
#include "src/core/const.h"
#include "src/core/wave.h"
#include "src/deps/mcl-utils/src/container.hpp"

namespace utils = mcl::utils;

namespace giada::m::model
{
SampleChannel::SampleChannel()
: inputMonitor(false)
, overdubProtection(false)
, mode(SamplePlayerMode::SINGLE_BASIC)
, velocityAsVol(false)
{
}

/* -------------------------------------------------------------------------- */

SampleChannel::SampleChannel(const Patch::Channel& p, const SceneArray<Sample>& samples, float samplerateRatio)
: inputMonitor(p.inputMonitor)
, overdubProtection(p.overdubProtection)
, mode(p.mode)
, velocityAsVol(p.midiInVeloAsVol)
{
	std::size_t sceneIndex = 0;
	for (const Sample& sample : samples) // TODO - use enumerate()
		setSample(sample, Scene{sceneIndex++}, samplerateRatio);
}

/* -------------------------------------------------------------------------- */

bool SampleChannel::isAnyLoopMode() const
{
	return mode == SamplePlayerMode::LOOP_BASIC ||
	       mode == SamplePlayerMode::LOOP_ONCE ||
	       mode == SamplePlayerMode::LOOP_REPEAT ||
	       mode == SamplePlayerMode::LOOP_ONCE_BAR;
}

/* -------------------------------------------------------------------------- */

bool SampleChannel::isAnyLoopOnceMode() const
{
	return mode == SamplePlayerMode::LOOP_ONCE ||
	       mode == SamplePlayerMode::LOOP_ONCE_BAR;
}

/* -------------------------------------------------------------------------- */

bool SampleChannel::isAnyNonLoopingSingleMode() const
{
	return mode == SamplePlayerMode::SINGLE_BASIC ||
	       mode == SamplePlayerMode::SINGLE_BASIC_PAUSE ||
	       mode == SamplePlayerMode::SINGLE_PRESS ||
	       mode == SamplePlayerMode::SINGLE_RETRIG;
}

/* -------------------------------------------------------------------------- */

bool SampleChannel::hasWave(Scene scene) const { return m_samples[scene.getIndex()].waveId.isValid(); }

/* -------------------------------------------------------------------------- */

bool SampleChannel::hasWaves() const
{
	return utils::container::hasIf(m_samples, [](const Sample& s)
	{ return s.waveId.isValid(); });
}

/* -------------------------------------------------------------------------- */

ID SampleChannel::getWaveId(Scene scene) const
{
	if (hasWave(scene))
		return m_samples[scene.getIndex()].waveId;
	return {};
}

/* -------------------------------------------------------------------------- */

std::string SampleChannel::getWavePath(Scene scene) const { return m_samples[scene.getIndex()].wavePath; }

/* -------------------------------------------------------------------------- */

FrameRange SampleChannel::getRange(Scene scene) const { return m_samples[scene.getIndex()].range; }

/* -------------------------------------------------------------------------- */

Frame SampleChannel::getShift(Scene scene) const { return m_samples[scene.getIndex()].shift; }

/* -------------------------------------------------------------------------- */

float SampleChannel::getPitch(Scene scene) const { return m_samples[scene.getIndex()].pitch; }

/* -------------------------------------------------------------------------- */

const SceneArray<Sample>& SampleChannel::getSamples() const { return m_samples; }

/* -------------------------------------------------------------------------- */

const Sample& SampleChannel::getSample(Scene scene) const
{
	return m_samples[scene.getIndex()];
}

/* -------------------------------------------------------------------------- */

void SampleChannel::loadSample(const Sample& s, Scene scene)
{
	m_samples[scene.getIndex()] = s;

	if (s.waveId.isValid())
	{
		m_samples[scene.getIndex()].shift = s.shift == -1 ? 0 : s.shift;
		m_samples[scene.getIndex()].range = s.range;
	}
}

/* -------------------------------------------------------------------------- */

void SampleChannel::setWave(ID waveId, Scene scene, float samplerateRatio)
{
	m_samples[scene.getIndex()].waveId = waveId;
	if (waveId.isValid())
		adjustSampleByRate(scene, samplerateRatio);
}

/* -------------------------------------------------------------------------- */

void SampleChannel::setRange(FrameRange newRange, Scene scene)
{
	m_samples[scene.getIndex()].range = newRange;
}

/* -------------------------------------------------------------------------- */

void SampleChannel::setSample(const Sample& sample, Scene scene, float samplerateRatio)
{
	m_samples[scene.getIndex()] = sample;
	if (sample.waveId.isValid())
		adjustSampleByRate(scene, samplerateRatio);
}

/* -------------------------------------------------------------------------- */

void SampleChannel::setShift(Frame shift, Scene scene)
{
	m_samples[scene.getIndex()].shift = shift;
}

/* -------------------------------------------------------------------------- */

void SampleChannel::setPlaybackMode(PlaybackMode playbackMode, Scene scene)
{
	m_samples[scene.getIndex()].playbackMode = playbackMode;
}

/* -------------------------------------------------------------------------- */

void SampleChannel::setPitch(float pitch, Scene scene)
{
	m_samples[scene.getIndex()].pitch = pitch;
}

/* -------------------------------------------------------------------------- */

void SampleChannel::setTime(float time, Scene scene)
{
	m_samples[scene.getIndex()].time = time;
}

/* -------------------------------------------------------------------------- */

void SampleChannel::setWavePath(const std::string& path, Scene scene)
{
	m_samples[scene.getIndex()].wavePath = path;
}

/* -------------------------------------------------------------------------- */

SceneArray<Sample>& SampleChannel::getSamples() { return m_samples; }

/* -------------------------------------------------------------------------- */

void SampleChannel::adjustSampleByRate(Scene scene, float samplerateRatio)
{
	m_samples[scene.getIndex()].range *= samplerateRatio;
	m_samples[scene.getIndex()].shift *= samplerateRatio;
}
} // namespace giada::m::model
