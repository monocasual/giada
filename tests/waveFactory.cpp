#include "../src/core/waveFactory.h"
#include "../src/core/const.h"
#include "../src/core/model/wave.h"
#include "../src/core/resampler.h"
#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <unordered_set>

using namespace giada::m;
using giada::ResamplerQuality;

TEST_CASE("waveFactory")
{
	constexpr int  SAMPLE_RATE   = 44100;
	constexpr int  BUFFER_SIZE   = 4096;
	constexpr int  G_CHANNELS    = 2;
	constexpr auto TEST_WAV_PATH = TEST_RESOURCES_DIR "test.wav";

	SECTION("test creation")
	{
		waveFactory::Result res = waveFactory::createFromFile(TEST_WAV_PATH,
		    /*ID=*/{}, /*sampleRate=*/SAMPLE_RATE, ResamplerQuality::LINEAR);

		REQUIRE(res.status == G_RES_OK);
		REQUIRE(res.wave->getRate() == SAMPLE_RATE);
		REQUIRE(res.wave->getBuffer().countChannels() == G_CHANNELS);
		REQUIRE(res.wave->isLogical() == false);
		REQUIRE(res.wave->isEdited() == false);
	}

	SECTION("test recording")
	{
		std::shared_ptr<model::Wave> wave = waveFactory::createEmpty(BUFFER_SIZE,
		    G_MAX_IO_CHANS, SAMPLE_RATE);

		REQUIRE(wave->getRate() == SAMPLE_RATE);
		REQUIRE(wave->getBuffer().countFrames() == BUFFER_SIZE);
		REQUIRE(wave->getBuffer().countChannels() == G_CHANNELS);
		REQUIRE(wave->isLogical() == true);
		REQUIRE(wave->isEdited() == false);
	}

	SECTION("test resampling")
	{
		waveFactory::Result res = waveFactory::createFromFile(TEST_WAV_PATH,
		    /*ID=*/{}, /*sampleRate=*/SAMPLE_RATE, ResamplerQuality::LINEAR);

		int oldSize = res.wave->getBuffer().countFrames();
		waveFactory::resample(*res.wave.get(), ResamplerQuality::LINEAR, SAMPLE_RATE * 2);

		REQUIRE(res.wave->getRate() == SAMPLE_RATE * 2);
		REQUIRE(res.wave->getBuffer().countFrames() == oldSize * 2);
		REQUIRE(res.wave->getBuffer().countChannels() == G_CHANNELS);
		REQUIRE(res.wave->isLogical() == false);
		REQUIRE(res.wave->isEdited() == false);
	}

	SECTION("chosen project paths are not reused before files exist")
	{
		const auto        sourcePath  = std::filesystem::path(TEST_WAV_PATH);
		const std::string projectPath = sourcePath.parent_path().string();
		const std::string wavePath    = (sourcePath.parent_path() / "not-yet-saved.wav").string();
		const std::unordered_set<std::string> chosenPaths{wavePath};

		REQUIRE_FALSE(std::filesystem::exists(wavePath));
		const std::string result = waveFactory::getUniqueWavePath(wavePath, projectPath, chosenPaths);

		REQUIRE(result != wavePath);
		REQUIRE(std::filesystem::path(result).parent_path().string() == projectPath);
	}
}
