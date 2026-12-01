#include "../src/core/eventDispatcher.h"
#include <catch2/catch_test_macros.hpp>
#include <atomic>
#include <chrono>
#include <future>

TEST_CASE("EventDispatcher discards pending events on stop", "[EventDispatcher]")
{
	giada::m::EventDispatcher dispatcher;
	std::atomic<bool>         pendingEventRan = false;
	std::promise<void>        marker;
	auto                      markerReached = marker.get_future();

	REQUIRE(dispatcher.pumpEvent([&] { pendingEventRan.store(true); }));
	dispatcher.stop();

	REQUIRE(dispatcher.pumpEvent([&] { marker.set_value(); }));
	dispatcher.start();
	const auto result = markerReached.wait_for(std::chrono::seconds(1));
	dispatcher.stop();

	REQUIRE(result == std::future_status::ready);
	REQUIRE_FALSE(pendingEventRan.load());
}
