#include "src/core/model/model.h"
#include "src/core/rendering/sampleReactions.h"
#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <memory>
#include <utility>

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
			model::Channel channel(ChannelType::SAMPLE, channelId);
			channel.loadSample({waveId, wavePath}, Scene{0});
			channel.loadSample({cloneId, wavePath}, Scene{1});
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

TEST_CASE("Sample press applies velocity as volume", "[sampleReactions]")
{
	using namespace giada;
	using namespace giada::m;

	const ID       channelId{1};
	model::Channel channel(ChannelType::SAMPLE, channelId);
	model::Assets  assets;
	assets.channelsParameters.set(channelId, std::make_shared<model::Channel::Parameters>());
	assets.channelsRendering.set(channelId, std::make_shared<model::Channel::Rendering>(
	    ChannelType::SAMPLE, 48000, 256, Resampler::Quality::LINEAR));
	const auto  channelView = model::makeChannelView(channel, assets);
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
}
