#include "src/core/model/assets.h"
#include "src/core/model/channel.h"
#include "src/core/model/channelView.h"
#include "src/core/model/wave.h"
#include "src/core/rendering/sampleRendering.h"
#include <catch2/catch_test_macros.hpp>
#include <memory>

namespace waveReadingTest
{
using namespace giada;

constexpr int BUFFER_SIZE  = 1024;
constexpr int NUM_CHANNELS = 2;
constexpr int SAMPLE_RATE  = 44100;
const ID      CHANNEL_ID{1};
const ID      WAVE_ID{2};
const Scene   SCENE{0};

// Keep the channel and assets alive while their view is used for reading.
struct Fixture
{
	Fixture()
	: channel(ChannelType::SAMPLE, CHANNEL_ID, /*length=*/4)
	, wave(std::make_shared<m::model::Wave>(WAVE_ID))
	{
		wave->getBuffer().alloc(BUFFER_SIZE, NUM_CHANNELS);
		for (int i = 0; i < BUFFER_SIZE; ++i)
			for (int c = 0; c < NUM_CHANNELS; ++c)
				wave->getBuffer().at(i, c) = static_cast<float>(i + 1);

		Sample sample;
		sample.waveId = WAVE_ID;
		sample.range  = {0, BUFFER_SIZE};
		channel.loadSample(sample, SCENE);

		assets.waves.set(WAVE_ID, wave);
		assets.channelsParameters.set(CHANNEL_ID, std::make_shared<m::model::Channel::Parameters>());
		assets.channelsRendering.set(CHANNEL_ID, std::make_shared<m::model::Channel::Rendering>(
		                                             ChannelType::SAMPLE,
		                                             SAMPLE_RATE,
		                                             BUFFER_SIZE,
		                                             ResamplerQuality::LINEAR,
		                                             StretcherQuality::FAST));
	}

	m::model::SampleChannelView view() const
	{
		return m::model::makeSampleChannelView(channel, assets, SCENE);
	}

	m::model::Channel               channel;
	m::model::Assets                assets;
	std::shared_ptr<m::model::Wave> wave;
};
} // namespace waveReadingTest

TEST_CASE("WaveReading")
{
	using namespace giada;

	SECTION("fills the output from the beginning of the wave")
	{
		waveReadingTest::Fixture fixture;
		const auto               view = fixture.view();

		const m::rendering::ReadResult result = m::rendering::readWave(view, /*start=*/0, /*offset=*/0);
		const mcl::AudioBuffer&        out    = view.getRendering().getAudioBuffer();

		REQUIRE(result.used == waveReadingTest::BUFFER_SIZE);
		REQUIRE(result.generated == waveReadingTest::BUFFER_SIZE);
		for (int i = 0; i < waveReadingTest::BUFFER_SIZE; ++i)
		{
			REQUIRE(out.at(i, 0) == static_cast<float>(i + 1));
			REQUIRE(out.at(i, 1) == static_cast<float>(i + 1));
		}
	}

	SECTION("fills only the output region after the requested offset")
	{
		waveReadingTest::Fixture fixture;
		const auto               view   = fixture.view();
		constexpr int            OFFSET = waveReadingTest::BUFFER_SIZE / 2;

		const m::rendering::ReadResult result = m::rendering::readWave(view, /*start=*/0, OFFSET);
		const mcl::AudioBuffer&        out    = view.getRendering().getAudioBuffer();

		REQUIRE(result.used == waveReadingTest::BUFFER_SIZE - OFFSET);
		REQUIRE(result.generated == waveReadingTest::BUFFER_SIZE - OFFSET);
		for (int i = 0; i < OFFSET; ++i)
		{
			REQUIRE(out.at(i, 0) == 0.0f);
			REQUIRE(out.at(i, 1) == 0.0f);
		}
		for (int i = OFFSET; i < waveReadingTest::BUFFER_SIZE; ++i)
		{
			const float expected = static_cast<float>(i - OFFSET + 1);
			REQUIRE(out.at(i, 0) == expected);
			REQUIRE(out.at(i, 1) == expected);
		}
	}
}
