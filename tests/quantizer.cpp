#include "src/core/quantizer.h"
#include <catch2/catch_test_macros.hpp>

TEST_CASE("Quantizer returns the first action when the grid line reaches the block", "[Quantizer]")
{
	using Quantizer = giada::m::Quantizer;
	Quantizer q;
	q.enqueue({Quantizer::ActionType::SAMPLE_START, 0.3f});
	q.enqueue({Quantizer::ActionType::SAMPLE_START, 0.9f});

	REQUIRE_FALSE(q.advance({200, 900}, giada::Tick{3840}, 1000, 60.0f, 1));
	q.enqueue({Quantizer::ActionType::SAMPLE_RETRIGGER});
	REQUIRE_FALSE(q.advance({900, 1000}, giada::Tick{3840}, 1000, 60.0f, 1));

	const auto action = q.advance({1000, 1010}, giada::Tick{3840}, 1000, 60.0f, 1);
	REQUIRE(action);
	CHECK(action->type == Quantizer::ActionType::SAMPLE_START);
	CHECK(action->velocity == 0.3f);
	CHECK(action->offset == 0);
	CHECK_FALSE(q.advance({1990, 2010}, giada::Tick{3840}, 1000, 60.0f, 1));

	q.enqueue({Quantizer::ActionType::SAMPLE_RETRIGGER});
	const auto nextAction = q.advance({1990, 2010}, giada::Tick{3840}, 1000, 60.0f, 1);
	REQUIRE(nextAction);
	CHECK(nextAction->type == Quantizer::ActionType::SAMPLE_RETRIGGER);
	CHECK(nextAction->offset == 10);
}

TEST_CASE("Quantizer returns the frame offset across the loop boundary", "[Quantizer]")
{
	using Quantizer = giada::m::Quantizer;
	Quantizer q;
	q.enqueue({Quantizer::ActionType::SEQUENCER_REWIND});
	const auto action = q.advance({3900, 4100}, giada::Tick{3840}, 1000, 60.0f, 1);
	REQUIRE(action);
	CHECK(action->type == Quantizer::ActionType::SEQUENCER_REWIND);
	CHECK(action->offset == 100);
	CHECK_FALSE(q.advance({0, 100}, giada::Tick{3840}, 1000, 60.0f, 1));
}

TEST_CASE("Quantizer clear discards pending and queued actions", "[Quantizer]")
{
	using Quantizer = giada::m::Quantizer;
	Quantizer q;
	q.enqueue({Quantizer::ActionType::SAMPLE_START});
	REQUIRE_FALSE(q.advance({200, 900}, giada::Tick{3840}, 1000, 60.0f, 1));
	q.enqueue({Quantizer::ActionType::SAMPLE_RETRIGGER});

	q.clear();
	CHECK_FALSE(q.advance({900, 1100}, giada::Tick{3840}, 1000, 60.0f, 1));
	q.enqueue({Quantizer::ActionType::SEQUENCER_REWIND});
	const auto action = q.advance({1900, 2100}, giada::Tick{3840}, 1000, 60.0f, 1);
	REQUIRE(action);
	CHECK(action->type == Quantizer::ActionType::SEQUENCER_REWIND);
}

TEST_CASE("Quantizer uses the value supplied to each advance", "[Quantizer]")
{
	using Quantizer = giada::m::Quantizer;
	Quantizer q;
	q.enqueue({Quantizer::ActionType::SAMPLE_START});

	REQUIRE_FALSE(q.advance({200, 900}, giada::Tick{3840}, 1000, 60.0f, 1));
	REQUIRE_FALSE(q.advance({900, 1100}, giada::Tick{3840}, 1000, 60.0f, 0));
	const auto action = q.advance({1100, 1510}, giada::Tick{3840}, 1000, 60.0f, 2);
	REQUIRE(action);
	CHECK(action->offset == 400);
}

TEST_CASE("Quantizer maps grid settings to beat subdivisions", "[Quantizer]")
{
	using Quantizer = giada::m::Quantizer;
	Quantizer q;
	q.enqueue({Quantizer::ActionType::SAMPLE_START});

	SECTION("setting 5 uses sixths of a beat")
	{
		REQUIRE_FALSE(q.advance({120, 130}, giada::Tick{3840}, 1000, 60.0f, 5));
		const auto action = q.advance({160, 170}, giada::Tick{3840}, 1000, 60.0f, 5);
		REQUIRE(action);
		CHECK(action->offset == 7);
	}

	SECTION("setting 6 uses eighths of a beat")
	{
		const auto action = q.advance({120, 130}, giada::Tick{3840}, 1000, 60.0f, 6);
		REQUIRE(action);
		CHECK(action->offset == 5);
	}
}
