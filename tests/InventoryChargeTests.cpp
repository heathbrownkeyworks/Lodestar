#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <limits>

#include "surfaces/inventory/ChargeRules.h"

namespace ChargeRules = Lodestar::Inventory::ChargeRules;

TEST_CASE("ClampPercent clamps invalid and out-of-range values", "[inventory][charge]")
{
    CHECK(ChargeRules::ClampPercent(0.0) == Catch::Approx(0.0));
    CHECK(ChargeRules::ClampPercent(42.5) == Catch::Approx(42.5));
    CHECK(ChargeRules::ClampPercent(100.0) == Catch::Approx(100.0));
    CHECK(ChargeRules::ClampPercent(-12.0) == Catch::Approx(0.0));
    CHECK(ChargeRules::ClampPercent(135.0) == Catch::Approx(100.0));
    CHECK(ChargeRules::ClampPercent(std::numeric_limits<double>::quiet_NaN()) == Catch::Approx(0.0));
    CHECK(ChargeRules::ClampPercent(std::numeric_limits<double>::infinity()) == Catch::Approx(0.0));
    CHECK(ChargeRules::ClampPercent(-std::numeric_limits<double>::infinity()) == Catch::Approx(0.0));
}

TEST_CASE("IsChargeablePercent accepts finite percentages strictly below 100", "[inventory][charge]")
{
    CHECK(ChargeRules::IsChargeablePercent(0.0));
    CHECK(ChargeRules::IsChargeablePercent(50.0));
    CHECK(ChargeRules::IsChargeablePercent(99.5));
    CHECK_FALSE(ChargeRules::IsChargeablePercent(100.0));
    CHECK_FALSE(ChargeRules::IsChargeablePercent(105.0));
    CHECK_FALSE(ChargeRules::IsChargeablePercent(-0.1));
    CHECK_FALSE(ChargeRules::IsChargeablePercent(std::numeric_limits<double>::quiet_NaN()));
    CHECK_FALSE(ChargeRules::IsChargeablePercent(std::numeric_limits<double>::infinity()));
}

TEST_CASE("ProjectedCharge handles partial fill, capping, and invalid additions", "[inventory][charge]")
{
    CHECK(ChargeRules::ProjectedCharge(20.0, 35.0) == Catch::Approx(55.0));
    CHECK(ChargeRules::ProjectedCharge(80.0, 50.0) == Catch::Approx(100.0));
    CHECK(ChargeRules::ProjectedCharge(0.0, 100.0) == Catch::Approx(100.0));
    CHECK(ChargeRules::ProjectedCharge(40.0, -15.0) == Catch::Approx(40.0));
    CHECK(ChargeRules::ProjectedCharge(40.0, std::numeric_limits<double>::quiet_NaN()) == Catch::Approx(40.0));
    CHECK(ChargeRules::ProjectedCharge(std::numeric_limits<double>::quiet_NaN(), 25.0) == Catch::Approx(25.0));
    CHECK(ChargeRules::ProjectedCharge(-10.0, 15.0) == Catch::Approx(15.0));
}

TEST_CASE("IsValidSoulGemChoice validates weapon match and gem bounds", "[inventory][charge]")
{
    CHECK(ChargeRules::IsValidSoulGemChoice(3, 3, 0, 2));
    CHECK(ChargeRules::IsValidSoulGemChoice(3, 3, 1, 2));
    CHECK_FALSE(ChargeRules::IsValidSoulGemChoice(3, 4, 0, 2));
    CHECK_FALSE(ChargeRules::IsValidSoulGemChoice(-1, -1, 0, 2));
    CHECK_FALSE(ChargeRules::IsValidSoulGemChoice(3, -1, 0, 2));
    CHECK_FALSE(ChargeRules::IsValidSoulGemChoice(3, 3, -1, 2));
    CHECK_FALSE(ChargeRules::IsValidSoulGemChoice(3, 3, 2, 2));
    CHECK_FALSE(ChargeRules::IsValidSoulGemChoice(3, 3, 0, 0));
}
