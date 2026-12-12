#include <cmath>

#include <gtest/gtest.h>

#include "core/constants.h"
#include "shading/fluorophore.h"
#include "shading/image.h"
#include "shading/material.h"
#include "shading/medium.h"
#include "shading/texture.h"
#include "test/test.h"
#include "test/tolerances.h"

namespace lambda {
    namespace {
        class ImageTest : public GeometryTest {};

        TEST_F(ImageTest, DefaultImageIsEmpty) {
            Image<1> image;

            EXPECT_EQ(image.getWidth(), 0);
            EXPECT_EQ(image.getHeight(), 0);
        }

        TEST_F(ImageTest, StoresDimensions) {
            Vector<Float, 1> pixels[6];

            Image<1> image(3, 2, pixels);

            EXPECT_EQ(image.getWidth(), 3);
            EXPECT_EQ(image.getHeight(), 2);
        }

        TEST_F(ImageTest, MinimumMaximumAndAverageSpanAllPixelsAndChannels) {
            ColorSpace space(constants::CHROMATICITIES_SRGB);

            Vector<Float, 3> pixels[4] = {Vector<Float, 3>(1, 2, 3), Vector<Float, 3>(-4, 5, 6), Vector<Float, 3>(7, 8, 9), Vector<Float, 3>(0, 0, 10)};

            Image<3> image(&space, 2, 2, pixels);

            EXPECT_EQ(image.getMin(), 0);
            EXPECT_EQ(image.getMax(), 10);
            EXPECT_NEAR(image.getAverage(), Float(47) / 12, tolerances::STANDARD);
        }

        TEST_F(ImageTest, PixelAverageAveragesItsChannels) {
            ColorSpace space(constants::CHROMATICITIES_SRGB);

            Vector<Float, 3> pixels[2] = {Vector<Float, 3>(1, 2, 3), Vector<Float, 3>(0, 0, 9)};

            Image<3> image(&space, 2, 1, pixels);

            EXPECT_NEAR(image.getAverage(0, 0), 2, tolerances::STANDARD);
            EXPECT_NEAR(image.getAverage(1, 0), 3, tolerances::STANDARD);
        }

        TEST_F(ImageTest, EvaluationReproducesTexelCenters) {
            Vector<Float, 1> pixels[4] = {Vector<Float, 1>(0), Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3)};

            Image<1> image(2, 2, pixels);

            for (int j = 0; j < 2; j++)
                for (int i = 0; i < 2; i++) EXPECT_NEAR(image.evaluate((Float(i) + Float(0.5)) / 2, (Float(j) + Float(0.5)) / 2), Float(j * 2 + i), tolerances::STANDARD);
        }

        TEST_F(ImageTest, EvaluationBlendsNeighboringTexelsBilinearly) {
            Vector<Float, 1> pixels[4] = {Vector<Float, 1>(0), Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3)};

            Image<1> image(2, 2, pixels);

            EXPECT_NEAR(image.evaluate(Float(0.5), Float(0.5)), Float(1.5), tolerances::STANDARD);
            EXPECT_NEAR(image.evaluate(Float(0.5), Float(0.25)), Float(0.5), tolerances::STANDARD);
            EXPECT_NEAR(image.evaluate(Float(0.25), Float(0.5)), 1, tolerances::STANDARD);
        }

        TEST_F(ImageTest, EvaluationWrapsHorizontally) {
            Vector<Float, 1> pixels[4] = {Vector<Float, 1>(0), Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3)};

            Image<1> image(2, 2, pixels);

            EXPECT_NEAR(image.evaluate(Float(1.25), Float(0.25)), image.evaluate(Float(0.25), Float(0.25)), tolerances::STANDARD);
            EXPECT_NEAR(image.evaluate(Float(-0.25), Float(0.25)), image.evaluate(Float(0.75), Float(0.25)), tolerances::STANDARD);
        }

        TEST_F(ImageTest, EvaluationClampsVertically) {
            Vector<Float, 1> pixels[4] = {Vector<Float, 1>(0), Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3)};

            Image<1> image(2, 2, pixels);

            EXPECT_NEAR(image.evaluate(Float(0.25), -5), image.evaluate(Float(0.25), Float(0.25)), tolerances::STANDARD);
            EXPECT_NEAR(image.evaluate(Float(0.25), 5), image.evaluate(Float(0.25), Float(0.75)), tolerances::STANDARD);
        }

        class SurfaceTest : public RandomizedTest {
            protected:
                Intersection intersection;

                void SetUp() override {
                    intersection.transformedNormal = Vector<Float, 3>(0, 1, 0);
                    intersection.transformedTangent = Vector<Float, 3>(1, 0, 0);
                    intersection.geometricNormal = intersection.transformedNormal;
                    intersection.frontFacing = true;
                    intersection.useTransformed = true;
                    intersection.isSurface = true;
                }
        };

        class TextureTest : public SurfaceTest {
            protected:
                ScalarTexturePointer makeImageTexture(int width, int height, Vector<Float, 1> * pixels) { return allocator.make(ImageTexture<1>(allocator.make(Image<1>(width, height, pixels)), 1, 1, 0, 0)); }

                SpectrumTexturePointer makeImageSpectrumTexture(int width, int height, Vector<Float, 1> * pixels) { return allocator.make(ScalarSpectrumTexture(makeImageTexture(width, height, pixels))); }

                template <typename T>
                void expectMatchesDirect(ScalarTexturePointer pointer, const T & texture) {
                    EXPECT_EQ(pointer.getMin(), texture.getMin());
                    EXPECT_EQ(pointer.getMax(), texture.getMax());
                    EXPECT_EQ(pointer.getAverage(), texture.getAverage());
                    EXPECT_EQ(pointer.getWidth(), texture.getWidth());
                    EXPECT_EQ(pointer.getHeight(), texture.getHeight());
                    EXPECT_EQ(pointer.getAverage(1, 0), texture.getAverage(1, 0));
                    EXPECT_EQ(pointer.evaluate(intersection), texture.evaluate(intersection));
                }

                template <typename T>
                void expectMatchesDirect(SpectrumTexturePointer pointer, const T & texture) {
                    EXPECT_EQ(pointer.getMin(), texture.getMin());
                    EXPECT_EQ(pointer.getMax(), texture.getMax());
                    EXPECT_EQ(pointer.getAverage(), texture.getAverage());
                    EXPECT_EQ(pointer.getWidth(), texture.getWidth());
                    EXPECT_EQ(pointer.getHeight(), texture.getHeight());
                    EXPECT_EQ(pointer.getAverage(1, 0), texture.getAverage(1, 0));
                    EXPECT_EQ(pointer.evaluate(intersection, 550), texture.evaluate(intersection, 550));
                }
        };

        TEST_F(TextureTest, ScalarTexturePointerDispatchesToTheWrappedType) {
            Vector<Float, 1> pixels[4] = {Vector<Float, 1>(5), Vector<Float, 1>(6), Vector<Float, 1>(7), Vector<Float, 1>(8)};

            intersection.textureCoordinate = Vector<Float, 2>(Float(0.3), Float(0.7));
            intersection.transformedPoint = Vector<Float, 3>(Float(0.3), Float(1.7), Float(2.2));

            ConstantScalarTexture * constant = allocator.make(ConstantScalarTexture(2));
            ScaleTexture<ScalarTexturePointer> * scale = allocator.make(ScaleTexture<ScalarTexturePointer>(makeScalarTexture(2), makeScalarTexture(3)));
            MixTexture<ScalarTexturePointer> * mix = allocator.make(MixTexture<ScalarTexturePointer>(makeScalarTexture(2), makeScalarTexture(6), makeScalarTexture(Float(0.25))));
            CheckerTexture<ScalarTexturePointer> * checker = allocator.make(CheckerTexture<ScalarTexturePointer>(makeScalarTexture(1), makeScalarTexture(4), 2, 2, 0, 0));
            PerlinScalarTexture * perlin = allocator.make(PerlinScalarTexture(2, Float(0.5), 3));
            WorleyScalarTexture * worley = allocator.make(WorleyScalarTexture(3, Float(0.5), 2));
            ImageTexture<1> * image = allocator.make(ImageTexture<1>(allocator.make(Image<1>(2, 2, pixels)), 1, 1, 0, 0));

            expectMatchesDirect(constant, *constant);
            expectMatchesDirect(scale, *scale);
            expectMatchesDirect(mix, *mix);
            expectMatchesDirect(checker, *checker);
            expectMatchesDirect(perlin, *perlin);
            expectMatchesDirect(worley, *worley);
            expectMatchesDirect(image, *image);
        }

        TEST_F(TextureTest, SpectrumTexturePointerDispatchesToTheWrappedType) {
            ColorSpace space(constants::CHROMATICITIES_SRGB);

            Vector<Float, 3> pixels[2] = {Vector<Float, 3>(Float(0.2), Float(0.3), Float(0.4)), Vector<Float, 3>(Float(0.6), Float(0.7), Float(0.8))};

            intersection.textureCoordinate = Vector<Float, 2>(Float(0.3), Float(0.7));

            ConstantSpectrumTexture * constant = allocator.make(ConstantSpectrumTexture(makeSpectrum(2)));
            ScalarSpectrumTexture * scalar = allocator.make(ScalarSpectrumTexture(makeScalarTexture(5)));
            ScaleTexture<SpectrumTexturePointer> * scale = allocator.make(ScaleTexture<SpectrumTexturePointer>(makeSpectrumTexture(2), makeSpectrumTexture(3)));
            MixTexture<SpectrumTexturePointer> * mix = allocator.make(MixTexture<SpectrumTexturePointer>(makeSpectrumTexture(2), makeSpectrumTexture(6), makeScalarTexture(Float(0.25))));
            CheckerTexture<SpectrumTexturePointer> * checker = allocator.make(CheckerTexture<SpectrumTexturePointer>(makeSpectrumTexture(1), makeSpectrumTexture(4), 2, 2, 0, 0));
            ImageTexture<3> * image = allocator.make(ImageTexture<3>(allocator.make(Image<3>(&space, 2, 1, pixels)), 1, 1, 0, 0));

            expectMatchesDirect(constant, *constant);
            expectMatchesDirect(scalar, *scalar);
            expectMatchesDirect(scale, *scale);
            expectMatchesDirect(mix, *mix);
            expectMatchesDirect(checker, *checker);
            expectMatchesDirect(image, *image);
        }

        TEST_F(TextureTest, ScalarConstant) {
            ConstantScalarTexture texture(Float(0.7));

            EXPECT_EQ(texture.evaluate(intersection), Float(0.7));
            EXPECT_EQ(texture.getMin(), Float(0.7));
            EXPECT_EQ(texture.getMax(), Float(0.7));
            EXPECT_EQ(texture.getAverage(), Float(0.7));
            EXPECT_EQ(texture.getAverage(3, 5), Float(0.7));
            EXPECT_EQ(texture.getWidth(), 1);
            EXPECT_EQ(texture.getHeight(), 1);
        }

        TEST_F(TextureTest, ScalarScaleMultipliesOperands) {
            ScaleTexture<ScalarTexturePointer> texture(makeScalarTexture(2), makeScalarTexture(3));

            EXPECT_NEAR(texture.evaluate(intersection), 6, tolerances::STANDARD);
        }

        TEST_F(TextureTest, ScalarMixInterpolatesByFactor) {
            MixTexture<ScalarTexturePointer> texture(makeScalarTexture(2), makeScalarTexture(6), makeScalarTexture(Float(0.25)));

            EXPECT_NEAR(texture.evaluate(intersection), 3, tolerances::STANDARD);
        }

        TEST_F(TextureTest, ScalarCheckerAlternatesByCell) {
            CheckerTexture<ScalarTexturePointer> texture(makeScalarTexture(1), makeScalarTexture(2), 2, 2, 0, 0);

            Float coordinates[4][2] = {{Float(0.1), Float(0.1)}, {Float(0.6), Float(0.1)}, {Float(0.6), Float(0.6)}, {Float(-0.1), Float(0.1)} };
            Float expected[4] = {1, 2, 1, 2};

            for (int i = 0; i < 4; i++) {
                intersection.textureCoordinate = Vector<Float, 2>(coordinates[i][0], coordinates[i][1]);

                EXPECT_EQ(texture.evaluate(intersection), expected[i]);
            }
        }

        TEST_F(TextureTest, ScalarCheckerAppliesOffset) {
            CheckerTexture<ScalarTexturePointer> texture(makeScalarTexture(1), makeScalarTexture(2), 1, 1, Float(0.5), 0);

            intersection.textureCoordinate = Vector<Float, 2>(Float(0.25), Float(0.25));

            EXPECT_EQ(texture.evaluate(intersection), 1);

            intersection.textureCoordinate = Vector<Float, 2>(Float(0.75), Float(0.25));

            EXPECT_EQ(texture.evaluate(intersection), 2);
        }

        TEST_F(TextureTest, ScalarCheckerStatistics) {
            CheckerTexture<ScalarTexturePointer> texture(makeScalarTexture(4), makeScalarTexture(2), 1, 1, 0, 0);

            EXPECT_EQ(texture.getMin(), 2);
            EXPECT_EQ(texture.getMax(), 4);
            EXPECT_EQ(texture.getAverage(), 3);
            EXPECT_EQ(texture.getWidth(), 0);
            EXPECT_EQ(texture.getHeight(), 0);
        }

        TEST_F(TextureTest, ScalarPerlinSingleOctaveMatchesNoise) {
            PerlinScalarTexture texture(2, Float(0.5), 1);

            intersection.transformedPoint = Vector<Float, 3>(Float(0.3), Float(0.6), Float(0.9));

            EXPECT_EQ(texture.evaluate(intersection), utils::perlin(2 * intersection.transformedPoint));
        }

        TEST_F(TextureTest, ScalarPerlinNormalizesOctaves) {
            PerlinScalarTexture texture(1, Float(0.5), 4);

            EXPECT_EQ(texture.getMin(), 0);
            EXPECT_EQ(texture.getMax(), 1);
            EXPECT_EQ(texture.getAverage(), Float(0.5));

            for (Float x = 0; x < 3; x += Float(0.37)) {
                intersection.transformedPoint = Vector<Float, 3>(x, Float(0.4), Float(0.2));

                EXPECT_GE(texture.evaluate(intersection), 0);
                EXPECT_LE(texture.evaluate(intersection), 1);
            }
        }

        TEST_F(TextureTest, ScalarPerlinHonorsPointSelection) {
            PerlinScalarTexture texture(1, Float(0.5), 1);

            intersection.point = Vector<Float, 3>(Float(0.3), Float(0.6), Float(0.9));
            intersection.transformedPoint = Vector<Float, 3>(Float(1.7), Float(2.2), Float(0.4));

            intersection.useTransformed = true;

            EXPECT_EQ(texture.evaluate(intersection), utils::perlin(intersection.transformedPoint));

            intersection.useTransformed = false;

            EXPECT_EQ(texture.evaluate(intersection), utils::perlin(intersection.point));
        }

        TEST_F(TextureTest, ScalarWorleySingleOctaveMatchesNoise) {
            WorleyScalarTexture texture(3, Float(0.5), 1);

            intersection.transformedPoint = Vector<Float, 3>(Float(0.3), Float(0.6), Float(0.9));

            EXPECT_EQ(texture.evaluate(intersection), utils::worley(3 * intersection.transformedPoint));
        }

        TEST_F(TextureTest, ScalarWorleyHonorsPointSelection) {
            WorleyScalarTexture texture(1, Float(0.5), 1);

            intersection.point = Vector<Float, 3>(Float(0.3), Float(0.6), Float(0.9));
            intersection.transformedPoint = Vector<Float, 3>(Float(1.7), Float(2.2), Float(0.4));

            intersection.useTransformed = false;

            EXPECT_EQ(texture.evaluate(intersection), utils::worley(intersection.point));
        }

        TEST_F(TextureTest, ScalarImageStatistics) {
            Vector<Float, 1> pixels[4] = {Vector<Float, 1>(), Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3)};

            ImageTexture<1> texture(allocator.make(Image<1>(2, 2, pixels)), 1, 1, 0, 0);

            EXPECT_EQ(texture.getMin(), 0);
            EXPECT_EQ(texture.getMax(), 3);
            EXPECT_EQ(texture.getAverage(), Float(1.5));
            EXPECT_EQ(texture.getWidth(), 2);
            EXPECT_EQ(texture.getHeight(), 2);
        }

        TEST_F(TextureTest, ScalarImageReproducesTexelCenters) {
            Vector<Float, 1> pixels[4] = {Vector<Float, 1>(), Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3)};

            ImageTexture<1> texture(allocator.make(Image<1>(2, 2, pixels)), 1, 1, 0, 0);

            for (int y = 0; y < 2; y++)
                for (int x = 0; x < 2; x++) {
                    intersection.textureCoordinate = Vector<Float, 2>((Float(x) + Float(0.5)) / 2, (Float(y) + Float(0.5)) / 2);

                    EXPECT_NEAR(texture.evaluate(intersection), pixels[y * 2 + x][0], tolerances::STANDARD);
                }
        }

        TEST_F(TextureTest, ScalarImageTransformsCoordinates) {
            Vector<Float, 1> pixels[4] = {Vector<Float, 1>(), Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3)};

            ImageTexture<1> texture(allocator.make(Image<1>(2, 2, pixels)), 2, 1, 0, 0);

            intersection.textureCoordinate = Vector<Float, 2>(Float(0.125), Float(0.25));

            EXPECT_NEAR(texture.evaluate(intersection), 0, tolerances::STANDARD);

            EXPECT_EQ(texture.getWidth(), 0);
            EXPECT_EQ(texture.getHeight(), 0);
            EXPECT_EQ(texture.getAverage(1, 1), Float(1.5));
        }

        TEST_F(TextureTest, ScalarImageTexelAverageWraps) {
            Vector<Float, 1> pixels[4] = {Vector<Float, 1>(), Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3)};

            ImageTexture<1> texture(allocator.make(Image<1>(2, 2, pixels)), 1, 1, 0, 0);

            EXPECT_EQ(texture.getAverage(1, 0), 1);
            EXPECT_EQ(texture.getAverage(-1, 0), 1);
            EXPECT_EQ(texture.getAverage(2, 1), 2);
            EXPECT_EQ(texture.getAverage(0, -1), 2);
        }

        TEST_F(TextureTest, ScalarScaleResolvesDimensionsToLargerCompatibleSize) {
            Vector<Float, 1> a[4] = {Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3), Vector<Float, 1>(4)};
            Vector<Float, 1> b[2] = {Vector<Float, 1>(10), Vector<Float, 1>(20)};

            ScaleTexture<ScalarTexturePointer> product(makeImageTexture(4, 1, a), makeImageTexture(2, 1, b));

            EXPECT_EQ(product.getWidth(), 4);
            EXPECT_EQ(product.getHeight(), 1);

            EXPECT_EQ(product.getAverage(0, 0), 10);
            EXPECT_EQ(product.getAverage(1, 0), 20);
            EXPECT_EQ(product.getAverage(2, 0), 60);
            EXPECT_EQ(product.getAverage(3, 0), 80);
        }

        TEST_F(TextureTest, ScalarScaleDropsIncompatibleDimensions) {
            Vector<Float, 1> wide[3] = {Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3)};
            Vector<Float, 1> narrow[2] = {Vector<Float, 1>(10), Vector<Float, 1>(20)};

            ScaleTexture<ScalarTexturePointer> horizontal(makeImageTexture(3, 1, wide), makeImageTexture(2, 1, narrow));
            ScaleTexture<ScalarTexturePointer> vertical(makeImageTexture(1, 3, wide), makeImageTexture(1, 2, narrow));

            EXPECT_EQ(horizontal.getWidth(), 0);
            EXPECT_EQ(vertical.getHeight(), 0);

            EXPECT_EQ(horizontal.getAverage(1, 0), 40);
            EXPECT_EQ(horizontal.getAverage(2, 0), 30);
        }

        TEST_F(TextureTest, ScalarMixResolvesDimensionsAndInterpolatesTexels) {
            Vector<Float, 1> a[4] = {Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3), Vector<Float, 1>(4)};
            Vector<Float, 1> b[2] = {Vector<Float, 1>(10), Vector<Float, 1>(20)};

            MixTexture<ScalarTexturePointer> mixed(makeImageTexture(4, 1, a), makeImageTexture(2, 1, b), makeScalarTexture(Float(0.25)));

            EXPECT_EQ(mixed.getWidth(), 4);

            EXPECT_NEAR(mixed.getAverage(0, 0), Float(0.75) * 1 + Float(0.25) * 10, tolerances::STANDARD);
            EXPECT_NEAR(mixed.getAverage(3, 0), Float(0.75) * 4 + Float(0.25) * 20, tolerances::STANDARD);
        }

        TEST_F(TextureTest, ScalarMixDropsIncompatibleDimensions) {
            Vector<Float, 1> wide[3] = {Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3)};
            Vector<Float, 1> narrow[2] = {Vector<Float, 1>(10), Vector<Float, 1>(20)};

            ScalarTexturePointer factor = makeScalarTexture(Float(0.5));

            EXPECT_EQ(MixTexture<ScalarTexturePointer>(makeImageTexture(3, 1, wide), makeImageTexture(2, 1, narrow), factor).getWidth(), 0);
            EXPECT_EQ(MixTexture<ScalarTexturePointer>(makeImageTexture(1, 3, wide), makeImageTexture(1, 2, narrow), factor).getHeight(), 0);
        }

        TEST_F(TextureTest, ScalarProceduralTexturesHaveTexelIndependentAverage) {
            CheckerTexture<ScalarTexturePointer> checker(makeScalarTexture(1), makeScalarTexture(3), 2, 2, 0, 0);

            PerlinScalarTexture perlin(2, Float(0.5), 3);
            WorleyScalarTexture worley(2, Float(0.5), 3);

            EXPECT_EQ(checker.getAverage(5, 7), checker.getAverage());
            EXPECT_EQ(perlin.getAverage(5, 7), perlin.getAverage());
            EXPECT_EQ(worley.getAverage(5, 7), worley.getAverage());
        }

        TEST_F(TextureTest, SpectrumScaleResolvesDimensionsToLargerCompatibleSize) {
            Vector<Float, 1> a[4] = {Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3), Vector<Float, 1>(4)};
            Vector<Float, 1> b[2] = {Vector<Float, 1>(10), Vector<Float, 1>(20)};

            ScaleTexture<SpectrumTexturePointer> product(makeImageSpectrumTexture(4, 1, a), makeImageSpectrumTexture(2, 1, b));

            EXPECT_EQ(product.getWidth(), 4);
            EXPECT_EQ(product.getHeight(), 1);

            EXPECT_EQ(product.getAverage(0, 0), 10);
            EXPECT_EQ(product.getAverage(3, 0), 80);
        }

        TEST_F(TextureTest, SpectrumScaleDropsIncompatibleDimensions) {
            Vector<Float, 1> wide[3] = {Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3)};
            Vector<Float, 1> narrow[2] = {Vector<Float, 1>(10), Vector<Float, 1>(20)};

            EXPECT_EQ(ScaleTexture<SpectrumTexturePointer>(makeImageSpectrumTexture(3, 1, wide), makeImageSpectrumTexture(2, 1, narrow)).getWidth(), 0);
            EXPECT_EQ(ScaleTexture<SpectrumTexturePointer>(makeImageSpectrumTexture(1, 3, wide), makeImageSpectrumTexture(1, 2, narrow)).getHeight(), 0);
        }

        TEST_F(TextureTest, SpectrumMixResolvesDimensionsAndInterpolatesTexels) {
            Vector<Float, 1> a[4] = {Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3), Vector<Float, 1>(4)};
            Vector<Float, 1> b[2] = {Vector<Float, 1>(10), Vector<Float, 1>(20)};

            MixTexture<SpectrumTexturePointer> mixed(makeImageSpectrumTexture(4, 1, a), makeImageSpectrumTexture(2, 1, b), makeScalarTexture(Float(0.25)));

            EXPECT_EQ(mixed.getWidth(), 4);

            EXPECT_NEAR(mixed.getAverage(0, 0), Float(0.75) * 1 + Float(0.25) * 10, tolerances::STANDARD);
            EXPECT_NEAR(mixed.getAverage(3, 0), Float(0.75) * 4 + Float(0.25) * 20, tolerances::STANDARD);
        }

        TEST_F(TextureTest, SpectrumMixDropsIncompatibleDimensions) {
            Vector<Float, 1> wide[3] = {Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3)};
            Vector<Float, 1> narrow[2] = {Vector<Float, 1>(10), Vector<Float, 1>(20)};

            ScalarTexturePointer factor = makeScalarTexture(Float(0.5));

            EXPECT_EQ(MixTexture<SpectrumTexturePointer>(makeImageSpectrumTexture(3, 1, wide), makeImageSpectrumTexture(2, 1, narrow), factor).getWidth(), 0);
            EXPECT_EQ(MixTexture<SpectrumTexturePointer>(makeImageSpectrumTexture(1, 3, wide), makeImageSpectrumTexture(1, 2, narrow), factor).getHeight(), 0);
        }

        TEST_F(TextureTest, SpectrumConstantEvaluatesSpectrum) {
            Float lambdas[2] = {400, 600};
            Float values[2] = {1, 3};

            ConstantSpectrumTexture texture(allocator.make(LinearSpectrum<Float>(2, lambdas, values)));

            EXPECT_NEAR(texture.evaluate(intersection, 500), 2, tolerances::STANDARD);
            EXPECT_EQ(texture.evaluate(intersection, 700), 0);
            EXPECT_EQ(texture.getMin(), 0);
            EXPECT_EQ(texture.getMax(), 3);
            EXPECT_NEAR(texture.getAverage(), 2, tolerances::STANDARD);
            EXPECT_EQ(texture.getWidth(), 1);
            EXPECT_EQ(texture.getHeight(), 1);
        }

        TEST_F(TextureTest, SpectrumConstantExtremaIncludeZero) {
            ConstantSpectrumTexture positive(makeSpectrum(2));
            ConstantSpectrumTexture negative(makeSpectrum(-2));

            EXPECT_EQ(positive.getMin(), 0);
            EXPECT_EQ(positive.getMax(), 2);
            EXPECT_EQ(negative.getMin(), -2);
            EXPECT_EQ(negative.getMax(), 0);
        }

        TEST_F(TextureTest, SpectrumScalarIgnoresWavelength) {
            ScalarSpectrumTexture texture(makeScalarTexture(Float(0.4)));

            EXPECT_EQ(texture.evaluate(intersection, 400), Float(0.4));
            EXPECT_EQ(texture.evaluate(intersection, 700), Float(0.4));
            EXPECT_EQ(texture.getAverage(), Float(0.4));
        }

        TEST_F(TextureTest, SpectrumScaleMultipliesOperands) {
            ScaleTexture<SpectrumTexturePointer> texture(makeSpectrumTexture(2), makeSpectrumTexture(Float(1.5)));

            EXPECT_NEAR(texture.evaluate(intersection, 550), 3, tolerances::STANDARD);
        }

        TEST_F(TextureTest, SpectrumMixInterpolatesByFactor) {
            MixTexture<SpectrumTexturePointer> texture(makeSpectrumTexture(2), makeSpectrumTexture(6), makeScalarTexture(Float(0.75)));

            EXPECT_NEAR(texture.evaluate(intersection, 550), 5, tolerances::STANDARD);
        }

        TEST_F(TextureTest, SpectrumCheckerAlternatesByCell) {
            CheckerTexture<SpectrumTexturePointer> texture(makeSpectrumTexture(1), makeSpectrumTexture(2), 2, 2, 0, 0);

            intersection.textureCoordinate = Vector<Float, 2>(Float(0.1), Float(0.1));

            EXPECT_EQ(texture.evaluate(intersection, 550), 1);

            intersection.textureCoordinate = Vector<Float, 2>(Float(0.6), Float(0.1));

            EXPECT_EQ(texture.evaluate(intersection, 550), 2);

            intersection.textureCoordinate = Vector<Float, 2>(Float(-0.1), Float(0.1));

            EXPECT_EQ(texture.evaluate(intersection, 550), 2);
        }

        TEST_F(TextureTest, SpectrumImageWithoutUpsamplingIsHalfScale) {
            ColorSpace space(constants::CHROMATICITIES_SRGB);

            Vector<Float, 3> pixels[1] = {Vector<Float, 3>(Float(0.4), Float(0.4), Float(0.4))};

            ImageTexture<3> texture(allocator.make(Image<3>(&space, 1, 1, pixels)), 1, 1, 0, 0);

            EXPECT_NEAR(texture.evaluate(intersection, 550), Float(0.5), tolerances::STANDARD);
        }

        TEST_F(TextureTest, SpectrumImagePreservesHighDynamicRange) {
            ColorSpace space(constants::CHROMATICITIES_SRGB);

            Vector<Float, 3> pixels[1] = {Vector<Float, 3>(4, 2, 1)};

            ImageTexture<3> texture(allocator.make(Image<3>(&space, 1, 1, pixels)), 1, 1, 0, 0);

            EXPECT_NEAR(texture.evaluate(intersection, 550), 2, tolerances::STANDARD);
        }

        TEST_F(TextureTest, SpectrumImageStatistics) {
            ColorSpace space(constants::CHROMATICITIES_SRGB);

            Vector<Float, 3> pixels[2] = {Vector<Float, 3>(0, 1, 2), Vector<Float, 3>(3, 4, -1)};

            ImageTexture<3> texture(allocator.make(Image<3>(&space, 2, 1, pixels)), 1, 1, 0, 0);

            EXPECT_EQ(texture.getMin(), 0);
            EXPECT_EQ(texture.getMax(), 4);
            EXPECT_NEAR(texture.getAverage(), Float(9) / 6, tolerances::STANDARD);
            EXPECT_EQ(texture.getWidth(), 2);
            EXPECT_EQ(texture.getHeight(), 1);
            EXPECT_NEAR(texture.getAverage(0, 0), 1, tolerances::STANDARD);
            EXPECT_NEAR(texture.getAverage(1, 0), Float(2) , tolerances::STANDARD);
        }

        class FluorophoreTest : public RandomizedTest {
            protected:
                Fluorophore fluorophore;

                void SetUp() override { fluorophore = Fluorophore(1, 1, allocator.make(Float(400)), allocator.make(Float(500)), allocator.make(Float(400)), allocator.make(Float(400)), allocator.make(Float(0)), allocator.make(Float(1))); }
        };

        TEST_F(FluorophoreTest, DefaultIsInert) {
            Fluorophore inert;

            EXPECT_EQ(inert.inShift(500), 0);
            EXPECT_EQ(inert.outShift(400), 0);
            EXPECT_EQ(inert.getMaxOutShift(), 0);
            EXPECT_EQ(inert.evaluate(400, 500, Float(0.3)), 0);

            Float probabilityDensity = 0;

            EXPECT_EQ(inert.sample(500, Float(0.3), probabilityDensity, state), 500);
            EXPECT_EQ(probabilityDensity, 1);
        }

        TEST_F(FluorophoreTest, MaxOutShiftBoundsNumericMaximum) {
            Float numericMax = 0;

            for (Float lambda = 300; lambda <= 500; lambda += Float(0.1)) numericMax = std::fmax(numericMax, fluorophore.outShift(lambda));

            Float maxOutShift = fluorophore.getMaxOutShift();

            EXPECT_LE(numericMax, maxOutShift);
            EXPECT_LE(maxOutShift, numericMax * Float(1.01));
        }

        TEST_F(FluorophoreTest, MaxOutShiftBoundsMultipleComponents) {
            Float lambdasExcitation[2] = {400, 450};
            Float lambdasEmission[2] = {500, 550};
            Float variancesExcitation[2] = {400, 200};
            Float variancesEmission[2] = {400, 300};
            Float covariances[2] = {0, 0};
            Float weights[2] = {Float(0.6), Float(0.4)};

            Fluorophore mixture(1, 2, lambdasExcitation, lambdasEmission, variancesExcitation, variancesEmission, covariances, weights);

            Float numericMax = 0;

            for (Float lambda = 300; lambda <= 550; lambda += Float(0.1)) numericMax = std::fmax(numericMax, mixture.outShift(lambda));

            EXPECT_LE(numericMax, mixture.getMaxOutShift());
            EXPECT_LE(mixture.getMaxOutShift(), numericMax * Float(1.01));
        }

        TEST_F(FluorophoreTest, InShiftAndOutShiftConserveEnergy) {
            Float inSum = 0;
            Float outSum = 0;

            for (Float lambda = 200; lambda <= 800; lambda += Float(0.5)) {
                inSum += fluorophore.inShift(lambda);
                outSum += fluorophore.outShift(lambda);
            }

            EXPECT_NEAR(inSum, outSum, tolerances::STANDARD);
        }

        TEST_F(FluorophoreTest, ReflectancePlusOutShiftStaysBelowOne) {
            Float reflectance = Float(0.3);

            for (Float lambda = 200; lambda <= 800; lambda += 10) EXPECT_LE(reflectance + fluorophore.outShift(lambda), 1);

            EXPECT_LE(reflectance + fluorophore.getMaxOutShift(), 1);
        }

        TEST_F(FluorophoreTest, ScaleMultipliesShifts) {
            Fluorophore doubled(2, 1, allocator.make(Float(400)), allocator.make(Float(500)), allocator.make(Float(400)), allocator.make(Float(400)), allocator.make(Float(0)), allocator.make(Float(1)));

            for (Float lambda = 300; lambda <= 600; lambda += 25) {
                EXPECT_NEAR(doubled.inShift(lambda), 2 * fluorophore.inShift(lambda), tolerances::STANDARD);
                EXPECT_NEAR(doubled.outShift(lambda), 2 * fluorophore.outShift(lambda), tolerances::STANDARD);
            }

            EXPECT_NEAR(doubled.getMaxOutShift(), 2 * fluorophore.getMaxOutShift(), tolerances::STANDARD);
        }

        TEST_F(FluorophoreTest, SplitWeightsMatchSingleComponent) {
            Float lambdasExcitation[2] = {400, 400};
            Float lambdasEmission[2] = {500, 500};
            Float variances[2] = {400, 400};
            Float covariances[2] = {0, 0};
            Float weights[2] = {Float(0.5), Float(0.5)};

            Fluorophore split(1, 2, lambdasExcitation, lambdasEmission, variances, variances, covariances, weights);

            for (Float lambda = 300; lambda <= 600; lambda += 25) {
                EXPECT_NEAR(split.inShift(lambda), fluorophore.inShift(lambda), tolerances::STANDARD);
                EXPECT_NEAR(split.outShift(lambda), fluorophore.outShift(lambda), tolerances::STANDARD);
                EXPECT_NEAR(split.evaluate(lambda, lambda + 50, Float(0.3)), fluorophore.evaluate(lambda, lambda + 50, Float(0.3)), tolerances::STANDARD);
            }
        }

        TEST_F(FluorophoreTest, EvaluateMatchesAnalyticJointDensity) {
            Float lambdaExcitation = 410;
            Float lambdaEmission = 510;
            Float reflectance = Float(0.3);

            Float expected = std::exp(Float(-0.5) * 100 / 400) / std::sqrt(2 * constants::PI * 400) * std::exp(Float(-0.5) * 100 / 400) / std::sqrt(2 * constants::PI * 400);

            EXPECT_NEAR(fluorophore.evaluate(lambdaExcitation, lambdaEmission, reflectance), expected, tolerances::FINE);
        }

        TEST_F(FluorophoreTest, EvaluateMatchesCorrelatedJointDensity) {
            Float covariance = 100;

            Fluorophore correlated(1, 1, allocator.make(Float(400)), allocator.make(Float(500)), allocator.make(Float(400)), allocator.make(Float(400)), allocator.make(covariance), allocator.make(Float(1)));

            Float dx = 10;
            Float de = 10;

            Float determinant = 400 * 400 - covariance * covariance;
            Float quadratic = (dx * dx * 400 - 2 * dx * de * covariance + de * de * 400) / determinant;

            Float expected = std::exp(Float(-0.5) * quadratic) / (2 * constants::PI * std::sqrt(determinant));

            EXPECT_NEAR(correlated.evaluate(410, 510, Float(0.3)), expected, tolerances::FINE);
        }

        TEST_F(FluorophoreTest, EvaluateAtEqualWavelengthsIsReflectance) {
            EXPECT_EQ(fluorophore.evaluate(500, 500, Float(0.3)), Float(0.3));
        }

        TEST_F(FluorophoreTest, EvaluateRejectsBlueShiftedAndNonPositiveExcitation) {
            EXPECT_EQ(fluorophore.evaluate(520, 500, Float(0.3)), 0);
            EXPECT_EQ(fluorophore.evaluate(0, 500, Float(0.3)), 0);
            EXPECT_EQ(fluorophore.evaluate(-10, 500, Float(0.3)), 0);
        }

        TEST_F(FluorophoreTest, SampleMatchesEvaluatedDensity) {
            Float lambdaEmission = 500;
            Float reflectance = Float(0.3);

            Float expected = reflectance + fluorophore.inShift(lambdaEmission);

            for (int i = 0; i < 1000; i++) {
                Float probabilityDensity, lambdaExcitation = fluorophore.sample(lambdaEmission, reflectance, probabilityDensity, state);

                if (probabilityDensity > 0) {
                    Float evaluatedDensity = fluorophore.evaluate(lambdaExcitation, lambdaEmission, reflectance);

                    EXPECT_NEAR(evaluatedDensity / probabilityDensity, expected, tolerances::STANDARD);
                }
            }
        }

        TEST_F(FluorophoreTest, SampleNeverBlueShifts) {
            for (int i = 0; i < 1000; i++) {
                Float probabilityDensity, lambdaExcitation = fluorophore.sample(500, Float(0.01), probabilityDensity, state);

                if (probabilityDensity > 0) {
                    EXPECT_GT(lambdaExcitation, 0);
                    EXPECT_LE(lambdaExcitation, 500);
                }
            }
        }

        TEST_F(FluorophoreTest, SampleKeepsWavelengthWithReflectanceProbability) {
            Float reflectance = Float(0.01);
            Float lambdaEmission = 500;

            Float expected = reflectance / (reflectance + fluorophore.inShift(lambdaEmission));

            int unshifted = 0;

            for (int i = 0; i < 5000; i++) {
                Float probabilityDensity;

                if (fluorophore.sample(lambdaEmission, reflectance, probabilityDensity, state) == lambdaEmission) unshifted++;
            }

            EXPECT_NEAR(Float(unshifted) / 5000, expected, 5 * std::sqrt(expected * (1 - expected) / 5000));
        }

        TEST_F(FluorophoreTest, SampleGivesUpWhenRedShiftedExcitationIsNegligible) {
            Fluorophore distant(1, 1, allocator.make(Float(700)), allocator.make(Float(500)), allocator.make(Float(400)), allocator.make(Float(400)), allocator.make(Float(0)), allocator.make(Float(1)));

            for (int i = 0; i < 100; i++) {
                Float probabilityDensity = 1;

                Float lambdaExcitation = distant.sample(500, 0, probabilityDensity, state);

                EXPECT_EQ(lambdaExcitation, 500);
                EXPECT_EQ(probabilityDensity, 0);
            }
        }

        class FresnelTest : public RandomizedTest {
            protected:
                Intersection intersection;

                CoatedMaterial makeCoating(Float n, Float thickness) { return CoatedMaterial(1, allocator.make(makeComplexSpectrum(Complex(n))), allocator.make(makeScalarTexture(thickness)), nullptr); }
        };

        TEST_F(FresnelTest, AirToGlassAtNormalIncidenceReflectsFourPercent) {
            Float n = Float(1.5);

            Float reflectance = 0;
            Float transmittance = 0;

            FresnelMaterial interface;

            interface.fresnel(intersection, Complex(1), Complex(n), 1, 550, reflectance, transmittance);

            EXPECT_NEAR(reflectance, (n - 1) * (n - 1) / ((n + 1) * (n + 1)), tolerances::STANDARD);
            EXPECT_NEAR(reflectance + transmittance, 1, tolerances::STANDARD);
        }

        TEST_F(FresnelTest, NormalIncidenceOnConductor) {
            Float reflectance = 0;
            Float transmittance = 0;

            FresnelMaterial interface;

            interface.fresnel(intersection, Complex(1), Complex(Float(0.2), 3), 1, 550, reflectance, transmittance);

            EXPECT_NEAR(reflectance, (Float(0.8) * Float(0.8) + 9) / (Float(1.2) * Float(1.2) + 9), tolerances::STANDARD);
            EXPECT_NEAR(transmittance, 0, tolerances::STANDARD);
        }

        TEST_F(FresnelTest, GlassToAirBeyondCriticalAngleReflectsTotally) {
            Float n = Float(1.5);
            Float cosThetaI = std::cos(std::asin(1 / n) + Float(0.1));

            Float reflectance = 0;
            Float transmittance = 0;

            FresnelMaterial interface;

            interface.fresnel(intersection, Complex(n), Complex(1), cosThetaI, 550, reflectance, transmittance);

            EXPECT_NEAR(reflectance, 1, tolerances::STANDARD);
            EXPECT_NEAR(transmittance, 0, tolerances::STANDARD);
        }

        TEST_F(FresnelTest, AirToGlassAtBrewsterAngleReflectsOnlySPolarization) {
            Float n = Float(1.5);
            Float thetaI = std::atan(n);
            Float thetaT = constants::PI / 2 - thetaI;
            Float amplitudeS = std::sin(thetaI - thetaT) / std::sin(thetaI + thetaT);

            Float reflectance = 0;
            Float transmittance = 0;

            FresnelMaterial interface;

            interface.fresnel(intersection, Complex(1), Complex(n), std::cos(thetaI), 550, reflectance, transmittance);

            EXPECT_NEAR(reflectance, Float(0.5) * amplitudeS * amplitudeS, tolerances::STANDARD);
        }

        TEST_F(FresnelTest, DielectricConservesEnergy) {
            FresnelMaterial interface;

            for (Float cosThetaI = Float(0.05); cosThetaI <= 1; cosThetaI += Float(0.05)) {
                Float reflectance = 0;
                Float transmittance = 0;

                interface.fresnel(intersection, Complex(1), Complex(Float(1.5)), cosThetaI, 550, reflectance, transmittance);

                EXPECT_NEAR(reflectance + transmittance, 1, tolerances::ACCUMULATED);

                interface.fresnel(intersection, Complex(Float(1.5)), Complex(1), cosThetaI, 550, reflectance, transmittance);

                EXPECT_NEAR(reflectance + transmittance, 1, tolerances::ACCUMULATED);
            }
        }

        TEST_F(FresnelTest, ReflectanceGrowsTowardGrazingIncidence) {
            FresnelMaterial interface;

            Float previous = 0;

            for (Float cosThetaI = 1; cosThetaI > Float(0.02); cosThetaI -= Float(0.02)) {
                Float reflectance = 0;
                Float transmittance = 0;

                interface.fresnel(intersection, Complex(1), Complex(Float(1.5)), cosThetaI, 550, reflectance, transmittance);

                EXPECT_GE(reflectance, previous);

                previous = reflectance;
            }

            EXPECT_GT(previous, Float(0.5));
        }

        TEST_F(FresnelTest, ReflectanceIsSymmetricAcrossInterface) {
            Float cosThetaI = std::cos(constants::PI / 4);
            Float cosThetaT = std::sqrt(1 - (1 - cosThetaI * cosThetaI) / (Float(1.5) * Float(1.5)));

            Float entering = 0;
            Float leaving = 0;
            Float transmittance = 0;

            FresnelMaterial interface;

            interface.fresnel(intersection, Complex(1), Complex(Float(1.5)), cosThetaI, 550, entering, transmittance);
            interface.fresnel(intersection, Complex(Float(1.5)), Complex(1), cosThetaT, 550, leaving, transmittance);

            EXPECT_NEAR(entering, leaving, tolerances::STANDARD);
        }

        TEST_F(FresnelTest, QuarterWaveCoatingCancelsReflectionAtNormalIncidence) {
            Float n = std::sqrt(Float(1.5));
            Float lambda = 550;

            CoatedMaterial coating = makeCoating(n, lambda / (4 * n));

            Float reflectance = 0;
            Float transmittance = 0;

            coating.fresnel(intersection, Complex(1), Complex(Float(1.5)), 1, lambda, reflectance, transmittance);

            EXPECT_NEAR(reflectance, 0, tolerances::STANDARD);
            EXPECT_NEAR(transmittance, 1, tolerances::STANDARD);
        }

        TEST_F(FresnelTest, ThinFilmMatchesAiryFormula) {
            Float n0 = 1;
            Float n1 = Float(1.38);
            Float n2 = Float(1.5);
            Float lambda = 550;

            for (Float thickness = 20; thickness <= 300; thickness += 40) {
                CoatedMaterial coating = makeCoating(n1, thickness);

                Float reflectance = 0;
                Float transmittance = 0;

                coating.fresnel(intersection, Complex(n0), Complex(n2), 1, lambda, reflectance, transmittance);

                Complex r01((n0 - n1) / (n0 + n1));
                Complex r12((n1 - n2) / (n1 + n2));
                Complex phase = exp(Complex(0, 4 * constants::PI * n1 * thickness / lambda));

                Float expected = abs((r01 + r12 * phase) / (Complex(1) + r01 * r12 * phase));

                EXPECT_NEAR(reflectance, expected * expected, tolerances::ACCUMULATED);
                EXPECT_NEAR(reflectance + transmittance, 1, tolerances::ACCUMULATED);
            }
        }

        TEST_F(FresnelTest, ThinFilmRepeatsWithHalfWavelengthThickness) {
            Float n = Float(1.38);
            Float lambda = 550;

            CoatedMaterial thin = makeCoating(n, 100);
            CoatedMaterial thick = makeCoating(n, 100 + lambda / (2 * n));

            Float thinReflectance = 0;
            Float thickReflectance = 0;
            Float transmittance = 0;

            thin.fresnel(intersection, Complex(1), Complex(Float(1.5)), 1, lambda, thinReflectance, transmittance);
            thick.fresnel(intersection, Complex(1), Complex(Float(1.5)), 1, lambda, thickReflectance, transmittance);

            EXPECT_NEAR(thinReflectance, thickReflectance, tolerances::ACCUMULATED);
        }

        TEST_F(FresnelTest, CoatingOverAbsorptiveSubstrateTransmitsNothing) {
            CoatedMaterial coating = makeCoating(Float(1.38), 100);

            Float reflectance = 0;
            Float transmittance = 1;

            coating.fresnel(intersection, Complex(1), Complex(Float(0.2), 3), 1, 550, reflectance, transmittance);

            EXPECT_EQ(transmittance, 0);
            EXPECT_GT(reflectance, 0);
            EXPECT_LE(reflectance, 1);
        }

        TEST_F(FresnelTest, VanishingThinFilmMatchesBareInterface) {
            CoatedMaterial coating = makeCoating(Float(1.38), Float(1e-3));
            FresnelMaterial interface;

            Float coated = 0;
            Float bare = 0;
            Float transmittance = 0;

            coating.fresnel(intersection, Complex(1), Complex(Float(1.5)), 1, 550, coated, transmittance);
            interface.fresnel(intersection, Complex(1), Complex(Float(1.5)), 1, 550, bare, transmittance);

            EXPECT_NEAR(coated, bare, tolerances::ACCUMULATED);
        }

        class MaterialTest : public SurfaceTest {
            protected:
                Ray rIn;

                void SetUp() override {
                    SurfaceTest::SetUp();

                    rIn = Ray(Vector<Float, 3>(0, 1, 1), normalize(Vector<Float, 3>(0, -1, -1)), SampledSpectrum<Float>(550), nullptr);
                }

                Fluorophore makeFluorophore(Float lambdaExcitation, Float lambdaEmission, Float fullWidthHalfMaximum, Float strength = Float(0.6)) {
                    Float variance = fullWidthHalfMaximum * fullWidthHalfMaximum / (8 * std::log(Float(2)));
                    Float shiftProbability = Float(0.5) * std::erfc((lambdaExcitation - lambdaEmission) / std::sqrt(4 * variance));

                    return Fluorophore(strength * std::sqrt(2 * constants::PI * variance) / shiftProbability, 1, allocator.make(lambdaExcitation), allocator.make(lambdaEmission), allocator.make(variance), allocator.make(variance), allocator.make(Float(0)), allocator.make(Float(1)));
                }

                DiffuseMaterial makeDiffuse(Float reflectance, Fluorophore * fluorophore = nullptr) { return DiffuseMaterial(makeSpectrumTexture(reflectance), fluorophore); }

                FresnelMaterial makeFresnel(const Complex & n0, const Complex & n1, Float alpha) { return FresnelMaterial(makeComplexSpectrum(n0), makeComplexSpectrum(n1), makeScalarTexture(alpha), makeScalarTexture(alpha)); }

                template <typename T>
                SampledSpectrum<Float> expectMatchesDirect(MaterialPointer pointer, const T & material, const Ray & rOut) {
                    EXPECT_EQ(pointer.isSpecular(intersection), material.isSpecular(intersection));

                    SampledSpectrum<Float> pointerDensity;
                    SampledSpectrum<Float> directDensity;

                    SampledSpectrum<Float> pointerEvaluated = pointer.evaluate(intersection, rIn, rOut, pointerDensity, false);
                    SampledSpectrum<Float> directEvaluated = material.evaluate(intersection, rIn, rOut, directDensity, false);

                    EXPECT_EQ(pointerEvaluated, directEvaluated);
                    EXPECT_EQ(pointerDensity, directDensity);

                    Ray pointerRay = rIn;
                    Ray directRay = rIn;

                    Random pointerState = state;
                    Random directState = state;

                    Float pointerScale = 1;
                    Float directScale = 1;

                    bool pointerCollapsed = false;
                    bool directCollapsed = false;

                    SampledSpectrum<Float> pointerAttenuation = pointer.sample(intersection, pointerRay, nullptr, pointerDensity, pointerScale, pointerCollapsed, pointerState);
                    SampledSpectrum<Float> directAttenuation = material.sample(intersection, directRay, nullptr, directDensity, directScale, directCollapsed, directState);

                    EXPECT_EQ(pointerAttenuation, directAttenuation);
                    EXPECT_EQ(pointerDensity, directDensity);
                    EXPECT_EQ(pointerScale, directScale);
                    EXPECT_EQ(pointerCollapsed, directCollapsed);

                    expectEqual(pointerRay.getDirection(), directRay.getDirection());

                    return pointerEvaluated;
                }
        };

        TEST_F(MaterialTest, MaterialPointerDispatchesToTheWrappedType) {
            DiffuseMaterial * diffuse = allocator.make(makeDiffuse(Float(0.5)));
            FresnelMaterial * fresnel = allocator.make(makeFresnel(Complex(1), Complex(Float(1.5)), Float(0.3)));
            CoatedMaterial * coated = allocator.make(CoatedMaterial(1, allocator.make(makeComplexSpectrum(Complex(Float(1.3)))), allocator.make(makeScalarTexture(100)), fresnel));
            EmissiveMaterial * emissive = allocator.make(EmissiveMaterial(makeSpectrumTexture(3)));

            Ray rOut(Vector<Float, 3>(), normalize(Vector<Float, 3>(0, 1, -1)), SampledSpectrum<Float>(550), nullptr);

            SampledSpectrum<Float> evaluated[4] = {expectMatchesDirect(diffuse, *diffuse, rOut), expectMatchesDirect(fresnel, *fresnel, rOut), expectMatchesDirect(coated, *coated, rOut), expectMatchesDirect(emissive, *emissive, rOut)};

            for (int i = 0; i < 4; i++)
                for (int j = i + 1; j < 4; j++) EXPECT_FALSE(evaluated[i] == evaluated[j]);
        }

        TEST_F(MaterialTest, NonFluorescentMaterialsKeepTheirLambdas) {
            FresnelMaterial fresnel = makeFresnel(Complex(1), Complex(Float(1.5)), Float(0.3));
            CoatedMaterial coated(1, allocator.make(makeComplexSpectrum(Complex(Float(1.3)))), allocator.make(makeScalarTexture(100)), &fresnel);
            EmissiveMaterial emissive(makeSpectrumTexture(3));

            SampledSpectrum<Float> lambdas;

            for (int i = 0; i < constants::HERO_COUNT; i++) lambdas[i] = 450 + Float(50 * i);

            SampledSpectrum<Float> density(Float(0.7));

            EXPECT_EQ(fresnel.sampleLambdas(intersection, lambdas, density, false, state), lambdas);
            EXPECT_EQ(coated.sampleLambdas(intersection, lambdas, density, false, state), lambdas);
            EXPECT_EQ(emissive.sampleLambdas(intersection, lambdas, density, false, state), lambdas);
            EXPECT_EQ(density, SampledSpectrum<Float>(Float(0.7)));
        }

        TEST_F(MaterialTest, DiffuseAndEmissiveMaterialsAreNeverSpecular) {
            DiffuseMaterial diffuse = makeDiffuse(Float(0.5));
            EmissiveMaterial emissive(makeSpectrumTexture(3));

            EXPECT_FALSE(diffuse.isSpecular(intersection));
            EXPECT_FALSE(emissive.isSpecular(intersection));
        }

        TEST_F(MaterialTest, FresnelMaterialIsSpecularOnlyWhenSmooth) {
            FresnelMaterial smooth = makeFresnel(Complex(1), Complex(Float(1.5)), 0);
            FresnelMaterial rough = makeFresnel(Complex(1), Complex(Float(1.5)), Float(0.3));

            EXPECT_TRUE(smooth.isSpecular(intersection));
            EXPECT_FALSE(rough.isSpecular(intersection));
        }

        TEST_F(MaterialTest, FresnelIsSpecularWhenEitherRoughnessIsSmooth) {
            FresnelMaterial material(makeComplexSpectrum(Complex(1)), makeComplexSpectrum(Complex(Float(1.5))), makeScalarTexture(Float(0.3)), makeScalarTexture(0));

            EXPECT_TRUE(material.isSpecular(intersection));
        }

        TEST_F(MaterialTest, CoatedMaterialIsSpecularWhenSubstrateIs) {
            FresnelMaterial smooth = makeFresnel(Complex(1), Complex(Float(1.5)), 0);
            FresnelMaterial rough = makeFresnel(Complex(1), Complex(Float(1.5)), Float(0.3));

            CoatedMaterial smoothCoated(1, allocator.make(makeComplexSpectrum(Complex(Float(1.3)))), allocator.make(makeScalarTexture(100)), &smooth);
            CoatedMaterial roughCoated(1, allocator.make(makeComplexSpectrum(Complex(Float(1.3)))), allocator.make(makeScalarTexture(100)), &rough);

            EXPECT_TRUE(smoothCoated.isSpecular(intersection));
            EXPECT_FALSE(roughCoated.isSpecular(intersection));
        }

        TEST_F(MaterialTest, EmissiveAverageIsAverageOfEmission) {
            Vector<Float, 1> pixels[2] = {Vector<Float, 1>(1), Vector<Float, 1>(3)};

            EmissiveMaterial material(allocator.make(ScalarSpectrumTexture(allocator.make(ImageTexture<1>(allocator.make(Image<1>(2, 1, pixels)), 1, 1, 0, 0)))));

            EXPECT_NEAR(material.getAverage(), 2, tolerances::STANDARD);
        }

        TEST_F(MaterialTest, EmissiveEmitsEvaluatedSpectrum) {
            EmissiveMaterial material(makeSpectrumTexture(3));

            SampledSpectrum<Float> emission = material.evaluate(intersection, rIn, false);

            for (int i = 0; i < constants::HERO_COUNT; i++) EXPECT_EQ(emission[i], 3);
        }

        TEST_F(MaterialTest, EmissiveCollapsedEmitsOnlyFirstLane) {
            EmissiveMaterial material(makeSpectrumTexture(3));

            SampledSpectrum<Float> emission = material.evaluate(intersection, rIn, true);

            EXPECT_EQ(emission[0], 3);

            for (int i = 1; i < constants::HERO_COUNT; i++) EXPECT_EQ(emission[i], 0);
        }

        TEST_F(MaterialTest, EmissiveDoesNotScatter) {
            EmissiveMaterial material = EmissiveMaterial(makeSpectrumTexture(3));

            Ray rOut = rIn;

            Float radianceScale = 1;
            bool collapsed = false;

            SampledSpectrum<Float> probabilityDensity, attenuation = material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

            EXPECT_EQ(attenuation, SampledSpectrum<Float>());
        }

        TEST_F(MaterialTest, SampleLambdasWithoutFluorophoreIsIdentity) {
            MaterialPointer * materials = allocator.allocate<MaterialPointer>(2);

            materials[0] = allocator.make(makeDiffuse(Float(0.5)));
            materials[1] = allocator.make(makeFresnel(Complex(1), Complex(Float(1.5)), 0));

            SampledSpectrum<Float> lambdas;

            for (int i = 0; i < constants::HERO_COUNT; i++) lambdas[i] = Float(450 + 50 * i);

            for (int i = 0; i < 2; i++) {
                SampledSpectrum<Float> probabilityDensity(1);

                EXPECT_EQ(materials[i].sampleLambdas(intersection, lambdas, probabilityDensity, false, state), lambdas);
            }
        }

        TEST_F(MaterialTest, DiffuseEvaluateUsesLambertianDensity) {
            DiffuseMaterial material = makeDiffuse(Float(0.8));

            Ray rOut(Vector<Float, 3>(), normalize(Vector<Float, 3>(0, 1, 1)), SampledSpectrum<Float>(550), nullptr);

            bool collapsed = false;

            SampledSpectrum<Float> probabilityDensity, attenuation = material.evaluate(intersection, rIn, rOut, probabilityDensity, collapsed);

            Float cosTheta = dot(intersection.transformedNormal, rOut.getDirection());

            for (int i = 0; i < constants::HERO_COUNT; i++) {
                EXPECT_NEAR(probabilityDensity[i], cosTheta / constants::PI, tolerances::STANDARD);
                EXPECT_NEAR(attenuation[i], Float(0.8) / constants::PI, tolerances::STANDARD);
            }
        }

        TEST_F(MaterialTest, DiffuseEvaluateBelowSurfaceIsZero) {
            DiffuseMaterial material = makeDiffuse(Float(0.8));

            Ray rOut(Vector<Float, 3>(), Vector<Float, 3>(0, -1, 0), SampledSpectrum<Float>(550), nullptr);

            bool collapsed = false;

            SampledSpectrum<Float> probabilityDensity(1), attenuation = material.evaluate(intersection, rIn, rOut, probabilityDensity, collapsed);

            EXPECT_EQ(attenuation, SampledSpectrum<Float>());
            EXPECT_EQ(probabilityDensity, SampledSpectrum<Float>());
        }

        TEST_F(MaterialTest, DiffuseEvaluateCollapsedFillsFirstLaneOnly) {
            DiffuseMaterial material = makeDiffuse(Float(0.8));

            Ray rOut(Vector<Float, 3>(), Vector<Float, 3>(0, 1, 0), SampledSpectrum<Float>(550), nullptr);

            SampledSpectrum<Float> probabilityDensity, attenuation = material.evaluate(intersection, rIn, rOut, probabilityDensity, true);

            EXPECT_GT(attenuation[0], 0);

            for (int i = 1; i < constants::HERO_COUNT; i++) EXPECT_EQ(attenuation[i], 0);
        }

        TEST_F(MaterialTest, DiffuseSamplingDoesNotCollapseOrRescaleRadiance) {
            DiffuseMaterial material = makeDiffuse(Float(0.8));

            for (int i = 0; i < 1000; i++) {
                Ray rOut = rIn;

                Float radianceScale = 1;
                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity;

                material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

                EXPECT_FALSE(collapsed);
                EXPECT_EQ(radianceScale, 1);
            }
        }

        TEST_F(MaterialTest, DiffuseSampleWeightsAreFiniteAndNonNegative) {
            DiffuseMaterial material = makeDiffuse(Float(0.8));

            for (int i = 0; i < 1000; i++) {
                Ray rOut = rIn;

                Float radianceScale = 1;
                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, attenuation = material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

                for (int j = 0; j < constants::HERO_COUNT; j++) {
                    EXPECT_TRUE(std::isfinite(attenuation[j]));
                    EXPECT_GE(attenuation[j], 0);
                }
            }
        }

        TEST_F(MaterialTest, DiffuseSampleDensityMatchesEvaluatedDensity) {
            DiffuseMaterial material = makeDiffuse(Float(0.8));

            for (int i = 0; i < 1000; i++) {
                Ray rOut = rIn;

                Float radianceScale = 1;
                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, evaluatedDensity;

                material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

                ASSERT_GT(probabilityDensity[0], 0);

                material.evaluate(intersection, rIn, rOut, evaluatedDensity, collapsed);

                EXPECT_NEAR(probabilityDensity[0], evaluatedDensity[0], tolerances::STANDARD);
            }
        }

        TEST_F(MaterialTest, DiffuseSamplingIsCosineWeightedAboveSurface) {
            DiffuseMaterial material = makeDiffuse(Float(0.8));

            Float sum = 0;

            for (int i = 0; i < 5000; i++) {
                Ray rOut = rIn;

                Float radianceScale = 1;
                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity;

                material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

                Float cosTheta = dot(intersection.transformedNormal, rOut.getDirection());

                ASSERT_GT(cosTheta, 0);

                sum += cosTheta;
            }

            EXPECT_NEAR(sum / 5000, Float(2) / 3, tolerances::STATISTICAL);
        }

        TEST_F(MaterialTest, DiffuseSamplingStartsAtSurfacePointWithSameLambdas) {
            DiffuseMaterial material = makeDiffuse(Float(0.8));

            intersection.transformedPoint = Vector<Float, 3>(1, 2, 3);

            Ray rOut = rIn;

            Float radianceScale = 1;
            bool collapsed = false;

            SampledSpectrum<Float> probabilityDensity;

            material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

            expectNear(rOut.getOrigin(), intersection.transformedPoint, tolerances::COARSE);

            EXPECT_EQ(rOut.getLambdas(), rIn.getLambdas());
        }

        TEST_F(MaterialTest, DiffuseSampleWeightEqualsReflectance) {
            DiffuseMaterial material = makeDiffuse(Float(0.25));

            for (int i = 0; i < 1000; i++) {
                Ray rOut = rIn;

                Float radianceScale = 1;
                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, attenuation = material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

                ASSERT_GT(probabilityDensity[0], 0);

                EXPECT_NEAR(attenuation[0], Float(0.25), tolerances::STANDARD);
            }
        }

        TEST_F(MaterialTest, FluorescentSampleWeightIsReflectancePlusInShift) {
            Fluorophore fluorophore = makeFluorophore(400, 500, 40);

            DiffuseMaterial material = makeDiffuse(Float(0.3), &fluorophore);

            int weighted = 0;

            for (int i = 0; i < 3; i++) {
                Ray rLambda(Vector<Float, 3>(0, 1, 1), normalize(Vector<Float, 3>(0, -1, -1)), SampledSpectrum<Float>(Float(400 + i * 50)), nullptr);

                Float expected = Float(0.3) + fluorophore.inShift(rLambda.getLambdas()[0]);

                for (int j = 0; j < 1000; j++) {
                    Ray rOut = rLambda;

                    Float radianceScale = 1;
                    bool collapsed = false;

                    SampledSpectrum<Float> probabilityDensity, attenuation = material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

                    if (probabilityDensity[0] > 0) {
                        EXPECT_NEAR(attenuation[0], expected, tolerances::STANDARD);

                        weighted++;
                    }
                }
            }

            EXPECT_GT(weighted, 0);
        }

        TEST_F(MaterialTest, FluorescentSampleWithoutReflectanceGivesOtherLanesZeroWeight) {
            Fluorophore fluorophore = makeFluorophore(330, 420, 15);

            DiffuseMaterial material = makeDiffuse(0, &fluorophore);

            SampledSpectrum<Float> lambdas;

            for (int i = 0; i < constants::HERO_COUNT; i++) lambdas[i] = Float(420 + i * 110);

            Ray rLambda(Vector<Float, 3>(0, 1, 1), normalize(Vector<Float, 3>(0, -1, -1)), lambdas, nullptr);

            Ray rOut = rLambda;

            Float radianceScale = 1;
            bool collapsed = false;

            SampledSpectrum<Float> probabilityDensity, attenuation = material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

            ASSERT_GT(fluorophore.inShift(lambdas[0]), Float(0.1));

            EXPECT_GT(attenuation[0], 0);

            for (int i = 1; i < constants::HERO_COUNT; i++) EXPECT_EQ(attenuation[i], 0);
        }

        TEST_F(MaterialTest, FluorescentSampleLambdasNeverIncreasesWavelength) {
            Float varianceExcitation = 15 * 15 / (8 * std::log(Float(2)));

            Fluorophore fluorophore(Float(0.6) * std::sqrt(2 * constants::PI * varianceExcitation) / (std::erfc((330 - 420) / std::sqrt(2 * (varianceExcitation + varianceExcitation)))), 1, allocator.make(Float(330)), allocator.make(Float(420)), allocator.make(varianceExcitation), allocator.make(varianceExcitation), allocator.make(Float(0)), allocator.make(Float(1)));

            DiffuseMaterial material = makeDiffuse(Float(0.1), &fluorophore);

            SampledSpectrum<Float> lambdas(420);

            for (int i = 0; i < 100; i++) {
                SampledSpectrum<Float> probabilityDensity(1);

                SampledSpectrum<Float> excitation = material.sampleLambdas(intersection, lambdas, probabilityDensity, false, state);

                for (int j = 0; j < constants::HERO_COUNT; j++) EXPECT_LE(excitation[j], lambdas[j]);
            }
        }

        TEST_F(MaterialTest, SmoothDielectricReflectsOrRefractsBySnellsLaw) {
            FresnelMaterial material = makeFresnel(Complex(1), Complex(Float(1.5)), 0);

            MediumPointer medium = allocator.make(HomogeneousMedium(makeSpectrum(0), makeSpectrum(0), 0, nullptr));

            Float sinThetaI = std::sin(constants::PI / 4);
            Float ratio = Float(1) / Float(1.5);

            int reflected = 0;
            int refracted = 0;

            for (int i = 0; i < 1000; i++) {
                Ray rOut = rIn;

                Float radianceScale = 1;
                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, attenuation = material.sample(intersection, rOut, medium, probabilityDensity, radianceScale, collapsed, state);

                Vector<Float, 3> direction = rOut.getDirection();

                if (direction[1] > 0) {
                    reflected++;

                    expectNear(direction, utils::reflected(rIn.getDirection(), intersection.transformedNormal), tolerances::ACCUMULATED);

                    EXPECT_EQ(radianceScale, 1);
                    EXPECT_EQ(rOut.getMedium(), rIn.getMedium());
                    EXPECT_NEAR(attenuation[0], 1, tolerances::STANDARD);
                }
                else {
                    refracted++;

                    EXPECT_NEAR(std::sqrt(direction[0] * direction[0] + direction[2] * direction[2]), ratio * sinThetaI, tolerances::STANDARD);
                    EXPECT_NEAR(radianceScale, ratio * ratio, tolerances::STANDARD);
                    EXPECT_EQ(rOut.getMedium(), medium);
                    EXPECT_NEAR(attenuation[0], ratio * ratio, tolerances::STANDARD);
                    EXPECT_FALSE(collapsed);
                }
            }

            Float reflectance = 0;
            Float transmittance = 0;

            material.fresnel(intersection, Complex(1), Complex(Float(1.5)), std::cos(constants::PI / 4), 550, reflectance, transmittance);

            Float expected = reflectance / (reflectance + transmittance);

            EXPECT_NEAR(Float(reflected) / 1000, expected, 5 * std::sqrt(expected * (1 - expected) / 1000));
            EXPECT_GT(refracted, 0);
        }

        TEST_F(MaterialTest, SmoothDielectricReflectsTotallyInsideBeyondCriticalAngle) {
            FresnelMaterial material = makeFresnel(Complex(1), Complex(Float(1.5)), 0);

            intersection.frontFacing = false;

            Ray rInside(Vector<Float, 3>(), Vector<Float, 3>(std::sin(constants::PI / 3), -std::cos(constants::PI / 3), 0), SampledSpectrum<Float>(550), nullptr);

            for (int i = 0; i < 100; i++) {
                Ray rOut = rInside;

                Float radianceScale = 1;
                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, attenuation = material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

                EXPECT_GT(rOut.getDirection()[1], 0);
                EXPECT_NEAR(attenuation[0], 1, tolerances::STANDARD);
            }
        }

        TEST_F(MaterialTest, SmoothConductorAlwaysReflects) {
            FresnelMaterial material = makeFresnel(Complex(1), Complex(Float(0.2), 3), 0);

            Float reflectance = 0;
            Float transmittance = 0;

            material.fresnel(intersection, Complex(1), Complex(Float(0.2), 3), std::cos(constants::PI / 4), 550, reflectance, transmittance);

            for (int i = 0; i < 100; i++) {
                Ray rOut = rIn;

                Float radianceScale = 1;
                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, attenuation = material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

                EXPECT_GT(rOut.getDirection()[1], 0);
                EXPECT_NEAR(attenuation[0], reflectance, tolerances::STANDARD);
                EXPECT_NEAR(probabilityDensity[0], 1, tolerances::STANDARD);
            }
        }

        TEST_F(MaterialTest, DispersiveRefractionCollapsesWavelengths) {
            Float lambdas[2] = {400, 700};
            Complex n1[2] = {Complex(Float(1.6)), Complex(Float(1.5))};

            FresnelMaterial material(makeComplexSpectrum(Complex(1)), allocator.make(LinearSpectrum<Complex>(2, lambdas, n1)), makeScalarTexture(0), makeScalarTexture(0));

            SampledSpectrum<Float> hero;

            for (int i = 0; i < constants::HERO_COUNT; i++) hero[i] = Float(450 + 60 * i);

            Ray rDispersive(rIn.getOrigin(), rIn.getDirection(), hero, nullptr);

            int collapsedRefractions = 0;

            for (int i = 0; i < 200; i++) {
                Ray rOut = rDispersive;

                Float radianceScale = 1;
                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity;

                material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

                EXPECT_EQ(collapsed, rOut.getDirection()[1] < 0);

                if (collapsed) collapsedRefractions++;
            }

            EXPECT_GT(collapsedRefractions, 0);
        }

        TEST_F(MaterialTest, NonDispersiveRefractionKeepsAllWavelengths) {
            FresnelMaterial material = makeFresnel(Complex(1), Complex(Float(1.5)), 0);

            for (int i = 0; i < 200; i++) {
                Ray rOut = rIn;

                Float radianceScale = 1;
                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity;

                material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

                EXPECT_FALSE(collapsed);
            }
        }

        TEST_F(MaterialTest, RoughConductorSampleWeightsAreFiniteAndNonNegative) {
            FresnelMaterial material = makeFresnel(Complex(1), Complex(Float(0.2), 3), Float(0.3));

            for (int i = 0; i < 1000; i++) {
                Ray rOut = rIn;

                Float radianceScale = 1;
                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, attenuation = material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

                for (int j = 0; j < constants::HERO_COUNT; j++) {
                    EXPECT_TRUE(std::isfinite(attenuation[j]));

                    EXPECT_GE(attenuation[j], 0);
                }

            }
        }

        TEST_F(MaterialTest, RoughConductorWeightedSamplesReflectAboveTheSurface) {
            FresnelMaterial material = makeFresnel(Complex(1), Complex(Float(0.2), 3), Float(0.3));

            int weighted = 0;

            for (int i = 0; i < 1000; i++) {
                Ray rOut = rIn;

                Float radianceScale = 1;
                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, attenuation = material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

                if (attenuation[0] > 0) {
                    EXPECT_GT(probabilityDensity[0], 0);
                    EXPECT_GT(rOut.getDirection()[1], 0);

                    weighted++;
                }
            }

            EXPECT_GT(weighted, 0);
        }

        TEST_F(MaterialTest, RoughConductorAlbedoConsistency) {
            FresnelMaterial material = makeFresnel(Complex(1), Complex(Float(0.2), 3), Float(0.3));

            Float sum = 0;

            for (int i = 0; i < 5000; i++) {
                Ray rOut = rIn;

                Float radianceScale = 1;
                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, attenuation = material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

                if (probabilityDensity[0] > 0) sum += attenuation[0];
            }

            Float evaluatedSum = 0;

            for (int i = 0; i < 5000; i++) {
                Float z = 1 - 2 * utils::randomFloat(state);
                Float phi = 2 * constants::PI * utils::randomFloat(state);
                Float r = std::fmax(std::sqrt(1 - z * z), Float(0));

                Ray rOut(Vector<Float, 3>(), Vector<Float, 3>(r * std::cos(phi), z, r * std::sin(phi)), SampledSpectrum<Float>(550), nullptr);

                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, attenuation = material.evaluate(intersection, rIn, rOut, probabilityDensity, collapsed);

                evaluatedSum += attenuation[0] * std::fabs(z) * 4 * constants::PI;
            }

            EXPECT_NEAR(sum / 5000, evaluatedSum / 5000, tolerances::STATISTICAL);
        }

        TEST_F(MaterialTest, RoughConductorConservesEnergy) {
            FresnelMaterial material = makeFresnel(Complex(1), Complex(Float(0.2), 3), Float(0.3));

            Float sum = 0;

            for (int i = 0; i < 5000; i++) {
                Ray rOut = rIn;

                Float radianceScale = 1;
                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, attenuation = material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

                if (probabilityDensity[0] > 0) sum += attenuation[0];
            }

            EXPECT_LE(sum / 5000, Float(1.02));
            EXPECT_GT(sum / 5000, Float(0.5));
        }

        TEST_F(MaterialTest, RoughDielectricConservesEnergy) {
            FresnelMaterial material = makeFresnel(Complex(1), Complex(Float(1.5)), Float(0.3));

            Float sum = 0;

            for (int i = 0; i < 5000; i++) {
                Ray rOut = rIn;

                Float radianceScale = 1;
                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, attenuation = material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

                if (probabilityDensity[0] > 0) sum += attenuation[0] / radianceScale;
            }

            EXPECT_LE(sum / 5000, Float(1.03));
            EXPECT_GT(sum / 5000, Float(0.85));
        }

        TEST_F(MaterialTest, SmoothFresnelCannotBeEvaluatedAndReportsUnitDensity) {
            FresnelMaterial material = makeFresnel(Complex(1), Complex(Float(1.5)), 0);

            Ray rOut(Vector<Float, 3>(), Vector<Float, 3>(0, 1, 1), SampledSpectrum<Float>(550), nullptr);

            bool collapsed = false;

            SampledSpectrum<Float> probabilityDensity, attenuation = material.evaluate(intersection, rIn, rOut, probabilityDensity, collapsed);

            EXPECT_EQ(attenuation, SampledSpectrum<Float>());
            EXPECT_EQ(probabilityDensity, SampledSpectrum<Float>(1));
        }

        TEST_F(MaterialTest, IndexMatchedRoughInterfaceTransmitsStraightThrough) {
            FresnelMaterial material = makeFresnel(Complex(Float(1.5)), Complex(Float(1.5)), Float(0.3));

            Ray rOut(Vector<Float, 3>(), rIn.getDirection(), SampledSpectrum<Float>(550), nullptr);

            bool collapsed = false;

            SampledSpectrum<Float> probabilityDensity, attenuation = material.evaluate(intersection, rIn, rOut, probabilityDensity, collapsed);

            EXPECT_EQ(attenuation, SampledSpectrum<Float>());

            for (int i = 0; i < constants::HERO_COUNT; i++) EXPECT_NEAR(probabilityDensity[i], std::fabs(dot(intersection.transformedNormal, rOut.getDirection())), tolerances::STANDARD);
        }

        TEST_F(MaterialTest, PerfectlyAbsorbingInterfaceDoesNotScatter) {
            FresnelMaterial material = makeFresnel(Complex(Float(1.5), 3), Complex(Float(1.5), 3), 0);

            Ray rOut = rIn;

            Float radianceScale = 2;
            bool collapsed = false;

            SampledSpectrum<Float> probabilityDensity, attenuation = material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

            EXPECT_EQ(attenuation, SampledSpectrum<Float>());
            EXPECT_EQ(probabilityDensity, SampledSpectrum<Float>(1));
            EXPECT_EQ(radianceScale, 1);
        }

        TEST_F(MaterialTest, CoatedSamplingProducesFiniteNonNegativeWeights) {
            FresnelMaterial substrate = makeFresnel(Complex(1), Complex(Float(1.5)), Float(0.3));

            CoatedMaterial material(1, allocator.make(makeComplexSpectrum(Complex(Float(1.3)))), allocator.make(makeScalarTexture(100)), &substrate);

            for (int i = 0; i < 1000; i++) {
                Ray rOut = rIn;

                Float radianceScale = 1;
                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, attenuation = material.sample(intersection, rOut, nullptr, probabilityDensity, radianceScale, collapsed, state);

                for (int j = 0; j < constants::HERO_COUNT; j++) {
                    EXPECT_FALSE(std::isnan(attenuation[j]));
                    EXPECT_FALSE(std::isinf(attenuation[j]));

                    EXPECT_GE(attenuation[j], 0);
                }
            }
        }

        TEST_F(MaterialTest, VanishingCoatingEvaluatesLikeItsSubstrate) {
            FresnelMaterial substrate = makeFresnel(Complex(1), Complex(Float(1.5)), Float(0.3));

            CoatedMaterial coated(1, allocator.make(makeComplexSpectrum(Complex(Float(1.3)))), allocator.make(makeScalarTexture(Float(1e-3))), &substrate);

            Ray rOut(Vector<Float, 3>(), normalize(Vector<Float, 3>(0, 1, 1)), SampledSpectrum<Float>(550), nullptr);

            bool collapsed = false;

            SampledSpectrum<Float> coatedDensity, substrateDensity, coatedWeight = coated.evaluate(intersection, rIn, rOut, coatedDensity, collapsed), substrateWeight = substrate.evaluate(intersection, rIn, rOut, substrateDensity, collapsed);

            for (int i = 0; i < constants::HERO_COUNT; i++) {
                EXPECT_GT(substrateWeight[i], 0);

                EXPECT_NEAR(coatedWeight[i], substrateWeight[i], tolerances::COARSE * substrateWeight[i]);
                EXPECT_NEAR(coatedDensity[i], substrateDensity[i], tolerances::COARSE * substrateDensity[i]);
            }
        }

        class MediumTest : public SurfaceTest {
            protected:
                Ray makeRay(MediumPointer medium) { return Ray(Vector<Float, 3>(), Vector<Float, 3>(0, 0, 1), SampledSpectrum<Float>(550), medium); }

                HomogeneousMedium makeHomogeneous(Float sigmaA, Float sigmaS, Float g) { return HomogeneousMedium(makeSpectrum(sigmaA), makeSpectrum(sigmaS), g, nullptr); }
        };

        TEST_F(MediumTest, HomogeneousTransmittanceFollowsBeerLambert) {
            MediumPointer medium = allocator.make(makeHomogeneous(Float(0.1), Float(0.4), 0));

            Ray rIn = makeRay(medium);

            intersection.t = 3;

            SampledSpectrum<Float> transmittance = medium.transmittance(intersection, rIn, false);

            for (int i = 0; i < constants::HERO_COUNT; i++) EXPECT_NEAR(transmittance[i], std::exp(Float(-1.5)), tolerances::STANDARD);
        }

        TEST_F(MediumTest, HomogeneousTransmittanceCollapsedFillsFirstLane) {
            MediumPointer medium = allocator.make(makeHomogeneous(Float(0.1), Float(0.4), 0));

            Ray rIn = makeRay(medium);

            intersection.t = 3;

            SampledSpectrum<Float> transmittance = medium.transmittance(intersection, rIn, true);

            EXPECT_GT(transmittance[0], 0);

            for (int i = 1; i < constants::HERO_COUNT; i++) EXPECT_EQ(transmittance[i], 0);
        }

        TEST_F(MediumTest, HomogeneousTransmittanceToInfinity) {
            MediumPointer attenuating = allocator.make(makeHomogeneous(Float(0.1), Float(0.4), 0));
            MediumPointer vacuum = allocator.make(makeHomogeneous(0, 0, 0));

            intersection.t = constants::MAX;

            EXPECT_EQ(attenuating.transmittance(intersection, makeRay(attenuating), false), SampledSpectrum<Float>(0));
            EXPECT_EQ(vacuum.transmittance(intersection, makeRay(vacuum), false), SampledSpectrum<Float>(1));
        }

        TEST_F(MediumTest, HomogeneousSampleLambdasWithoutFluorophoreIsIdentity) {
            HomogeneousMedium medium = makeHomogeneous(Float(0.1), Float(0.4), 0);

            SampledSpectrum<Float> lambdas(550);
            SampledSpectrum<Float> probabilityDensity(1);

            EXPECT_EQ(medium.sampleLambdas(lambdas, probabilityDensity, false, state), lambdas);
        }

        TEST_F(MediumTest, HomogeneousSamplingDoesNotCollapse) {
            MediumPointer medium = allocator.make(makeHomogeneous(Float(0.1), Float(0.9), Float(0.5)));

            Ray rIn = makeRay(medium);

            for (int i = 0; i < 1000; i++) {
                Ray rOut = rIn;

                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity;

                medium.sample(intersection, rOut, probabilityDensity, collapsed, state);

                EXPECT_FALSE(collapsed);
            }
        }

        TEST_F(MediumTest, HomogeneousSampleWeightsAreFiniteAndNonNegative) {
            MediumPointer medium = allocator.make(makeHomogeneous(Float(0.1), Float(0.9), Float(0.5)));

            Ray rIn = makeRay(medium);

            for (int i = 0; i < 1000; i++) {
                Ray rOut = rIn;

                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, attenuation = medium.sample(intersection, rOut, probabilityDensity, collapsed, state);

                for (int j = 0; j < constants::HERO_COUNT; j++) {
                    EXPECT_TRUE(std::isfinite(attenuation[j]));
                    EXPECT_GE(attenuation[j], 0);
                }
            }
        }

        TEST_F(MediumTest, HomogeneousSampleDensityMatchesPhaseFunction) {
            MediumPointer medium = allocator.make(makeHomogeneous(Float(0.1), Float(0.9), Float(0.5)));

            Ray rIn = makeRay(medium);

            for (int i = 0; i < 1000; i++) {
                Ray rOut = rIn;

                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, evaluatedDensity;

                medium.sample(intersection, rOut, probabilityDensity, collapsed, state);

                ASSERT_GT(probabilityDensity[0], 0);

                medium.evaluate(rIn, rOut, evaluatedDensity, collapsed);

                EXPECT_NEAR(probabilityDensity[0], evaluatedDensity[0], tolerances::STANDARD);
            }
        }

        TEST_F(MediumTest, HomogeneousSamplingWeightIsScatteringCoefficient) {
            MediumPointer medium = allocator.make(makeHomogeneous(Float(0.1), Float(0.9), Float(0.5)));

            Ray rIn = makeRay(medium);

            for (int i = 0; i < 100; i++) {
                Ray rOut = rIn;

                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, attenuation = medium.sample(intersection, rOut, probabilityDensity, collapsed, state);

                EXPECT_NEAR(attenuation[0], Float(0.9), tolerances::STANDARD);
            }
        }

        TEST_F(MediumTest, HomogeneousSamplingStartsAtScatterPoint) {
            MediumPointer medium = allocator.make(makeHomogeneous(Float(0.1), Float(0.9), Float(0.5)));

            Ray rIn = makeRay(medium);

            intersection.transformedPoint = Vector<Float, 3>(1, 2, 3);

            Ray rOut = rIn;

            bool collapsed = false;

            SampledSpectrum<Float> probabilityDensity;

            medium.sample(intersection, rOut, probabilityDensity, collapsed, state);

            expectEqual(rOut.getOrigin(), intersection.transformedPoint);

            EXPECT_NEAR(rOut.getDirection().length(), 1, tolerances::STANDARD);
            EXPECT_EQ(rOut.getMedium(), medium);
        }

        TEST_F(MediumTest, HomogeneousCollapsedSamplingFillsFirstLane) {
            MediumPointer medium = allocator.make(makeHomogeneous(Float(0.1), Float(0.9), Float(0.5)));

            Ray rIn = makeRay(medium);

            Ray rOut = rIn;

            SampledSpectrum<Float> probabilityDensity, attenuation = medium.sample(intersection, rOut, probabilityDensity, true, state);

            EXPECT_GT(attenuation[0], 0);

            for (int i = 1; i < constants::HERO_COUNT; i++) EXPECT_EQ(attenuation[i], 0);
        }

        TEST_F(MediumTest, IsotropicPhaseFunctionIsUniform) {
            MediumPointer medium = allocator.make(makeHomogeneous(Float(0.1), Float(0.9), 0));

            Ray rIn = makeRay(medium);

            Ray rOut(Vector<Float, 3>(), Vector<Float, 3>(1, 0, 0), SampledSpectrum<Float>(550), medium);

            SampledSpectrum<Float> probabilityDensity;

            medium.evaluate(rIn, rOut, probabilityDensity, false);

            for (int i = 0; i < constants::HERO_COUNT; i++) EXPECT_NEAR(probabilityDensity[i], 1 / (4 * constants::PI), tolerances::STANDARD);
        }

        TEST_F(MediumTest, PhaseFunctionPeaksAlongScatteringDirection) {
            MediumPointer forward = allocator.make(makeHomogeneous(Float(0.1), Float(0.9), Float(0.6)));
            MediumPointer backward = allocator.make(makeHomogeneous(Float(0.1), Float(0.9), Float(-0.6)));

            Ray rIn = makeRay(forward);

            Ray straight(Vector<Float, 3>(), Vector<Float, 3>(0, 0, 1), SampledSpectrum<Float>(550), nullptr);
            Ray reversed(Vector<Float, 3>(), Vector<Float, 3>(0, 0, -1), SampledSpectrum<Float>(550), nullptr);

            SampledSpectrum<Float> forwardStraight, forwardReversed, backwardStraight, backwardReversed;

            forward.evaluate(rIn, straight, forwardStraight, false);
            forward.evaluate(rIn, reversed, forwardReversed, false);
            backward.evaluate(rIn, straight, backwardStraight, false);
            backward.evaluate(rIn, reversed, backwardReversed, false);

            EXPECT_GT(forwardStraight[0], forwardReversed[0]);
            EXPECT_GT(backwardReversed[0], backwardStraight[0]);
        }

        TEST_F(MediumTest, PhaseFunctionIntegratesToOne) {
            MediumPointer medium = allocator.make(makeHomogeneous(Float(0.1), Float(0.9), Float(0.5)));

            Ray rIn = makeRay(medium);

            Float sum = 0;

            for (int i = 0; i < 20000; i++) {
                Ray rOut(Vector<Float, 3>(), utils::randomUnitVector(state), SampledSpectrum<Float>(550), medium);

                SampledSpectrum<Float> probabilityDensity;

                medium.evaluate(rIn, rOut, probabilityDensity, false);

                sum += probabilityDensity[0] * 4 * constants::PI;
            }

            EXPECT_NEAR(sum / 20000, 1, tolerances::STATISTICAL);
        }

        TEST_F(MediumTest, SampledScatteringHasAsymmetryParameterAsMeanCosine) {
            Float asymmetries[2] = {Float(0.5), Float(-0.5)};

            for (Float g : asymmetries) {
                MediumPointer medium = allocator.make(makeHomogeneous(Float(0.1), Float(0.9), g));

                Ray rIn = makeRay(medium);

                Float sum = 0;

                for (int i = 0; i < 5000; i++) {
                    Ray rOut = rIn;

                    bool collapsed = false;

                    SampledSpectrum<Float> probabilityDensity;

                    medium.sample(intersection, rOut, probabilityDensity, collapsed, state);

                    sum += dot(rIn.getDirection(), rOut.getDirection());
                }

                EXPECT_NEAR(sum / 5000, g, tolerances::STATISTICAL);
            }
        }

        TEST_F(MediumTest, DistanceSampleTransmittancesAreFiniteAndNonNegative) {
            MediumPointer medium = allocator.make(makeHomogeneous(Float(0.1), Float(0.9), Float(0.5)));

            Ray rIn = makeRay(medium);

            for (int i = 0; i < 1000; i++) {
                Intersection surfaceIntersection;

                surfaceIntersection.t = 10;
                surfaceIntersection.isSurface = true;

                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, transmittance = medium.sampleDistance(surfaceIntersection, rIn, probabilityDensity, collapsed, state);

                for (int j = 0; j < constants::HERO_COUNT; j++) {
                    EXPECT_TRUE(std::isfinite(transmittance[j]));
                    EXPECT_GE(transmittance[j], 0);
                }
            }
        }

        TEST_F(MediumTest, DistanceSampleBeforeSurfaceMovesIntersectionOntoRay) {
            MediumPointer medium = allocator.make(makeHomogeneous(Float(0.1), Float(0.9), Float(0.5)));

            Ray rIn = makeRay(medium);

            int events = 0;

            for (int i = 0; i < 1000; i++) {
                Intersection surfaceIntersection;

                surfaceIntersection.t = 10;
                surfaceIntersection.isSurface = true;

                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity;

                medium.sampleDistance(surfaceIntersection, rIn, probabilityDensity, collapsed, state);

                if (surfaceIntersection.t < 10) {
                    EXPECT_FALSE(surfaceIntersection.isSurface);

                    expectNear(surfaceIntersection.transformedPoint, rIn.at(surfaceIntersection.t), tolerances::ACCUMULATED);

                    events++;
                }
            }

            EXPECT_GT(events, 0);
        }

        TEST_F(MediumTest, DistanceSampleBeyondSurfaceKeepsSurfaceIntersection) {
            MediumPointer medium = allocator.make(makeHomogeneous(Float(0.01), Float(0.01), Float(0.5)));

            Ray rIn = makeRay(medium);

            int passes = 0;

            for (int i = 0; i < 1000; i++) {
                Intersection surfaceIntersection;

                surfaceIntersection.t = 10;
                surfaceIntersection.isSurface = true;

                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity;

                medium.sampleDistance(surfaceIntersection, rIn, probabilityDensity, collapsed, state);

                if (surfaceIntersection.isSurface) {
                    EXPECT_EQ(surfaceIntersection.t, 10);

                    passes++;
                }
            }

            EXPECT_GT(passes, 0);
        }

        TEST_F(MediumTest, DistanceSamplingCollapsedFillsFirstLane) {
            MediumPointer medium = allocator.make(makeHomogeneous(Float(0.1), Float(0.9), Float(0.5)));

            Ray rIn = makeRay(medium);

            Intersection surfaceIntersection;

            surfaceIntersection.t = 10;

            SampledSpectrum<Float> probabilityDensity, transmittance = medium.sampleDistance(surfaceIntersection, rIn, probabilityDensity, true, state);

            EXPECT_GT(transmittance[0], 0);

            for (int i = 1; i < constants::HERO_COUNT; i++) EXPECT_EQ(transmittance[i], 0);
        }

        TEST_F(MediumTest, DistanceSamplingThroughVacuumReachesSurface) {
            MediumPointer medium = allocator.make(makeHomogeneous(0, 0, 0));

            Ray rIn = makeRay(medium);

            Intersection surfaceIntersection;

            surfaceIntersection.t = 5;

            bool collapsed = false;

            SampledSpectrum<Float> probabilityDensity, transmittance = medium.sampleDistance(surfaceIntersection, rIn, probabilityDensity, collapsed, state);

            EXPECT_TRUE(surfaceIntersection.isSurface);
            EXPECT_EQ(surfaceIntersection.t, 5);
            EXPECT_NEAR(transmittance[0], 1, tolerances::STANDARD);
        }

        TEST_F(MediumTest, DistanceSamplingToInfinityInVacuumStaysUnbounded) {
            MediumPointer medium = allocator.make(makeHomogeneous(0, 0, 0));

            Ray rIn = makeRay(medium);

            Intersection surfaceIntersection;

            surfaceIntersection.t = constants::MAX;

            bool collapsed = false;

            SampledSpectrum<Float> probabilityDensity, transmittance = medium.sampleDistance(surfaceIntersection, rIn, probabilityDensity, collapsed, state);

            EXPECT_TRUE(surfaceIntersection.isSurface);
            EXPECT_EQ(surfaceIntersection.t, constants::MAX);
            EXPECT_NEAR(transmittance[0], 1, tolerances::STANDARD);
        }

        TEST_F(MediumTest, DistanceSamplingThroughAbsorberWeightsByTransmittance) {
            MediumPointer medium = allocator.make(makeHomogeneous(Float(0.3), 0, 0));

            Ray rIn = makeRay(medium);

            for (int i = 0; i < 20; i++) {
                Intersection surfaceIntersection;

                surfaceIntersection.t = 4;

                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, transmittance = medium.sampleDistance(surfaceIntersection, rIn, probabilityDensity, collapsed, state);

                EXPECT_TRUE(surfaceIntersection.isSurface);
                EXPECT_NEAR(transmittance[0], std::exp(Float(-1.2)), tolerances::STANDARD);
            }
        }

        TEST_F(MediumTest, UnboundedDistanceSamplingEstimatesScatteringAlbedo) {
            Float sigmaA = Float(0.28);
            Float sigmaS = Float(0.02);

            MediumPointer medium = allocator.make(makeHomogeneous(sigmaA, sigmaS, Float(0.5)));

            Ray rIn = makeRay(medium);

            Float sum = 0;
            Float sumSquared = 0;

            for (int i = 0; i < 5000; i++) {
                Intersection surfaceIntersection;

                surfaceIntersection.t = constants::MAX;
                surfaceIntersection.isSurface = true;

                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, transmittance = medium.sampleDistance(surfaceIntersection, rIn, probabilityDensity, collapsed, state);

                ASSERT_GT(probabilityDensity[0], 0);

                Float value = transmittance[0] * sigmaS;

                sum += value;
                sumSquared += value * value;
            }

            Float mean = sum / 5000;
            Float variance = std::fmax(sumSquared / 5000 - mean * mean, Float(0));

            EXPECT_NEAR(mean, sigmaS / (sigmaA + sigmaS), 5 * std::sqrt(variance / 5000) + tolerances::STANDARD);
        }

        TEST_F(MediumTest, DistanceSamplingEstimatesAnalyticScatteringIntegral) {
            Float sigmaA = Float(0.28);
            Float sigmaS = Float(0.02);
            Float sigmaT = sigmaA + sigmaS;
            Float distance = 10;

            MediumPointer medium = allocator.make(makeHomogeneous(sigmaA, sigmaS, Float(0.5)));

            Ray rIn = makeRay(medium);

            Float sum = 0;
            Float sumSquared = 0;

            for (int i = 0; i < 5000; i++) {
                Intersection surfaceIntersection;

                surfaceIntersection.t = distance;
                surfaceIntersection.isSurface = true;

                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, transmittance = medium.sampleDistance(surfaceIntersection, rIn, probabilityDensity, collapsed, state);

                ASSERT_GT(probabilityDensity[0], 0);

                Float value = transmittance[0] * (surfaceIntersection.isSurface ? 1 : sigmaS * surfaceIntersection.t / distance);

                sum += value;
                sumSquared += value * value;
            }

            Float attenuation = std::exp(-sigmaT * distance);
            Float expected = sigmaS * (1 - attenuation * (1 + sigmaT * distance)) / (sigmaT * sigmaT * distance) + attenuation;

            Float mean = sum / 5000;
            Float variance = std::fmax(sumSquared / 5000 - mean * mean, Float(0));

            EXPECT_NEAR(mean, expected, 5 * std::sqrt(variance / 5000) + tolerances::STANDARD);
        }

        TEST_F(MediumTest, FluorescentMediumSampleLambdasOnlyShiftsToLongerEmissionWavelengths) {
            Fluorophore * fluorophore = allocator.make(Fluorophore(1, 1, allocator.make(Float(400)), allocator.make(Float(500)), allocator.make(Float(400)), allocator.make(Float(400)), allocator.make(Float(0)), allocator.make(Float(1))));

            HomogeneousMedium medium(makeSpectrum(Float(0.1)), makeSpectrum(Float(0.2)), 0, fluorophore);

            SampledSpectrum<Float> lambdas(500);

            int shifted = 0;

            for (int i = 0; i < 1000; i++) {
                SampledSpectrum<Float> probabilityDensity(1);

                SampledSpectrum<Float> excitation = medium.sampleLambdas(lambdas, probabilityDensity, false, state);

                for (int j = 0; j < constants::HERO_COUNT; j++) {
                    EXPECT_LE(excitation[j], lambdas[j]);
                    EXPECT_GE(probabilityDensity[j], 0);

                    if (excitation[j] < lambdas[j]) shifted++;
                }
            }

            EXPECT_GT(shifted, 0);
        }

        TEST_F(MediumTest, FluorescentMediumSampleLambdasCollapsedTouchesOnlyFirstLane) {
            Fluorophore * fluorophore = allocator.make(Fluorophore(1, 1, allocator.make(Float(400)), allocator.make(Float(500)), allocator.make(Float(400)), allocator.make(Float(400)), allocator.make(Float(0)), allocator.make(Float(1))));

            HomogeneousMedium medium(makeSpectrum(Float(0.1)), makeSpectrum(Float(0.2)), 0, fluorophore);

            SampledSpectrum<Float> lambdas;

            for (int i = 0; i < constants::HERO_COUNT; i++) lambdas[i] = Float(500 + 20 * i);

            for (int i = 0; i < 100; i++) {
                SampledSpectrum<Float> probabilityDensity(1);

                SampledSpectrum<Float> excitation = medium.sampleLambdas(lambdas, probabilityDensity, true, state);

                for (int j = 1; j < constants::HERO_COUNT; j++) {
                    EXPECT_EQ(excitation[j], lambdas[j]);
                    EXPECT_EQ(probabilityDensity[j], 1);
                }
            }
        }

        TEST_F(MediumTest, FluorescentUnboundedDistanceSamplingEstimatesEffectiveAlbedo) {
            Fluorophore * fluorophore = allocator.make(Fluorophore(1, 1, allocator.make(Float(450)), allocator.make(Float(550)), allocator.make(Float(400)), allocator.make(Float(400)), allocator.make(Float(0)), allocator.make(Float(1))));

            Float sigmaA = Float(0.28);
            Float sigmaS = Float(0.02);

            MediumPointer medium = allocator.make(HomogeneousMedium(makeSpectrum(sigmaA), makeSpectrum(sigmaS), Float(0.5), fluorophore));

            Ray rIn = makeRay(medium);

            Float effectiveS = sigmaS + fluorophore->inShift(550);
            Float effectiveT = sigmaA + sigmaS + fluorophore->outShift(550);

            ASSERT_GT(fluorophore->inShift(550), 0);

            Float sum = 0;
            Float sumSquared = 0;

            for (int i = 0; i < 5000; i++) {
                Intersection surfaceIntersection;

                surfaceIntersection.t = constants::MAX;
                surfaceIntersection.isSurface = true;

                bool collapsed = false;

                SampledSpectrum<Float> probabilityDensity, transmittance = medium.sampleDistance(surfaceIntersection, rIn, probabilityDensity, collapsed, state);

                ASSERT_GT(probabilityDensity[0], 0);

                Float value = transmittance[0] * effectiveS;

                sum += value;
                sumSquared += value * value;
            }

            Float mean = sum / 5000;
            Float variance = std::fmax(sumSquared / 5000 - mean * mean, Float(0));

            EXPECT_NEAR(mean, effectiveS / effectiveT, 5 * std::sqrt(variance / 5000) + tolerances::STANDARD);
        }
    }
}