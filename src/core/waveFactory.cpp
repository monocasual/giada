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

#include "src/core/waveFactory.h"
#include "audioFileIO.h"
#include "src/core/const.h"
#include "src/core/idManager.h"
#include "src/core/model/wave.h"
#include "src/core/patch.h"
#include "src/core/wave.h"
#include "src/core/waveFx.h"
#include "src/deps/mcl-audio-buffer/src/audioBuffer.hpp"
#include "src/deps/mcl-utils/src/fs.hpp"
#include "src/utils/log.h"
#include <cmath>
#include <fmt/core.h>
#include <memory>
#include <samplerate.h>

namespace utils = mcl::utils;

namespace giada::m::waveFactory
{
namespace
{
IdManager waveId_;

/* -------------------------------------------------------------------------- */

/* geFormattedWaveFileName_
Returns the filename in input formatted as <stem>-<microseconds>-<random-suffix>.<ext>,
for example:
    /my/folder/sample.wav -> sample-1795624400123456-8f3a.wav */

std::string geFormattedWaveFileName_(const std::string& waveFileName)
{
	const auto now    = std::chrono::system_clock::now().time_since_epoch();
	const auto usec   = std::chrono::duration_cast<std::chrono::microseconds>(now).count();
	const int  random = std::rand() & 0xffff;

	const std::string stem = utils::fs::stripExt(utils::fs::basename(waveFileName));
	const std::string ext  = utils::fs::getExt(waveFileName);

	return fmt::format("{}-{}-{:04x}{}", stem, usec, random, ext);
}

/* -------------------------------------------------------------------------- */

bool isWaveInProjectDir_(const std::string& wavePath, const std::string& projectPath)
{
	return utils::fs::dirname(wavePath) == projectPath;
}

/* -------------------------------------------------------------------------- */

int monoToStereo_(model::Wave& w)
{
	if (w.getBuffer().countChannels() >= G_MAX_IO_CHANS)
		return G_RES_OK;

	mcl::AudioBuffer newData;
	newData.alloc(w.getBuffer().countFrames(), G_MAX_IO_CHANS);

	for (int i = 0; i < newData.countFrames(); i++)
		for (int j = 0; j < newData.countChannels(); j++)
			newData.at(i, j) = w.getBuffer().at(i, 0);

	w.replaceData(std::move(newData));

	return G_RES_OK;
}
} // namespace

/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */

void reset()
{
	waveId_ = IdManager();
}

/* -------------------------------------------------------------------------- */

Result createFromFile(const std::string& path, ID id, int samplerate, Resampler::Quality quality)
{
	auto result = audioFileIO::read(path);
	if (!result)
		return {.status = G_RES_ERR_IO};

	const audioFileIO::Info info   = audioFileIO::getInfo(path);
	mcl::AudioBuffer&       buffer = result.value();

	waveId_.set(id);

	std::shared_ptr<model::Wave> wave = std::make_shared<model::Wave>(
	    waveId_.generate(id), std::move(buffer),
	    info.sampleRate, info.format);

	if (wave->getBuffer().countChannels() == 1 && !monoToStereo_(*wave))
		return {G_RES_ERR_PROCESSING};

	if (wave->getRate() != samplerate)
	{
		u::log::print("[waveFactory::create] file sample rate ({}) != project sample rate ({}), conversion needed\n",
		    wave->getRate(), samplerate);
		if (resample(*wave, quality, samplerate) != G_RES_OK)
			return {G_RES_ERR_PROCESSING};
	}

	u::log::print("[waveFactory::create] new Wave created, {} frames\n", wave->getBuffer().countFrames());

	return {G_RES_OK, std::move(wave)};
}

/* -------------------------------------------------------------------------- */

std::shared_ptr<model::Wave> createEmpty(int frames, int channels, int samplerate)
{
	auto wave = std::make_shared<model::Wave>(waveId_.generate());
	wave->alloc(frames, channels, samplerate, G_DEFAULT_BIT_DEPTH);
	wave->setLogical(true);

	u::log::print("[waveFactory::createEmpty] new empty Wave created, {} frames\n",
	    wave->getBuffer().countFrames());

	return wave;
}

/* -------------------------------------------------------------------------- */

std::shared_ptr<model::Wave> createFromWave(const model::Wave& src, int a, int b)
{
	a = a == -1 ? 0 : a;
	b = b == -1 ? src.getBuffer().countFrames() : b;

	const int channels = src.getBuffer().countChannels();
	const int frames   = b - a;

	std::shared_ptr<model::Wave> wave = std::make_shared<model::Wave>(waveId_.generate());
	wave->alloc(frames, channels, src.getRate(), src.getBits());
	wave->getBuffer().setAll(src.getBuffer(), frames, 0, 0);
	wave->setLogical(true);

	u::log::print("[waveFactory::createFromWave] new Wave created, {} frames\n", frames);

	return wave;
}

/* -------------------------------------------------------------------------- */

std::shared_ptr<model::Wave> deserializeWave(const Patch::Wave& w, int samplerate, Resampler::Quality quality)
{
	return createFromFile(w.path, w.id, samplerate, quality).wave;
}

const Patch::Wave serializeWave(const ID waveId, const std::string& wavePath)
{
	return {waveId, utils::fs::basename(wavePath)};
}

/* -------------------------------------------------------------------------- */

int resample(model::Wave& w, Resampler::Quality quality, int samplerate)
{
	float ratio         = samplerate / (float)w.getRate();
	int   newSizeFrames = static_cast<int>(ceil(w.getBuffer().countFrames() * ratio));

	mcl::AudioBuffer newData;
	newData.alloc(newSizeFrames, w.getBuffer().countChannels());

	SRC_DATA src_data;
	src_data.data_in       = w.getBuffer().getDataView().data();
	src_data.input_frames  = w.getBuffer().countFrames();
	src_data.data_out      = newData.getDataView().data();
	src_data.output_frames = newSizeFrames;
	src_data.src_ratio     = ratio;

	u::log::print("[waveFactory::resample] resampling: new size={} frames\n", newSizeFrames);

	int ret = src_simple(&src_data, static_cast<int>(quality), w.getBuffer().countChannels());
	if (ret != 0)
	{
		u::log::print("[waveFactory::resample] resampling error: {}\n", src_strerror(ret));
		return G_RES_ERR_PROCESSING;
	}

	w.replaceData(std::move(newData));
	w.setRate(samplerate);

	return G_RES_OK;
}

/* -------------------------------------------------------------------------- */

std::string getUniqueWavePath(const std::string& wavePath, const std::string& projectPath,
    const std::unordered_set<std::string>& chosenPaths)
{
	/* If the audio file is in the project folder already and no other sample
	has chosen it, reuse the path to overwrite the file when saving. Otherwise,
	make the file name unique to avoid name clashes and painful overwrites. */

	if (isWaveInProjectDir_(wavePath, projectPath) && !chosenPaths.contains(wavePath))
		return wavePath;

	std::string out;
	do
	{
		out = utils::fs::join(projectPath, geFormattedWaveFileName_(wavePath));
	} while (utils::fs::fileExists(out) || chosenPaths.contains(out));

	return out;
}

/* -------------------------------------------------------------------------- */

int save(const model::Wave& wave, const std::string& wavePath, const std::string& projectPath)
{
	assert(!wavePath.empty() && !projectPath.empty());

	const int res = audioFileIO::write(wavePath, wave.getBuffer(), wave.getRate());
	if (res != G_RES_OK)
		u::log::print("[waveFactory::save] Could not save to {}!\n", wavePath);

	return res;
}
} // namespace giada::m::waveFactory
