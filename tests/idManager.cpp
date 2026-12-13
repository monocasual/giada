#include "../src/core/idManager.h"
#include <catch2/catch_test_macros.hpp>

TEST_CASE("IdManager")
{
	using namespace giada;
	using namespace giada::m;

	IdManager idManager;

	SECTION("Test generation")
	{
		REQUIRE(idManager.generate() == ID{1});
		REQUIRE(idManager.generate() == ID{2});
		REQUIRE(idManager.getNext() == ID{3});
	}

	SECTION("Test explicit ids are returned as they are")
	{
		REQUIRE(idManager.generate(ID{10}) == ID{10});
		REQUIRE(idManager.get() == ID{10});
	}

	SECTION("Test out-of-order explicit ids never lower the counter")
	{
		idManager.generate(ID{36});
		idManager.generate(ID{32});
		idManager.generate(ID{31});

		REQUIRE(idManager.get() == ID{36});
		REQUIRE(idManager.generate() == ID{37});
	}

	SECTION("Test set() ignores invalid and lower ids")
	{
		idManager.set(ID{5});
		idManager.set(ID{});
		idManager.set(ID{3});

		REQUIRE(idManager.get() == ID{5});
	}
}
