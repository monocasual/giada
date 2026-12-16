#include "src/core/actions/ActionManager.h"
#include "src/core/actions/action.h"
#include "src/core/channels/channelFactory.h"
#include "src/core/const.h"
#include "src/core/model/actions.h"
#include "src/core/model/model.h"
#include "src/core/types.h"
#include <catch2/catch_test_macros.hpp>

TEST_CASE("ActionRecorder")
{
#if 0
	using namespace giada;
	using namespace giada::m;

	const ID channelID1 = ID{1};
	const ID channelID2 = ID{2};

	model::Model model;

	model.reset();

	channelFactory::Data channel1 = channelFactory::create(channelID1, ChannelType::SAMPLE, 44100, 1024, false);
	channelFactory::Data channel2 = channelFactory::create(channelID2, ChannelType::SAMPLE, 44100, 1024, false);

	model.get().tracks.add(0, false);
	model.get().tracks.get(0).getChannels().getAll() = {channel1.channel, channel2.channel};
	model.addChannelShared(std::move(channel1.shared));
	model.addChannelShared(std::move(channel2.shared));

	ActionManager ar(model);

	REQUIRE(ar.hasActions(channelID1) == false);

	SECTION("Test record")
	{
		const Tick      t1 = Tick{10};
		const Tick      t2 = Tick{70};
		const MidiEvent e1 = MidiEvent::makeFrom3Bytes(MidiEvent::CHANNEL_NOTE_ON, 0x00, 0x00, 0);
		const MidiEvent e2 = MidiEvent::makeFrom3Bytes(MidiEvent::CHANNEL_NOTE_OFF, 0x00, 0x00, 0);

		const Action a1 = ar.rec(channelID1, Scene{0}, t1, e1);
		const Action a2 = ar.rec(channelID1, Scene{0}, t2, e2);

		REQUIRE(ar.hasActions(channelID1) == true);
		REQUIRE(a1.tick == t1);
		REQUIRE(a2.tick == t2);
		REQUIRE(!a1.prevId.isValid());
		REQUIRE(!a1.nextId.isValid());
		REQUIRE(!a2.prevId.isValid());
		REQUIRE(!a2.nextId.isValid());

		SECTION("Test clear actions by channel")
		{
			const Tick      t1 = Tick{100};
			const Tick      t2 = Tick{200};
			const MidiEvent e1 = MidiEvent::makeFrom3Bytes(MidiEvent::CHANNEL_NOTE_ON, 0x00, 0x00, 0);
			const MidiEvent e2 = MidiEvent::makeFrom3Bytes(MidiEvent::CHANNEL_NOTE_OFF, 0x00, 0x00, 0);

			ar.rec(channelID2, Scene{0}, t1, e1);
			ar.rec(channelID2, Scene{0}, t2, e2);

			ar.clearChannel(channelID1, Scene{0});

			REQUIRE(ar.hasActions(channelID1) == false);
			REQUIRE(ar.hasActions(channelID2) == true);
		}

		SECTION("Test clear actions by type")
		{
			ar.clearActions(channelID1, MidiEvent::CHANNEL_NOTE_ON);
			ar.clearActions(channelID1, MidiEvent::CHANNEL_NOTE_OFF);

			REQUIRE(ar.hasActions(channelID1) == false);
		}

		SECTION("Test clear all")
		{
			ar.clearAllActions(Scene{0});
			REQUIRE(ar.hasActions(channelID1) == false);
		}
	}
#endif
}

TEST_CASE("ActionManager uses Model", "[action-manager]")
{
	using namespace giada;
	using namespace giada::m;

	model::Model    model;
	ActionManager   manager(model);
	const ID        channelId{1};
	const Scene     scene{0};
	const MidiEvent noteOn  = MidiEvent::makeFrom3Bytes(MidiEvent::CHANNEL_NOTE_ON, 60, 100);
	const MidiEvent noteOff = MidiEvent::makeFrom3Bytes(MidiEvent::CHANNEL_NOTE_OFF, 60, 0);

	manager.rec(channelId, scene, TickRange{Tick{10}, Tick{20}}, noteOn, noteOff);
	model.flush();
	REQUIRE(manager.hasActions(channelId));
	REQUIRE(manager.hasActions(scene));
	REQUIRE(model.pollDocumentChanges() == model::SwapType::HARD);
	REQUIRE(model.pollAssetsChanges() == model::SwapType::NONE);

	const auto actions = manager.getActionsOnChannel(channelId, scene);
	REQUIRE(actions.size() == 2);
	const auto found = manager.findAction(actions[0].id);
	REQUIRE(found.has_value());
	REQUIRE(found->nextId == actions[1].id);

	manager.deleteMidiAction(found->id);
	model.flush();
	REQUIRE_FALSE(manager.hasActions(channelId));
	REQUIRE_FALSE(manager.findAction(found->id).has_value());
	REQUIRE(found->nextId == actions[1].id);
	REQUIRE(actions[0].event.getNote() == 60);
	REQUIRE(model.pollDocumentChanges() == model::SwapType::HARD);

	manager.liveRec(channelId, scene, noteOn, Tick{30});
	manager.liveRec(channelId, scene, noteOff, Tick{40});
	const auto recorded = manager.consolidate(scene);
	REQUIRE(recorded.count(channelId) == 1);
	REQUIRE(manager.getActionsOnChannel(channelId, scene).size() == 2);
	REQUIRE(model.pollDocumentChanges() == model::SwapType::SOFT);
	REQUIRE(model.pollAssetsChanges() == model::SwapType::NONE);
}

TEST_CASE("MIDI action ranges stay within the loop", "[action-manager]")
{
	using namespace giada;
	using namespace giada::m;

	model::Model  model;
	ActionManager manager(model);
	const ID      channelId{1};
	const Scene   scene{0};
	const Tick    ticksInLoop{100};

	SECTION("A full-loop note starts at zero")
	{
		manager.recordMidiAction(channelId, scene, 60, 1.0f,
		    {Tick{0}, ticksInLoop}, ticksInLoop);
		model.flush();

		const auto actions = manager.getActionsOnChannel(channelId, scene);
		REQUIRE(actions.size() == 2);
		REQUIRE(actions[0].tick == Tick{0});
		REQUIRE(actions[1].tick == Tick{99});
	}

	SECTION("Updating a note beyond the loop keeps its start non-negative")
	{
		manager.recordMidiAction(channelId, scene, 60, 1.0f,
		    {Tick{0}, Tick{10}}, ticksInLoop);
		model.flush();
		const auto original = manager.getActionsOnChannel(channelId, scene);
		REQUIRE(original.size() == 2);

		manager.updateMidiAction(channelId, scene, original[0].id, 60, 1.0f,
		    {Tick{0}, Tick{110}}, ticksInLoop);
		model.flush();

		const auto actions = manager.getActionsOnChannel(channelId, scene);
		REQUIRE(actions.size() == 2);
		REQUIRE(actions[0].tick == Tick{0});
		REQUIRE(actions[1].tick == Tick{99});
	}

	SECTION("An overflowing note is shifted when it fits")
	{
		manager.recordMidiAction(channelId, scene, 60, 1.0f,
		    {Tick{70}, Tick{110}}, ticksInLoop);
		model.flush();

		const auto actions = manager.getActionsOnChannel(channelId, scene);
		REQUIRE(actions.size() == 2);
		REQUIRE(actions[0].tick == Tick{59});
		REQUIRE(actions[1].tick == Tick{99});
	}
}
