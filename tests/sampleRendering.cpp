#include "src/core/model/assets.h"
#include "src/core/model/channel.h"
#include "src/core/model/channelView.h"
#include "src/core/model/sequencer.h"
#include "src/core/model/wave.h"
#include "src/core/rendering/sampleAdvance.h"
#include "src/core/rendering/sampleRendering.h"
#include "src/deps/mcl-audio-buffer/src/audioBuffer.hpp"
#include <catch2/catch_test_macros.hpp>
#include <memory>

namespace sampleRenderingTest
{
using namespace giada;

constexpr int BUFFER_SIZE  = 1024;
constexpr int NUM_CHANNELS = 2;
constexpr int WAVE_FRAMES  = BUFFER_SIZE * 4;
constexpr int SAMPLE_RATE  = 48000;
const ID      CHANNEL_ID{1};
const ID      WAVE_ID{2};
const Scene   SCENE{0};

// A test fixture is reusable setup; this one owns the channel, wave, and assets
// needed to keep the SampleChannelView valid while rendering.
struct Fixture
{
	Fixture()
	: channel(ChannelType::SAMPLE, CHANNEL_ID, /*length=*/4)
	, wave(std::make_shared<m::model::Wave>(WAVE_ID))
	{
		wave->getBuffer().alloc(WAVE_FRAMES, NUM_CHANNELS);
		for (int i = 0; i < WAVE_FRAMES; ++i)
			for (int c = 0; c < NUM_CHANNELS; ++c)
				wave->getBuffer().at(i, c) = static_cast<float>(i + 1);

		Sample sample;
		sample.waveId = WAVE_ID;
		sample.range  = {0, WAVE_FRAMES};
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

	m::model::Channel channel;
	m::model::Assets  assets;
	std::shared_ptr<m::model::Wave> wave;
};

int countNonZeroFrames(const mcl::AudioBuffer& buffer)
{
	int count = 0;
	for (int i = 0; i < buffer.countFrames(); ++i)
		if (buffer.at(i, 0) != 0.0f)
			++count;
	return count;
}
} // namespace

TEST_CASE("rendering::sampleRendering")
{
	using namespace giada;

	SECTION("initialization")
	{
		m::model::Channel channel(ChannelType::SAMPLE, ID{1}, /*length=*/4);
		REQUIRE_FALSE(channel.sampleChannel->hasWave(Scene{0}));
	}

	SECTION("advancing preserves commands across unrelated actions")
	{
		using EventType = m::Sequencer::EventType;
		using Mode      = m::rendering::RenderInfo::Mode;

		sampleRenderingTest::Fixture fixture;
		const auto view = m::model::makeChannelView(fixture.channel, fixture.assets, Scene{0});
		m::model::Sequencer sequencer;
		sequencer.quantize = 0;
		const FrameRange block{0, sampleRenderingTest::BUFFER_SIZE};
		const auto noteOn  = m::MidiEvent::makeFrom3Bytes(m::MidiEvent::CHANNEL_NOTE_ON, 60, 127);
		const auto noteOff = m::MidiEvent::makeFrom3Bytes(m::MidiEvent::CHANNEL_NOTE_OFF, 60, 0);
		const m::model::Action otherAction{{}, ID{99}, sampleRenderingTest::SCENE, {}, noteOn, {}};
		const m::model::Action stopAction{{}, sampleRenderingTest::CHANNEL_ID, sampleRenderingTest::SCENE, {}, noteOff, {}};
		const m::model::Action startAction{{}, sampleRenderingTest::CHANNEL_ID, sampleRenderingTest::SCENE, {}, noteOn, {}};

		SECTION("an action on another channel does not erase a loop rewind")
		{
			fixture.channel.sampleChannel->mode = SamplePlayerMode::LOOP_BASIC;
			view.getParameters().setPlayStatus(ChannelStatus::PLAY);
			view.getParameters().setTracker(256);
			const m::Sequencer::EventBuffer events{
			    {EventType::FIRST_BEAT, 0, 0},
			    {EventType::ACTIONS, 0, 0, otherAction, sampleRenderingTest::SCENE}};

			const auto info = m::rendering::advanceSampleChannel(view, events, block, sequencer, sampleRenderingTest::SAMPLE_RATE);
			REQUIRE(info.mode == Mode::REWIND);
			REQUIRE(info.offset == 0);
			m::rendering::renderSampleChannel(fixture.view(), info, true);
			REQUIRE(view.getRendering().getAudioBuffer().at(0, 0) == 1.0f);
		}

		SECTION("an action on another channel does not erase a stop")
		{
			fixture.channel.sampleChannel->mode = SamplePlayerMode::SINGLE_BASIC;
			view.getParameters().setPlayStatus(ChannelStatus::PLAY);
			view.getParameters().setReadActions(true);
			view.getParameters().setRecStatus(ChannelStatus::PLAY);
			const m::Sequencer::EventBuffer events{
			    {EventType::ACTIONS, 0, 100, stopAction, sampleRenderingTest::SCENE},
			    {EventType::ACTIONS, 0, 200, otherAction, sampleRenderingTest::SCENE}};

			const auto info = m::rendering::advanceSampleChannel(view, events, block, sequencer, sampleRenderingTest::SAMPLE_RATE);
			REQUIRE(info.mode == Mode::STOP);
			REQUIRE(info.offset == 100);
		}

		SECTION("an action on another channel does not erase a start offset")
		{
			fixture.channel.sampleChannel->mode = SamplePlayerMode::SINGLE_BASIC;
			view.getParameters().setReadActions(true);
			view.getParameters().setRecStatus(ChannelStatus::PLAY);
			const m::Sequencer::EventBuffer events{
			    {EventType::ACTIONS, 0, 100, startAction, sampleRenderingTest::SCENE},
			    {EventType::ACTIONS, 0, 200, otherAction, sampleRenderingTest::SCENE}};

			const auto info = m::rendering::advanceSampleChannel(view, events, block, sequencer, sampleRenderingTest::SAMPLE_RATE);
			REQUIRE(info.mode == Mode::NORMAL);
			REQUIRE(info.offset == 100);
		}

		SECTION("a later command for the channel still overrides an earlier command")
		{
			fixture.channel.sampleChannel->mode = SamplePlayerMode::SINGLE_BASIC;
			view.getParameters().setReadActions(true);
			view.getParameters().setRecStatus(ChannelStatus::PLAY);
			const m::Sequencer::EventBuffer events{
			    {EventType::ACTIONS, 0, 100, startAction, sampleRenderingTest::SCENE},
			    {EventType::ACTIONS, 0, 200, stopAction, sampleRenderingTest::SCENE},
			    {EventType::ACTIONS, 0, 300, otherAction, sampleRenderingTest::SCENE}};

			const auto info = m::rendering::advanceSampleChannel(view, events, block, sequencer, sampleRenderingTest::SAMPLE_RATE);
			REQUIRE(info.mode == Mode::STOP);
			REQUIRE(info.offset == 200);
		}
	}

	SECTION("loading a sample initializes its range and playback state")
	{
		sampleRenderingTest::Fixture fixture;
		const auto view = fixture.view();

		REQUIRE(view.hasWave());
		REQUIRE(view.getSample().range.getA() == 0);
		REQUIRE(view.getSample().range.getB() == sampleRenderingTest::WAVE_FRAMES);
		REQUIRE(view.getParameters().getTracker() == 0);
		REQUIRE(view.getParameters().getPlayStatus() == ChannelStatus::OFF);
	}

	SECTION("renders a subrange at normal speed")
	{
		sampleRenderingTest::Fixture fixture;
		fixture.channel.sampleChannel->setRange({16, 48}, sampleRenderingTest::SCENE);

		const auto view = fixture.view();
		view.getParameters().setPlayStatus(ChannelStatus::PLAY);
		m::rendering::renderSampleChannel(view, {m::rendering::RenderInfo::Mode::NORMAL, 0}, false);

		REQUIRE(sampleRenderingTest::countNonZeroFrames(view.getRendering().getAudioBuffer()) == 32);
		REQUIRE(view.getParameters().getPlayStatus() == ChannelStatus::OFF);
	}

	SECTION("renders a subrange at half speed")
	{
		sampleRenderingTest::Fixture fixture;
		fixture.channel.sampleChannel->setRange({16, 48}, sampleRenderingTest::SCENE);
		fixture.channel.sampleChannel->setPitch(0.5f, sampleRenderingTest::SCENE);

		const auto view = fixture.view();
		view.getParameters().setPlayStatus(ChannelStatus::PLAY);
		m::rendering::renderSampleChannel(view, {m::rendering::RenderInfo::Mode::NORMAL, 0}, false);

		REQUIRE(sampleRenderingTest::countNonZeroFrames(view.getRendering().getAudioBuffer()) == 64);
		REQUIRE(view.getParameters().getPlayStatus() == ChannelStatus::OFF);
	}

	SECTION("rewinds at the requested offset")
	{
		sampleRenderingTest::Fixture fixture;
		const auto view = fixture.view();
		constexpr int OFFSET = 256;
		view.getParameters().setPlayStatus(ChannelStatus::PLAY);

		m::rendering::renderSampleChannel(view, {m::rendering::RenderInfo::Mode::REWIND, OFFSET}, false);

		REQUIRE(view.getRendering().getAudioBuffer().at(OFFSET, 0) == 1.0f);
		REQUIRE(view.getParameters().getPlayStatus() == ChannelStatus::PLAY);
	}

	SECTION("stops rendering at the requested offset")
	{
		sampleRenderingTest::Fixture fixture;
		const auto view = fixture.view();
		constexpr int OFFSET = 256;
		view.getParameters().setPlayStatus(ChannelStatus::PLAY);

		m::rendering::renderSampleChannel(view, {m::rendering::RenderInfo::Mode::STOP, OFFSET}, false);

		REQUIRE(sampleRenderingTest::countNonZeroFrames(view.getRendering().getAudioBuffer()) == OFFSET);
		REQUIRE(view.getParameters().getPlayStatus() == ChannelStatus::OFF);
	}

	SECTION("adds monitored input to the channel buffer")
	{
		sampleRenderingTest::Fixture fixture;
		const auto view = fixture.view();
		mcl::AudioBuffer channelAudio;
		mcl::AudioBuffer input;
		channelAudio.alloc(sampleRenderingTest::BUFFER_SIZE, sampleRenderingTest::NUM_CHANNELS);
		input.alloc(sampleRenderingTest::BUFFER_SIZE, sampleRenderingTest::NUM_CHANNELS);

		for (int i = 0; i < sampleRenderingTest::BUFFER_SIZE; ++i)
		{
			channelAudio.at(i, 0) = 0.5f;
			channelAudio.at(i, 1) = 0.5f;
			input.at(i, 0)        = 0.25f;
			input.at(i, 1)        = 0.75f;
		}

		view.getRendering().copyToAudioBufferFrom(channelAudio, sampleRenderingTest::BUFFER_SIZE, 0, 0);
		m::rendering::renderSampleChannelInput(view, input);

		REQUIRE(view.getRendering().getAudioBuffer().at(0, 0) == 0.75f);
		REQUIRE(view.getRendering().getAudioBuffer().at(0, 1) == 1.25f);
	}
}
