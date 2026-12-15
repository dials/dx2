#include <gtest/gtest.h>

#include <dx2/profile.hpp>
#include <dx2/profile_ops.hpp>

#include <stdexcept>
#include <type_traits>
#include <variant>

namespace {

Profile make_gaussianrs() {
    return GaussianRSProfile(0.01, 0.02, 3.0);
}

Profile make_ellipsoids6() {
    Vector6d params;
    params << 1.0, 2.0, 3.0, 4.0, 5.0, 6.0;

    return EllipsoidProfileS6(params);
}

// ============================================================
// require_gaussianrs
// ============================================================

TEST(ProfileOpsTest, RequireGaussianRS) {
    Profile profile = make_gaussianrs();

    GaussianRSProfile& result =
        profile_ops::require_gaussianrs(profile);

    // Verify that the returned reference refers to the
    // original object stored in the variant.
    EXPECT_EQ(
        &result,
        &std::get<GaussianRSProfile>(profile)
    );
}

TEST(ProfileOpsTest, RequireGaussianRSConst) {
    const Profile profile = make_gaussianrs();

    const GaussianRSProfile& result =
        profile_ops::require_gaussianrs(profile);

    EXPECT_EQ(
        &result,
        &std::get<GaussianRSProfile>(profile)
    );

    static_assert(std::is_same_v<
        decltype(profile_ops::require_gaussianrs(profile)),
        const GaussianRSProfile&
    >);
}

TEST(ProfileOpsTest, RequireGaussianRSWrongType) {
    Profile profile = make_ellipsoids6();

    EXPECT_THROW(
        profile_ops::require_gaussianrs(profile),
        std::invalid_argument
    );
}

TEST(ProfileOpsTest, RequireGaussianRSWrongTypeConst) {
    const Profile profile = make_ellipsoids6();

    EXPECT_THROW(
        profile_ops::require_gaussianrs(profile),
        std::invalid_argument
    );
}

// ============================================================
// require_ellipsoids6
// ============================================================

TEST(ProfileOpsTest, RequireEllipsoidS6) {
    Profile profile = make_ellipsoids6();

    EllipsoidProfileS6& result =
        profile_ops::require_ellipsoids6(profile);

    EXPECT_EQ(
        &result,
        &std::get<EllipsoidProfileS6>(profile)
    );
}

TEST(ProfileOpsTest, RequireEllipsoidS6Const) {
    const Profile profile = make_ellipsoids6();

    const EllipsoidProfileS6& result =
        profile_ops::require_ellipsoids6(profile);

    EXPECT_EQ(
        &result,
        &std::get<EllipsoidProfileS6>(profile)
    );

    static_assert(std::is_same_v<
        decltype(profile_ops::require_ellipsoids6(profile)),
        const EllipsoidProfileS6&
    >);
}

TEST(ProfileOpsTest, RequireEllipsoidS6WrongType) {
    Profile profile = make_gaussianrs();

    EXPECT_THROW(
        profile_ops::require_ellipsoids6(profile),
        std::invalid_argument
    );
}

TEST(ProfileOpsTest, RequireEllipsoidS6WrongTypeConst) {
    const Profile profile = make_gaussianrs();

    EXPECT_THROW(
        profile_ops::require_ellipsoids6(profile),
        std::invalid_argument
    );
}

} // namespace