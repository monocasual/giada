#include "src/core/jackTransport.h"
#include "src/core/kernelMidi.h"
#include "src/core/midiSynchronizer.h"
#include "src/core/model/actions.h"
#include "src/core/model/assets.h"
#include "src/core/model/channelView.h"
#include "src/core/model/model.h"
#include "src/core/rendering/midiAdvance.h"
#include "src/core/sequencer.h"
#include "src/utils/time.h"
#include <catch2/catch_test_macros.hpp>
#include <memory>

namespace sequencerTest
{
using namespace giada;
using namespace giada::m;

struct Fixture
{
	static constexpr int SAMPLE_RATE = 44100;
	static constexpr int BUFFER_SIZE = 512;

	Fixture()
	: kernelMidi(project)
	, midiSynchronizer(kernelMidi)
	, sequencer(project, midiSynchronizer, jackTransport)
	, channel(ChannelType::MIDI, channelId, /*length=*/4)
	{
		sequencer.setSampleRate(SAMPLE_RATE);
		assets.channelsParameters.set(channelId, std::make_shared<model::Channel::Parameters>());
		assets.channelsRendering.set(channelId, std::make_shared<model::Channel::Rendering>(
		    ChannelType::MIDI, SAMPLE_RATE, BUFFER_SIZE, ResamplerQuality::LINEAR, StretcherQuality::FAST));
		actions.rec(channelId, Scene{0}, modelSequencer.getTicksInLoop() - Tick{1},
		    MidiEvent::makeFrom3Bytes(MidiEvent::CHANNEL_NOTE_OFF, 60, 0));
		actions.rec(channelId, Scene{0}, Tick{0},
		    MidiEvent::makeFrom3Bytes(MidiEvent::CHANNEL_NOTE_ON, 60, 100));
	}

	model::ChannelView channelView() const { return model::makeChannelView(channel, assets, Scene{0}); }

	Frame loopEnd() const
	{
		return u::time::tickToFrame(modelSequencer.getTicksInLoop(), SAMPLE_RATE, modelSequencer.getBpm());
	}

	model::Model                 project;
	KernelMidi                   kernelMidi;
	MidiSynchronizer             midiSynchronizer;
	JackTransport                jackTransport;
	Sequencer                    sequencer;
	model::Sequencer             modelSequencer;
	model::Sequencer::Parameters params;
	model::Actions               actions;
	const ID                     channelId{1};
	model::Channel               channel;
	model::Assets                assets;
};
} // namespace sequencerTest

TEST_CASE("Sequencer orders MIDI actions around the loop boundary", "[sequencer]")
{
	using namespace giada;
	using namespace giada::m;
	using EventType = Sequencer::EventType;

	sequencerTest::Fixture fixture;
	const auto view = fixture.channelView();
	view.getParameters().setPlayStatus(ChannelStatus::ENDING);

	SECTION("a block crossing the boundary plays the last note-off before stopping")
	{
		fixture.params.setCurrentFrame(fixture.loopEnd() - 136, fixture.SAMPLE_RATE, fixture.modelSequencer.getBpm());
		const auto& events = fixture.sequencer.advance(
		    fixture.modelSequencer, fixture.params, fixture.actions, fixture.BUFFER_SIZE);

		REQUIRE(events.size() == 3);
		REQUIRE(events[0].type == EventType::ACTIONS);
		REQUIRE(events[0].action.tick == fixture.modelSequencer.getTicksInLoop() - Tick{1});
		REQUIRE(events[1].type == EventType::FIRST_BEAT);
		REQUIRE(events[2].type == EventType::ACTIONS);
		REQUIRE(events[2].delta == events[1].delta);
		REQUIRE(events[0].delta < events[1].delta);

		rendering::advanceMidiChannel(view, events, fixture.kernelMidi);
		REQUIRE(view.getParameters().getPlayStatus() == ChannelStatus::OFF);
		const auto& midi = view.getRendering().prepareMidiBuffer();
		REQUIRE(midi.getNumEvents() == 1);
		REQUIRE((*midi.begin()).getMessage().isNoteOff());
	}

	SECTION("a block ending at the boundary stops on the next block")
	{
		fixture.params.setCurrentFrame(fixture.loopEnd() - fixture.BUFFER_SIZE,
		    fixture.SAMPLE_RATE, fixture.modelSequencer.getBpm());
		const auto& before = fixture.sequencer.advance(
		    fixture.modelSequencer, fixture.params, fixture.actions, fixture.BUFFER_SIZE);
		REQUIRE(before.size() == 1);
		REQUIRE(before[0].type == EventType::ACTIONS);
		rendering::advanceMidiChannel(view, before, fixture.kernelMidi);
		REQUIRE(view.getParameters().getPlayStatus() == ChannelStatus::ENDING);
		REQUIRE(view.getRendering().prepareMidiBuffer().getNumEvents() == 1);

		const auto& after = fixture.sequencer.advance(
		    fixture.modelSequencer, fixture.params, fixture.actions, fixture.BUFFER_SIZE);
		REQUIRE(after.size() == 2);
		REQUIRE(after[0].type == EventType::FIRST_BEAT);
		REQUIRE(after[1].type == EventType::ACTIONS);
		rendering::advanceMidiChannel(view, after, fixture.kernelMidi);
		REQUIRE(view.getParameters().getPlayStatus() == ChannelStatus::OFF);
		REQUIRE(view.getRendering().prepareMidiBuffer().getNumEvents() == 0);
	}

	SECTION("a waiting channel starts at the boundary, not before it")
	{
		view.getParameters().setPlayStatus(ChannelStatus::WAIT);
		fixture.params.setCurrentFrame(fixture.loopEnd() - 136, fixture.SAMPLE_RATE, fixture.modelSequencer.getBpm());
		const auto& events = fixture.sequencer.advance(
		    fixture.modelSequencer, fixture.params, fixture.actions, fixture.BUFFER_SIZE);
		rendering::advanceMidiChannel(view, events, fixture.kernelMidi);

		REQUIRE(view.getParameters().getPlayStatus() == ChannelStatus::PLAY);
		const auto& midi = view.getRendering().prepareMidiBuffer();
		REQUIRE(midi.getNumEvents() == 1);
		REQUIRE((*midi.begin()).getMessage().isNoteOn());
	}
}

TEST_CASE("Sequencer assigns actions to the scene active at their frame", "[sequencer]")
{
	using namespace giada;
	using namespace giada::m;
	using EventType = Sequencer::EventType;

	sequencerTest::Fixture fixture;
	fixture.params.setCurrentFrame(fixture.loopEnd() - 136, fixture.SAMPLE_RATE, fixture.modelSequencer.getBpm());
	fixture.params.setNextScene(Scene{1});
	fixture.sequencer.onSceneChanged = []() {};
	fixture.actions.rec(fixture.channelId, Scene{1}, Tick{0},
	    MidiEvent::makeFrom3Bytes(MidiEvent::CHANNEL_NOTE_ON, 61, 100));

	const auto& events = fixture.sequencer.advance(
	    fixture.modelSequencer, fixture.params, fixture.actions, fixture.BUFFER_SIZE);
	REQUIRE(events.size() == 4);
	REQUIRE(events[0].type == EventType::ACTIONS);
	REQUIRE(events[0].scene == Scene{0});
	REQUIRE(events[1].type == EventType::FIRST_BEAT);
	REQUIRE(events[2].type == EventType::ACTIONS);
	REQUIRE(events[3].type == EventType::ACTIONS);
	REQUIRE(events[2].scene == Scene{1});
	REQUIRE(events[3].scene == Scene{1});

	const auto view = fixture.channelView();
	view.getParameters().setPlayStatus(ChannelStatus::PLAY);
	rendering::advanceMidiChannel(view, events, fixture.kernelMidi);
	REQUIRE(view.getRendering().prepareMidiBuffer().getNumEvents() == 2);
}
