#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "core/allocator.h"
#include "core/color.h"
#include "core/constants.h"
#include "core/error.h"
#include "core/utils.h"
#include "math/vector.h"
#include "test/test.h"
#include "test/tolerances.h"
#include "upsampling/loader.h"
#include "upsampling/solver.h"

namespace lambda {
    namespace {
        class LoaderTest : public IOTest {
            protected:
                float * scale;
                Vector<float, 3> (* table)[constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION];

                void SetUp() override {
                    scale = allocator.allocate<float>(constants::UPSAMPLING_RESOLUTION);
                    table = allocator.allocate<Vector<float, 3>[constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION]>(3);

                    for (int i = 0; i < constants::UPSAMPLING_RESOLUTION; i++) scale[i] = float(i) / float(constants::UPSAMPLING_RESOLUTION - 1);

                    for (int c = 0; c < 3; c++)
                        for (int i = 0; i < constants::UPSAMPLING_RESOLUTION; i++)
                            for (int j = 0; j < constants::UPSAMPLING_RESOLUTION; j++)
                                for (int k = 0; k < constants::UPSAMPLING_RESOLUTION; k++)
                                    for (int m = 0; m < 3; m++) table[c][i][j][k][m] = float(((c * constants::UPSAMPLING_RESOLUTION + i) * constants::UPSAMPLING_RESOLUTION + j) * constants::UPSAMPLING_RESOLUTION + k) * float(m + 1);
                }

                bool matchesSource(const float * loadedScale, const Vector<float, 3> (* loadedTable)[constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION]) const {
                    return std::memcmp(loadedScale, scale, sizeof(float) * constants::UPSAMPLING_RESOLUTION) == 0 && std::memcmp(loadedTable, table, sizeof(Vector<float, 3>) * 3 * constants::UPSAMPLING_RESOLUTION * constants::UPSAMPLING_RESOLUTION * constants::UPSAMPLING_RESOLUTION) == 0;
                }
        };

        TEST_F(LoaderTest, LoadingMissingFileFails) {
            EXPECT_FALSE(Loader::loadUpsampling("missing-upsampling-file.coeff", scale, table));
        }

        TEST_F(LoaderTest, SavingToUnwritableLocationThrows) {
            EXPECT_THROW(Loader::saveUpsampling("missing-directory/upsampling.coeff", scale, table), FileError);
        }

        TEST_F(LoaderTest, SavedFileHasMagicResolutionAndExpectedSize) {
            std::string path = makePath("upsampling.coeff");

            Loader::saveUpsampling(path, scale, table);

            std::ifstream file(path, std::ios::binary);

            char magic[4];
            uint32_t resolution;

            file.read(magic, 4);
            file.read(reinterpret_cast<char *>(&resolution), sizeof(resolution));

            EXPECT_EQ(std::string(magic, 4), "SPEC");
            EXPECT_EQ(resolution, uint32_t(constants::UPSAMPLING_RESOLUTION));
            EXPECT_EQ(std::filesystem::file_size(path), 4 + sizeof(uint32_t) + sizeof(float) * constants::UPSAMPLING_RESOLUTION + sizeof(float) * 3 * constants::UPSAMPLING_RESOLUTION * constants::UPSAMPLING_RESOLUTION * constants::UPSAMPLING_RESOLUTION * 3);
        }

        TEST_F(LoaderTest, SavedUpsamplingLoadsBackIdentically) {
            std::string path = makePath("upsampling.coeff");

            Loader::saveUpsampling(path, scale, table);

            float * loadedScale = allocator.allocate<float>(constants::UPSAMPLING_RESOLUTION);
            Vector<float, 3> (* loadedTable)[constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION] = allocator.allocate<Vector<float, 3>[constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION]>(3);

            ASSERT_TRUE(Loader::loadUpsampling(path, loadedScale, loadedTable));

            EXPECT_TRUE(matchesSource(loadedScale, loadedTable));
        }

        TEST_F(LoaderTest, LoadingRejectsWrongMagic) {
            std::string path = makePath("upsampling.coeff");

            Loader::saveUpsampling(path, scale, table);

            std::fstream file(path, std::ios::in | std::ios::out | std::ios::binary);

            file.write("XXXX", 4);
            file.close();

            EXPECT_FALSE(Loader::loadUpsampling(path, allocator.allocate<float>(constants::UPSAMPLING_RESOLUTION), allocator.allocate<Vector<float, 3>[constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION]>(3)));
        }

        TEST_F(LoaderTest, LoadingRejectsWrongResolution) {
            std::string path = makePath("upsampling.coeff");

            Loader::saveUpsampling(path, scale, table);

            std::fstream file(path, std::ios::in | std::ios::out | std::ios::binary);

            uint32_t resolution = constants::UPSAMPLING_RESOLUTION / 2;

            file.seekp(4);
            file.write(reinterpret_cast<const char *>(&resolution), sizeof(resolution));
            file.close();

            EXPECT_FALSE(Loader::loadUpsampling(path, allocator.allocate<float>(constants::UPSAMPLING_RESOLUTION), allocator.allocate<Vector<float, 3>[constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION]>(3)));
        }

        TEST_F(LoaderTest, LoadingRejectsTruncatedFile) {
            std::string path = makePath("upsampling.coeff");

            Loader::saveUpsampling(path, scale, table);

            std::filesystem::resize_file(path, std::filesystem::file_size(path) - 1);

            EXPECT_FALSE(Loader::loadUpsampling(path, allocator.allocate<float>(constants::UPSAMPLING_RESOLUTION), allocator.allocate<Vector<float, 3>[constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION]>(3)));
        }

        TEST_F(LoaderTest, LoadingRejectsEmptyFile) {
            EXPECT_FALSE(Loader::loadUpsampling(writeFile("upsampling.coeff", ""), allocator.allocate<float>(constants::UPSAMPLING_RESOLUTION), allocator.allocate<Vector<float, 3>[constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION]>(3)));
        }

        class SolverTest : public ::testing::Test {
            protected:
                inline static ColorSpace space;
                inline static Vector<double, 3> whitepoint;
                inline static std::vector<Vector<double, 3>> response;

                static void SetUpTestSuite() {
                    space = ColorSpace(constants::CHROMATICITIES_SRGB, constants::CIE_D65);

                    response = Solver::integrateResponse(&space, whitepoint);
                }

                static Vector<double, 3> reconstruct(const Vector<double, 3> & coefficients) {
                    Vector<double, 3> color;

                    for (int i = 0; i < constants::CIE_LAMBDA_BINS; i++) {
                        double lambda = double(i) / (constants::CIE_LAMBDA_MAX - constants::CIE_LAMBDA_MIN);

                        color += response[i] * utils::sigmoid((coefficients[0] * lambda + coefficients[1]) * lambda + coefficients[2]);
                    }

                    return color;
                }
        };

        TEST_F(SolverTest, ResponseOfAFullSpectrumIsWhite) {
            Vector<double, 3> white;

            for (int i = 0; i < constants::CIE_LAMBDA_BINS; i++) white += response[i];

            for (int i = 0; i < 3; i++) EXPECT_NEAR(white[i], 1, tolerances::STATISTICAL);
        }

        TEST_F(SolverTest, WhitepointHasUnitLuminanceAndMatchesSpaceWhite) {
            Vector<double, 3> expected = space.toXYZ(Vector<double, 3>(1, 1, 1));

            EXPECT_NEAR(whitepoint[1], 1, tolerances::COARSE);

            for (int i = 0; i < 3; i++) EXPECT_NEAR(whitepoint[i], expected[i], tolerances::STATISTICAL);
        }

        TEST_F(SolverTest, ResidualVanishesForReproducedColor) {
            Vector<double, 3> coefficients(0, 0, 0);

            Vector<double, 3> residual = Solver::residual(&space, reconstruct(coefficients), whitepoint, coefficients, response);

            for (int i = 0; i < 3; i++) EXPECT_NEAR(residual[i], 0, tolerances::STANDARD);
        }

        TEST_F(SolverTest, ResidualMeasuresLabDistanceToTargetColor) {
            Vector<double, 3> coefficients(0, 0, 0);

            Vector<double, 3> residual = Solver::residual(&space, Vector<double, 3>(0.9, 0.2, 0.2), whitepoint, coefficients, response);

            EXPECT_GT(residual.length(), 10);
        }

        TEST_F(SolverTest, WavelengthCoefficientsEvaluateTheSamePolynomial) {
            Vector<double, 3> coefficients(-3, 2, -0.5);

            Vector<float, 3> converted = Solver::denormalizeCoefficients(coefficients);

            for (int lambda = constants::CIE_LAMBDA_MIN; lambda <= constants::CIE_LAMBDA_MAX; lambda += 10) {
                double normalized = double(lambda - constants::CIE_LAMBDA_MIN) / (constants::CIE_LAMBDA_MAX - constants::CIE_LAMBDA_MIN);

                double expected = (coefficients[0] * normalized + coefficients[1]) * normalized + coefficients[2];
                double actual = (double(converted[0]) * lambda + double(converted[1])) * lambda + double(converted[2]);

                EXPECT_NEAR(actual, expected, tolerances::STATISTICAL);
            }
        }

        TEST_F(SolverTest, GrayColorSolvesToConstantSpectrum) {
            Vector<double, 3> coefficients;

            double error = Solver::optimizeCoefficients(&space, Vector<double, 3>(0.4, 0.4, 0.4), whitepoint, coefficients, response);

            EXPECT_NEAR(error, 0, tolerances::STATISTICAL);

            EXPECT_NEAR(coefficients[0], 0, tolerances::STATISTICAL);
            EXPECT_NEAR(coefficients[1], 0, tolerances::STATISTICAL);
            EXPECT_NEAR(coefficients[2], -0.2 / std::sqrt(1 - 0.04), tolerances::STATISTICAL);
        }

        TEST_F(SolverTest, SaturatedColorIsReproducedByTheSolution) {
            Vector<double, 3> target(0.7, 0.3, 0.2);
            Vector<double, 3> coefficients;

            double error = Solver::optimizeCoefficients(&space, target, whitepoint, coefficients, response);

            EXPECT_LT(error, 1);

            Vector<double, 3> color = reconstruct(coefficients);

            for (int i = 0; i < 3; i++) EXPECT_NEAR(color[i], target[i], tolerances::STATISTICAL);
        }

        TEST_F(SolverTest, ConvergedCoefficientsAreLeftUnchanged) {
            Vector<double, 3> target(0.4, 0.4, 0.4);
            Vector<double, 3> coefficients;

            Solver::optimizeCoefficients(&space, target, whitepoint, coefficients, response);

            Vector<double, 3> solution = coefficients;

            Solver::optimizeCoefficients(&space, target, whitepoint, coefficients, response);

            for (int i = 0; i < 3; i++) EXPECT_NEAR(coefficients[i], solution[i], tolerances::COARSE);
        }

        TEST_F(SolverTest, UnreachableColorReturnsFiniteErrorAndCoefficients) {
            Vector<double, 3> coefficients;

            double error = Solver::optimizeCoefficients(&space, Vector<double, 3>(5, -3, 0), whitepoint, coefficients, response);

            EXPECT_TRUE(std::isfinite(error));
            EXPECT_GT(error, 1);

            for (int i = 0; i < 3; i++) EXPECT_TRUE(std::isfinite(coefficients[i]));
        }

        TEST_F(SolverTest, SolutionErrorNeverExceedsInitialError) {
            Vector<double, 3> target(0.2, 0.6, 0.3);
            Vector<double, 3> coefficients;

            double initial = Solver::residual(&space, target, whitepoint, coefficients, response).length();
            double error = Solver::optimizeCoefficients(&space, target, whitepoint, coefficients, response);

            EXPECT_LE(error, initial);
        }

        class SolverGridTest : public SolverTest {
            protected:
                inline static Allocator allocator;
                inline static float * scale;
                inline static Vector<float, 3> (* table)[constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION];

                static void SetUpTestSuite() {
                    SolverTest::SetUpTestSuite();

                    scale = allocator.allocate<float>(constants::UPSAMPLING_RESOLUTION);
                    table = allocator.allocate<Vector<float, 3>[constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION][constants::UPSAMPLING_RESOLUTION]>(3);

                    Solver::solveUpsampling(&space, scale, table);
                }

                static Vector<double, 3> reconstructFromWavelengthCoefficients(const Vector<float, 3> & coefficients) {
                    Vector<double, 3> color;

                    for (int i = 0; i < constants::CIE_LAMBDA_BINS; i++) {
                        double lambda = i + constants::CIE_LAMBDA_MIN;

                        color += response[i] * utils::sigmoid((double(coefficients[0]) * lambda + double(coefficients[1])) * lambda + double(coefficients[2]));
                    }

                    return color;
                }

                static Vector<double, 3> colorAt(int channel, int k, int index, int j) {
                    Vector<double, 3> color;

                    color[channel] = scale[k];
                    color[(channel + 1) % 3] = double(j) / (constants::UPSAMPLING_RESOLUTION - 1) * scale[k];
                    color[(channel + 2) % 3] = double(index) / (constants::UPSAMPLING_RESOLUTION - 1) * scale[k];

                    return color;
                }
        };

        TEST_F(SolverGridTest, DISABLED_ScaleFollowsDoubleSmoothStep) {
            for (int i = 0; i < constants::UPSAMPLING_RESOLUTION; i++) {
                double t = double(i) / (constants::UPSAMPLING_RESOLUTION - 1);

                EXPECT_NEAR(scale[i], utils::smoothStep(utils::smoothStep(t)), tolerances::FINE);
            }
        }

        TEST_F(SolverGridTest, DISABLED_ScaleSpansUnitIntervalIncreasing) {
            EXPECT_EQ(scale[0], 0);
            EXPECT_EQ(scale[constants::UPSAMPLING_RESOLUTION - 1], 1);

            for (int i = 1; i < constants::UPSAMPLING_RESOLUTION; i++) EXPECT_GT(scale[i], scale[i - 1]);
        }

        TEST_F(SolverGridTest, DISABLED_GridReproducesSampledColors) {
            int indices[2] = {constants::UPSAMPLING_RESOLUTION / 3, 2 * constants::UPSAMPLING_RESOLUTION / 3};
            int levels[3] = {constants::UPSAMPLING_RESOLUTION / 3, 2 * constants::UPSAMPLING_RESOLUTION / 3, constants::UPSAMPLING_RESOLUTION - 1};

            for (int channel = 0; channel < 3; channel++)
                for (int k : levels)
                    for (int index : indices)
                        for (int j : indices) {
                            Vector<double, 3> expected = colorAt(channel, k, index, j);
                            Vector<double, 3> actual = reconstructFromWavelengthCoefficients(table[channel][k][index][j]);

                            for (int i = 0; i < 3; i++) EXPECT_NEAR(actual[i], expected[i], tolerances::STATISTICAL);
                        }
        }

        TEST_F(SolverGridTest, DISABLED_GrayColorsHaveFlatSpectra) {
            for (int k : {constants::UPSAMPLING_RESOLUTION / 3, 2 * constants::UPSAMPLING_RESOLUTION / 3, constants::UPSAMPLING_RESOLUTION - 1}) {
                Vector<float, 3> coefficients = table[0][k][constants::UPSAMPLING_RESOLUTION - 1][constants::UPSAMPLING_RESOLUTION - 1];

                double reference = utils::sigmoid((double(coefficients[0]) * constants::CIE_LAMBDA_MIN + double(coefficients[1])) * constants::CIE_LAMBDA_MIN + double(coefficients[2]));

                for (int lambda = constants::CIE_LAMBDA_MIN; lambda <= constants::CIE_LAMBDA_MAX; lambda += 10) {
                    double s = utils::sigmoid((double(coefficients[0]) * lambda + double(coefficients[1])) * lambda + double(coefficients[2]));

                    EXPECT_NEAR(s, reference, tolerances::STATISTICAL);
                }
            }
        }
    }
}