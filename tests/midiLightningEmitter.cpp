#include "../src/core/midiLightningEmitter.h"
#include "../src/core/model/model.h"
#include "../src/core/model/modelView.h"
#include "../src/core/rendering/midiOutput.h"
#include "mocks/kernelMidiMock.h"
#include <catch2/catch_test_macros.hpp>
#include <memory>

TEST_CASE("MidiLightningEmitter")
{
	using namespace giada;
	using namespace giada::m;

	const ID channelId{1};

	KernelMidiMock                kernelMidi;
	MidiMapper<KernelMidiMock>    midiMapper(kernelMidi);
	model::Model                  model;
	MidiLightningEmitter<KernelMidiMock> emitter(model, midiMapper);

	midiMapper.currentMap = {
	    "test-brand",
	    "test-device",
	    {},
	    {0, "0x000001", 0, 0x000001}, // mute on
	    {0, "0x000002", 0, 0x000002}, // mute off
	    {0, "0x000003", 0, 0x000003}, // solo on
	    {0, "0x000004", 0, 0x000004}, // solo off
	    {0, "0x000005", 0, 0x000005}, // waiting
	    {0, "0x000006", 0, 0x000006}, // playing
	    {0, "0x000007", 0, 0x000007}, // stopping
	    {0, "0x000008", 0, 0x000008}, // stopped
	};

	rendering::registerOnSendMidiCb([](ID) {});

	const auto addChannel = [&](bool lightningEnabled)
	{
		model.write(mcl::SwapType::HARD, [&](model::ModelEdit& edit)
		{
			model::Channel channel(ChannelType::SAMPLE, channelId, /*length=*/4);
			channel.midiLightning.enabled = lightningEnabled;
			channel.midiLightning.playing = {0x000010, 0};
			channel.midiLightning.mute    = {0x000011, 0};
			channel.midiLightning.solo    = {0x000012, 0};
			edit.getDocument().tracks.add(100, false).addChannel(std::move(channel));
			edit.getAssets().channelsParameters.set(channelId, std::make_shared<model::Channel::Parameters>());
		});
		model.flush();
	};

	const auto setStatus = [&](ChannelStatus s)
	{
		model.read().getAssets().channelsParameters.get(channelId)->setPlayStatus(s);
	};

	SECTION("a channel seen for the first time is only recorded")
	{
		addChannel(true);
		emitter.emit();
		REQUIRE(kernelMidi.sent.empty());
	}

	SECTION("nothing is sent if nothing changes")
	{
		addChannel(true);
		emitter.emit();
		emitter.emit();
		REQUIRE(kernelMidi.sent.empty());
	}

	SECTION("play status change")
	{
		addChannel(true);
		emitter.emit();

		setStatus(ChannelStatus::PLAY);
		emitter.emit();
		REQUIRE(kernelMidi.sent.size() == 1);
		REQUIRE(kernelMidi.sent.back().getRaw() == 0x000006); // Playing

		emitter.emit();
		REQUIRE(kernelMidi.sent.size() == 1);
	}

	SECTION("changes between two polls are coalesced")
	{
		addChannel(true);
		emitter.emit();

		setStatus(ChannelStatus::PLAY);
		setStatus(ChannelStatus::ENDING);
		emitter.emit();
		REQUIRE(kernelMidi.sent.size() == 1);
		REQUIRE(kernelMidi.sent.back().getRaw() == 0x000007); // Stopping
	}

	SECTION("mute and solo changes")
	{
		addChannel(true);
		emitter.emit();

		model.write(mcl::SwapType::SOFT, [&](model::ModelEdit& edit)
		{
			edit.getDocument().tracks.getChannel(channelId).setMute(true);
		});
		model.flush();
		emitter.emit();
		REQUIRE(kernelMidi.sent.size() == 1);
		REQUIRE(kernelMidi.sent.back().getRaw() == 0x000001); // Mute on

		model.write(mcl::SwapType::SOFT, [&](model::ModelEdit& edit)
		{
			edit.getDocument().tracks.getChannel(channelId).setMute(false);
			edit.getDocument().tracks.getChannel(channelId).setSolo(true);
		});
		model.flush();
		emitter.emit();
		REQUIRE(kernelMidi.sent.size() == 3);
		REQUIRE(kernelMidi.sent[1].getRaw() == 0x000002); // Mute off
		REQUIRE(kernelMidi.sent[2].getRaw() == 0x000003); // Solo on
	}

	SECTION("channels with lightning disabled are ignored")
	{
		addChannel(false);
		emitter.emit();
		setStatus(ChannelStatus::PLAY);
		emitter.emit();
		REQUIRE(kernelMidi.sent.empty());
	}
}
