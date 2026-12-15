#include <gtest/gtest.h>
#include <dx2/profile.hpp>
#include <nlohmann/json.hpp>

#include <stdexcept>

using json = nlohmann::json;

// ============================================================
// GaussianRSProfile
// ============================================================

TEST(GaussianRSProfileTest, ConstructAndSerialize) {
    GaussianRSProfile profile(0.01, 0.02, 3.0);

    json data = profile.to_json();

    EXPECT_EQ(data["__id__"], "gaussian_rs");
    EXPECT_DOUBLE_EQ(data["sigma_b"].get<double>(), 0.01);
    EXPECT_DOUBLE_EQ(data["sigma_m"].get<double>(), 0.02);
    EXPECT_DOUBLE_EQ(data["n_sigma"].get<double>(), 3.0);
}

TEST(GaussianRSProfileTest, ConstructFromJson) {
    json data = {
        {"__id__", "gaussian_rs"},
        {"sigma_b", 0.01},
        {"sigma_m", 0.02},
        {"n_sigma", 3.0}
    };

    GaussianRSProfile profile(data);

    json result = profile.to_json();

    EXPECT_EQ(result, data);
}

TEST(GaussianRSProfileTest, JsonRoundTrip) {
    GaussianRSProfile original(0.01, 0.02, 3.0);

    GaussianRSProfile restored(original.to_json());

    EXPECT_EQ(restored.to_json(), original.to_json());
}


// ============================================================
// EllipsoidProfileS6
// ============================================================

TEST(EllipsoidProfileS6Test, ConstructAndSerialize) {
    Vector6d params;
    params << 1.0, 2.0, 3.0, 4.0, 5.0, 6.0;

    EllipsoidProfileS6 profile(params);

    json data = profile.to_json();

    EXPECT_EQ(data["__id__"], "ellipsoid");
    EXPECT_EQ(data["parameterisation"], "simple6");

    ASSERT_EQ(data["parameters"].size(), 6);

    for (std::size_t i = 0; i < 6; ++i) {
        EXPECT_DOUBLE_EQ(
            data["parameters"][i].get<double>(),
            params[i]
        );
    }
}

TEST(EllipsoidProfileS6Test, ConstructFromJson) {
    json data = {
        {"__id__", "ellipsoid"},
        {"parameterisation", "simple6"},
        {"parameters", {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}}
    };

    EllipsoidProfileS6 profile(data);

    json result = profile.to_json();

    EXPECT_EQ(result["parameters"], data["parameters"]);
    EXPECT_EQ(result["__id__"], "ellipsoid");
    EXPECT_EQ(result["parameterisation"], "simple6");
}

TEST(EllipsoidProfileS6Test, JsonRoundTrip) {
    Vector6d params;
    params << 1.0, 2.0, 3.0, 4.0, 5.0, 6.0;

    EllipsoidProfileS6 original(params);

    EllipsoidProfileS6 restored(original.to_json());

    EXPECT_EQ(
        restored.to_json(),
        original.to_json()
    );
}

TEST(EllipsoidProfileS6Test, InvalidParameterCount) {
    json data = {
        {"parameters", {1.0, 2.0, 3.0}}
    };

    EXPECT_THROW(
        EllipsoidProfileS6 profile(data),
        std::runtime_error
    );
}

TEST(EllipsoidProfileS6Test, CovarianceMatrix) {
    Vector6d params;
    params << 1.0, 2.0, 3.0, 4.0, 5.0, 6.0;

    EllipsoidProfileS6 profile(params);

    json data = profile.to_json();

    ASSERT_TRUE(data.contains("sigma"));

    const json& sigma = data["sigma"];

    ASSERT_EQ(sigma.size(), 3);

    for (const auto& row : sigma) {
        ASSERT_EQ(row.size(), 3);
    }

    // M = [1 0 0]
    //     [2 3 0]
    //     [4 5 6]
    //
    // Sigma = M * M^T
    //
    // Sigma = [ 1  2  4]
    //         [ 2 13 23]
    //         [ 4 23 77]

    const double expected[3][3] = {
        {1.0,  2.0,  4.0},
        {2.0, 13.0, 23.0},
        {4.0, 23.0, 77.0}
    };

    for (std::size_t i = 0; i < 3; ++i) {
        for (std::size_t j = 0; j < 3; ++j) {
            EXPECT_DOUBLE_EQ(
                sigma[i][j].get<double>(),
                expected[i][j]
            );
        }
    }
}