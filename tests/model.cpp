#include "src/const.h"
#include "src/core/actions/ActionManager.h"
#include "src/core/channels/channelManager.h"
#include "src/core/kernelMidi.h"
#include "src/core/model/model.h"
#include "src/core/rendering/reactor.h"
#include "src/core/rendering/sampleAdvance.h"
#include "src/core/rendering/sampleReactions.h"
#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <memory>
#include <utility>

namespace
{
// Samples need a non-empty range, so the wave must have some frames
std::shared_ptr<giada::m::model::Wave> makeWave(giada::ID id)
{
	auto wave = std::make_shared<giada::m::model::Wave>(id);
	wave->alloc(64, 2, 44100, 16);
	return wave;
}
} // namespace

TEST_CASE("Solo changes update mixer state", "[solo]")
{
	using namespace giada;
	using namespace giada::m;

	model::Model model;
	ActionManager actionManager(model);
	KernelMidi kernelMidi(model);
	rendering::Reactor reactor(model, actionManager, kernelMidi);
	ChannelManager manager(model);
	const ID groupId{1};
	const ID firstId{2};
	const ID secondId{3};
	const ID otherGroupId{4};
	const ID otherId{5};

	model.write(model::SwapType::HARD, [=](model::DocumentEdit& edit)
	{
		auto& firstTrack = edit.get().tracks.add(100, false);
		firstTrack.addChannel(model::Channel(ChannelType::GROUP, groupId, /*length=*/4));
		firstTrack.addChannel(model::Channel(ChannelType::SAMPLE, firstId, /*length=*/4));
		firstTrack.addChannel(model::Channel(ChannelType::SAMPLE, secondId, /*length=*/4));
		auto& secondTrack = edit.get().tracks.add(100, false);
		secondTrack.addChannel(model::Channel(ChannelType::GROUP, otherGroupId, /*length=*/4));
		secondTrack.addChannel(model::Channel(ChannelType::SAMPLE, otherId, /*length=*/4));
	});
	model.flush();

	const auto toggle = [&](ID id)
	{
		reactor.toggleSolo(id);
		model.flush();
	};

	SECTION("children keep their group soloed until the last solo ends")
	{
		toggle(firstId);
		{
			const auto view = model.read();
			const auto& doc = view.getDocument();
			REQUIRE(doc.mixer.hasSolos);
			REQUIRE(doc.tracks.getChannel(groupId).isSoloed());
			REQUIRE(doc.tracks.getChannel(firstId).isAudible(doc.mixer.hasSolos));
			REQUIRE_FALSE(doc.tracks.getChannel(otherId).isAudible(doc.mixer.hasSolos));
		}

		toggle(secondId);
		toggle(firstId);
		REQUIRE(model.read().getDocument().mixer.hasSolos);
		REQUIRE(model.read().getDocument().tracks.getChannel(groupId).isSoloed());

		toggle(secondId);
		const auto view = model.read();
		REQUIRE_FALSE(view.getDocument().mixer.hasSolos);
		REQUIRE_FALSE(view.getDocument().tracks.getChannel(groupId).isSoloed());
		REQUIRE(view.getDocument().tracks.getChannel(otherId).isAudible(false));
	}

	SECTION("group solo updates all children and mixer state")
	{
		toggle(groupId);
		{
			const auto view = model.read();
			REQUIRE(view.getDocument().mixer.hasSolos);
			REQUIRE(view.getDocument().tracks.getChannel(firstId).isSoloed());
			REQUIRE(view.getDocument().tracks.getChannel(secondId).isSoloed());
		}
		toggle(groupId);
		const auto view = model.read();
		REQUIRE_FALSE(view.getDocument().mixer.hasSolos);
		REQUIRE_FALSE(view.getDocument().tracks.getChannel(firstId).isSoloed());
		REQUIRE_FALSE(view.getDocument().tracks.getChannel(secondId).isSoloed());
	}

	SECTION("moving the last soloed child clears the source group")
	{
		toggle(firstId);
		manager.moveChannel(firstId, 1, 1);
		model.flush();
		const auto view = model.read();
		const auto& doc = view.getDocument();
		REQUIRE(doc.tracks.getByChannel(firstId).getIndex() == 1);
		REQUIRE_FALSE(doc.tracks.getChannel(firstId).isSoloed());
		REQUIRE_FALSE(doc.tracks.getChannel(groupId).isSoloed());
		REQUIRE_FALSE(doc.mixer.hasSolos);
	}

	SECTION("moving a soloed child preserves other solos")
	{
		toggle(firstId);
		toggle(secondId);
		toggle(otherId);
		manager.moveChannel(firstId, 1, 1);
		model.flush();
		const auto view = model.read();
		const auto& doc = view.getDocument();
		REQUIRE_FALSE(doc.tracks.getChannel(firstId).isSoloed());
		REQUIRE(doc.tracks.getChannel(groupId).isSoloed());
		REQUIRE(doc.tracks.getChannel(otherGroupId).isSoloed());
		REQUIRE(doc.mixer.hasSolos);
		REQUIRE_FALSE(doc.tracks.getChannel(firstId).isAudible(doc.mixer.hasSolos));
	}

	SECTION("reordering a soloed child preserves solo state")
	{
		toggle(firstId);
		manager.moveChannel(firstId, 0, 2);
		model.flush();
		const auto view = model.read();
		const auto& doc = view.getDocument();
		REQUIRE(doc.tracks.get(0).getChannelIndex(firstId) == 2);
		REQUIRE(doc.tracks.getChannel(firstId).isSoloed());
		REQUIRE(doc.tracks.getChannel(groupId).isSoloed());
		REQUIRE(doc.mixer.hasSolos);
	}
}

TEST_CASE("Sample loading resets channel playback", "[channel-manager]")
{
	using namespace giada;
	using namespace giada::m;

	model::Model model;
	ChannelManager manager(model);
	manager.onChannelsAltered = [] {};
	const ID channelId{42};
	auto params = std::make_shared<model::Channel::Parameters>();
	auto previewParams = std::make_shared<model::Channel::Parameters>();

	model.write(model::SwapType::HARD, [&](model::ModelEdit& edit)
	{
		auto& track = edit.getDocument().tracks.add(100, false);
		track.addChannel(model::Channel(ChannelType::SAMPLE, channelId, /*length=*/4));
		track.addChannel(model::Channel(ChannelType::PREVIEW, PREVIEW_CHANNEL_ID, /*length=*/4));
		edit.getAssets().channelsParameters.set(channelId, params);
		edit.getAssets().channelsParameters.set(PREVIEW_CHANNEL_ID, previewParams);
	});
	model.flush();

	SECTION("loading and freeing samples across scenes")
	{
		params->setTracker(123);
		params->setPlayStatus(ChannelStatus::PLAY);
		manager.loadSampleChannel(channelId, makeWave(ID{10}), "a.wav", Scene{0});
		REQUIRE(params->getTracker() == 0);
		REQUIRE(params->getPlayStatus() == ChannelStatus::OFF);

		manager.loadSampleChannel(channelId, makeWave(ID{11}), "b.wav", Scene{1});
		params->setTracker(123);
		params->setPlayStatus(ChannelStatus::PLAY);
		manager.freeSampleChannel(channelId, Scene{0});
		REQUIRE(params->getTracker() == 0);
		REQUIRE(params->getPlayStatus() == ChannelStatus::OFF);

		params->setTracker(123);
		manager.freeSampleChannel(channelId, Scene{1});
		REQUIRE(params->getTracker() == 0);
		REQUIRE(params->getPlayStatus() == ChannelStatus::EMPTY);
	}

	SECTION("loading and freeing a preview")
	{
		manager.loadSampleChannel(channelId, makeWave(ID{10}), "a.wav", Scene{0});
		previewParams->setTracker(123);
		previewParams->setPlayStatus(ChannelStatus::PLAY);
		manager.loadWaveInPreviewChannel(channelId, Scene{0});
		model.flush();
		REQUIRE(previewParams->getTracker() == 0);
		REQUIRE(previewParams->getPlayStatus() == ChannelStatus::OFF);

		manager.setPreviewTracker(25);
		model.flush();
		REQUIRE(previewParams->getTracker() == 25);

		previewParams->setTracker(123);
		previewParams->setPlayStatus(ChannelStatus::PLAY);
		manager.freeWaveInPreviewChannel();
		model.flush();
		REQUIRE(previewParams->getTracker() == 0);
		REQUIRE(previewParams->getPlayStatus() == ChannelStatus::EMPTY);
	}

	SECTION("a recorded loop starts at the current frame")
	{
		model.write(model::SwapType::HARD, [channelId](model::DocumentEdit& edit)
		{
			auto& channel = edit.get().tracks.getChannel(channelId);
			channel.armed = true;
			channel.sampleChannel->mode = SamplePlayerMode::LOOP_BASIC;
			channel.sampleChannel->overdubProtection = true;
		});
		model.flush();

		manager.onChannelRecorded = [](Frame frames)
		{
			auto wave = std::make_shared<model::Wave>(ID{10});
			wave->alloc(frames, 2, 44100, 16);
			return wave;
		};
		mcl::AudioBuffer buffer;
		buffer.alloc(64, 2);
		params->setTracker(123);
		params->setPlayStatus(ChannelStatus::EMPTY);
		manager.finalizeInputRec(buffer, 64, 32, Scene{0});
		model.flush();
		REQUIRE(params->getTracker() == 32);
		REQUIRE(params->getPlayStatus() == ChannelStatus::PLAY);
	}
}

TEST_CASE("Model", "[model]")
{
	using namespace giada;
	using namespace giada::m::model;

	Model model;
	const ID waveId{42};

	SECTION("single-part writes see earlier writes and only notify their own part")
	{
		bool assetsSawDocument = false;
		bool assetsSawEdit = false;
		bool documentSawAssets = false;

		model.write(SwapType::SOFT, [](DocumentEdit& edit)
		{
			edit.get().kernelAudio.samplerate = 12345;
		});
		model.flush();
		REQUIRE(model.pollDocumentChanges() == SwapType::SOFT);
		REQUIRE(model.pollAssetsChanges() == SwapType::NONE);

		model.write(SwapType::HARD, [&](AssetsEdit& edit)
		{
			assetsSawDocument = edit.view().getDocument().kernelAudio.samplerate == 12345;
			edit.get().waves.set(waveId, std::make_shared<model::Wave>(waveId));
			assetsSawEdit = edit.view().getAssets().waves.find(waveId) != nullptr;
		});
		model.write(SwapType::SOFT, [&](DocumentEdit& edit)
		{
			edit.get().kernelAudio.samplerate = 23456;
			documentSawAssets = edit.view().getAssets().waves.find(waveId) != nullptr &&
			    edit.view().getDocument().kernelAudio.samplerate == 23456;
		});
		model.flush();

		REQUIRE(assetsSawDocument);
		REQUIRE(assetsSawEdit);
		REQUIRE(documentSawAssets);
		REQUIRE(model.pollDocumentChanges() == SwapType::SOFT);
		REQUIRE(model.pollAssetsChanges() == SwapType::HARD);
	}

	SECTION("combined writes and owning reads")
	{
		model.write(SwapType::SOFT, [&](ModelEdit& edit)
		{
			edit.getDocument().kernelAudio.samplerate = 12345;
			edit.getAssets().waves.set(waveId, std::make_shared<model::Wave>(waveId));
			edit.getParameters().mixer.setActive(true);
		});
		model.flush();

		const auto oldView = [&model]()
		{
			const auto view = model.read();
			const auto copy = view;
			return copy;
		}();
		model.write(SwapType::HARD, [&](ModelEdit& edit)
		{
			edit.getDocument().kernelAudio.samplerate = 23456;
			edit.getAssets().waves.remove(waveId);
		});
		model.flush();

		const auto newView = model.read();
		REQUIRE(oldView.getDocument().kernelAudio.samplerate == 12345);
		REQUIRE(oldView.getAssets().waves.find(waveId) != nullptr);
		REQUIRE(newView.getDocument().kernelAudio.samplerate == 23456);
		REQUIRE(newView.getAssets().waves.find(waveId) == nullptr);
		REQUIRE(newView.getParameters().mixer.isActive());
		REQUIRE(model.pollDocumentChanges() == SwapType::HARD);
		REQUIRE(model.pollAssetsChanges() == SwapType::HARD);
	}

	SECTION("realtime read sees published changes")
	{
		model.write(SwapType::NONE, [](DocumentEdit& edit)
		{
			edit.get().kernelAudio.samplerate = 12345;
		});
		model.flush();

		const auto view = model.readRealtime();
		REQUIRE(view.getDocument().kernelAudio.samplerate == 12345);
		REQUIRE_FALSE(view.getParameters().mixer.isActive());
		REQUIRE(model.pollDocumentChanges() == SwapType::NONE);
	}

	SECTION("saving samples with the same project path assigns distinct files")
	{
		const auto        sourcePath  = std::filesystem::path(TEST_RESOURCES_DIR) / "test.wav";
		const std::string projectPath = sourcePath.parent_path().string();
		const std::string wavePath    = sourcePath.string();
		const ID          channelId{1};
		const ID          cloneId{43};

		model.write(SwapType::HARD, [&](ModelEdit& edit)
		{
			model::Channel channel(ChannelType::SAMPLE, channelId, /*length=*/4);
			channel.loadSample({waveId, wavePath, FrameRange{0, 64}}, Scene{0});
			channel.loadSample({cloneId, wavePath, FrameRange{0, 64}}, Scene{1});
			edit.getDocument().tracks.add(100, false).addChannel(std::move(channel));
			edit.getAssets().waves.set(waveId, std::make_shared<giada::m::model::Wave>(waveId));
			edit.getAssets().waves.set(cloneId, std::make_shared<giada::m::model::Wave>(cloneId));
		});
		model.flush();

		giada::m::Patch patch;
		model.store(patch, projectPath);

		const auto  view      = model.read();
		const auto& channel   = view.getDocument().tracks.getChannel(channelId);
		const auto  firstPath = channel.sampleChannel->getWavePath(Scene{0});
		const auto  clonePath = channel.sampleChannel->getWavePath(Scene{1});

		REQUIRE(firstPath == wavePath);
		REQUIRE(clonePath != firstPath);
		REQUIRE(std::filesystem::path(clonePath).parent_path().string() == projectPath);
		REQUIRE(patch.waves.size() == 2);
		REQUIRE(patch.waves[0].path == std::filesystem::path(firstPath).filename().string());
		REQUIRE(patch.waves[1].path == std::filesystem::path(clonePath).filename().string());

		giada::m::Patch secondPatch;
		model.store(secondPatch, projectPath);
		const auto  secondView    = model.read();
		const auto& secondChannel = secondView.getDocument().tracks.getChannel(channelId);
		REQUIRE(secondChannel.sampleChannel->getWavePath(Scene{0}) == firstPath);
		REQUIRE(secondChannel.sampleChannel->getWavePath(Scene{1}) == clonePath);
	}
}

TEST_CASE("Sample press handles playback and quantization", "[sampleReactions]")
{
	using namespace giada;
	using namespace giada::m;

	const ID       channelId{1};
	model::Channel channel(ChannelType::SAMPLE, channelId, /*length=*/4);
	model::Assets  assets;
	assets.channelsParameters.set(channelId, std::make_shared<model::Channel::Parameters>());
	assets.channelsRendering.set(channelId, std::make_shared<model::Channel::Rendering>(
	    ChannelType::SAMPLE, 48000, 256, ResamplerQuality::LINEAR, StretcherQuality::FAST));
	const auto  channelView = model::makeChannelView(channel, assets, Scene{0});
	const auto& params      = channelView.getParameters();
	params.setVolumeInternal(0.25f);

	SECTION("enabled uses the incoming velocity")
	{
		rendering::pressSampleChannel(channelView, SamplePlayerMode::SINGLE_BASIC,
		    0.5f, false, false, true);
		REQUIRE(params.getVolumeInternal() == 0.5f);
		REQUIRE(params.getPlayStatus() == ChannelStatus::PLAY);
	}

	SECTION("disabled resets an earlier action's volume")
	{
		rendering::pressSampleChannel(channelView, SamplePlayerMode::SINGLE_BASIC,
		    0.5f, false, false, false);
		REQUIRE(params.getVolumeInternal() == 1.0f);
		REQUIRE(params.getPlayStatus() == ChannelStatus::PLAY);
	}

	SECTION("quantized start defers state and keeps the first velocity")
	{
		rendering::pressSampleChannel(channelView, SamplePlayerMode::SINGLE_BASIC,
		    0.5f, true, false, true);
		rendering::pressSampleChannel(channelView, SamplePlayerMode::SINGLE_BASIC,
		    0.9f, true, false, true);
		REQUIRE(params.getPlayStatus() == ChannelStatus::OFF);
		REQUIRE(params.getVolumeInternal() == 0.25f);

		const auto action = channelView.getRendering().getQuantizer().advance(
		    {900, 1100}, Tick{3840}, 1000, 60.0f, 1);
		REQUIRE(action);
		CHECK(action->type == Quantizer::ActionType::SAMPLE_START);
		CHECK(action->velocity == 0.5f);
	}

	SECTION("quantized start uses default volume when velocity is disabled")
	{
		rendering::pressSampleChannel(channelView, SamplePlayerMode::SINGLE_BASIC,
		    0.5f, true, false, false);
		const auto action = channelView.getRendering().getQuantizer().advance(
		    {900, 1100}, Tick{3840}, 1000, 60.0f, 1);
		REQUIRE(action);
		CHECK(action->velocity == 1.0f);
		CHECK(params.getVolumeInternal() == 0.25f);
	}

	SECTION("quantized retrigger defers rewind")
	{
		params.setPlayStatus(ChannelStatus::PLAY);
		rendering::pressSampleChannel(channelView, SamplePlayerMode::SINGLE_RETRIG,
		    0.5f, true, false, true);
		REQUIRE(params.getPlayStatus() == ChannelStatus::PLAY);
		REQUIRE(channelView.getRendering().getPendingRenderMode() == rendering::RenderInfo::Mode::NONE);
		const auto action = channelView.getRendering().getQuantizer().advance(
		    {900, 1100}, Tick{3840}, 1000, 60.0f, 1);
		REQUIRE(action);
		CHECK(action->type == Quantizer::ActionType::SAMPLE_RETRIGGER);
	}

	SECTION("unquantized retrigger rewinds immediately")
	{
		params.setPlayStatus(ChannelStatus::PLAY);
		rendering::pressSampleChannel(channelView, SamplePlayerMode::SINGLE_RETRIG,
		    0.5f, false, false, true);
		REQUIRE(channelView.getRendering().getPendingRenderMode() == rendering::RenderInfo::Mode::REWIND);
		CHECK_FALSE(channelView.getRendering().getQuantizer().advance(
		    {900, 1100}, Tick{3840}, 1000, 60.0f, 1));
	}

	SECTION("loop starts retain their existing waiting behavior")
	{
		rendering::pressSampleChannel(channelView, SamplePlayerMode::SINGLE_BASIC,
		    0.5f, true, true, true);
		REQUIRE(params.getPlayStatus() == ChannelStatus::WAIT);
		CHECK_FALSE(channelView.getRendering().getQuantizer().advance(
		    {900, 1100}, Tick{3840}, 1000, 60.0f, 1));
	}

	SECTION("advance starts the quantized sample at the grid offset")
	{
		model::Sequencer sequencer;
		sequencer.setBpm(60.0f);
		sequencer.quantize = 1;
		rendering::pressSampleChannel(channelView, SamplePlayerMode::SINGLE_BASIC,
		    0.5f, true, false, true);
		const Sequencer::EventBuffer events;
		const auto beforeGrid = rendering::advanceSampleChannel(
		    channelView, events, {200, 900}, sequencer, 1000);
		REQUIRE(beforeGrid.mode == rendering::RenderInfo::Mode::NONE);
		REQUIRE(params.getPlayStatus() == ChannelStatus::OFF);
		REQUIRE(params.getVolumeInternal() == 0.25f);

		const auto onGrid = rendering::advanceSampleChannel(
		    channelView, events, {900, 1100}, sequencer, 1000);
		CHECK(onGrid.mode == rendering::RenderInfo::Mode::NORMAL);
		CHECK(onGrid.offset == 100);
		CHECK(params.getPlayStatus() == ChannelStatus::PLAY);
		CHECK(params.getVolumeInternal() == 0.5f);
	}

	SECTION("advance retriggers the quantized sample at the grid offset")
	{
		model::Sequencer sequencer;
		sequencer.setBpm(60.0f);
		sequencer.quantize = 1;
		params.setPlayStatus(ChannelStatus::PLAY);
		rendering::pressSampleChannel(channelView, SamplePlayerMode::SINGLE_RETRIG,
		    0.5f, true, false, true);
		const Sequencer::EventBuffer events;
		const auto info = rendering::advanceSampleChannel(
		    channelView, events, {900, 1100}, sequencer, 1000);
		CHECK(info.mode == rendering::RenderInfo::Mode::REWIND);
		CHECK(info.offset == 100);
		CHECK(params.getPlayStatus() == ChannelStatus::PLAY);
		CHECK(params.getVolumeInternal() == 0.25f);
	}

	SECTION("disabling quantization clears pending and queued sample actions")
	{
		model::Sequencer sequencer;
		sequencer.setBpm(60.0f);
		sequencer.quantize = 1;
		const Sequencer::EventBuffer events;

		rendering::pressSampleChannel(channelView, SamplePlayerMode::SINGLE_BASIC,
		    0.5f, true, false, true);
		const auto beforeGrid = rendering::advanceSampleChannel(
		    channelView, events, {200, 300}, sequencer, 1000);
		REQUIRE(beforeGrid.mode == rendering::RenderInfo::Mode::NONE);
		rendering::pressSampleChannel(channelView, SamplePlayerMode::SINGLE_BASIC,
		    0.9f, true, false, true);

		sequencer.quantize = 0;
		rendering::advanceSampleChannel(channelView, events, {300, 400}, sequencer, 1000);
		sequencer.quantize = 1;
		const auto onGrid = rendering::advanceSampleChannel(
		    channelView, events, {900, 1100}, sequencer, 1000);
		CHECK(onGrid.mode == rendering::RenderInfo::Mode::NONE);
		CHECK(params.getPlayStatus() == ChannelStatus::OFF);
	}
}
