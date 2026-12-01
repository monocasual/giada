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

#ifndef G_WAVE_FACTORY_H
#define G_WAVE_FACTORY_H

#include "src/core/idManager.h"
#include "src/core/patch.h"
#include "src/core/resampler.h"
#include "src/core/wave.h"
#include <memory>
#include <string>
#include <unordered_set>

namespace giada::m::model
{
class Wave;
}

namespace giada::m::waveFactory
{
struct Result
{
	int                          status;
	std::shared_ptr<model::Wave> wave;
};

/* reset
Resets internal ID generator. */

void reset();

/* create
Creates a new Wave object with data read from file 'path'. Pass id = 0 to
auto-generate it. The function converts the Wave sample rate if it doesn't
match the desired one as specified in 'samplerate'. */

Result createFromFile(const std::string& path, ID id, int samplerate, Resampler::Quality);

/* createEmpty
Creates a new silent Wave object. */

std::shared_ptr<model::Wave> createEmpty(int frames, int channels, int samplerate);

/* createFromWave
Creates a new Wave from an existing one. If specified, copying the data in
range a - b. Range is [0, sr.buffer.countFrames()] otherwise. */

std::shared_ptr<model::Wave> createFromWave(const model::Wave& src, int a = -1, int b = -1);

/* (de)serializeWave
Creates a new Wave given the patch raw data and vice versa. */

std::shared_ptr<model::Wave> deserializeWave(const Patch::Wave& w, int samplerate, Resampler::Quality);
const Patch::Wave            serializeWave(const ID waveId, const std::string& wavePath);

/* resample
Change sample rate of 'w' to the desider value. The 'quality' parameter sets
the algorithm to use for the conversion. */

int resample(model::Wave&, Resampler::Quality, int samplerate);

/* getUniqueWavePath
Returns a wave path inside the project folder that has not already been chosen
for another wave. Existing project paths are reused when available. */

std::string getUniqueWavePath(const std::string& wavePath, const std::string& projectPath,
    const std::unordered_set<std::string>& chosenPaths);

/* save
Writes Wave data an unique path inside 'project'. Returns the new generated
unique file path. */

int save(const model::Wave&, const std::string& wavePath, const std::string& projectPath);
} // namespace giada::m::waveFactory

#endif
