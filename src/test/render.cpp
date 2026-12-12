#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>

#include <gtest/gtest.h>

#include "core/color.h"
#include "geometry/background.h"
#include "geometry/object.h"
#include "math/ray.h"
#include "math/spectrum.h"
#include "render/camera.h"
#include "render/film.h"
#include "render/integrator.h"
#include "shading/material.h"
#include "shading/medium.h"
#include "shading/texture.h"
#include "test/test.h"
#include "test/tolerances.h"

namespace lambda {
    namespace {
        class CameraTest : public GeometryTest {
            protected:
                template <typename T>
                Ray expectMatchesDirect(CameraPointer pointer, const T & camera) {
                    expectEqual(pointer.getWorldToCamera(), camera.getWorldToCamera());
                    expectEqual(pointer.getWorldToNDC(), camera.getWorldToNDC());

                    Ray pointerRay = pointer.getRay(Float(0.25), Float(0.75), SampledSpectrum<Float>(550));
                    Ray directRay = camera.getRay(Float(0.25), Float(0.75), SampledSpectrum<Float>(550));

                    expectEqual(pointerRay.getOrigin(), directRay.getOrigin());
                    expectEqual(pointerRay.getDirection(), directRay.getDirection());

                    return pointerRay;
                }
        };

        TEST_F(CameraTest, CameraPointerDispatchesToTheWrappedType) {
            Vector<Float, 3> position(1, 2, 3);
            Vector<Float, 3> lookAt(1, 2, -2);
            Vector<Float, 3> up(0, 1, 0);

            PerspectiveCamera * perspective = allocator.make(PerspectiveCamera(nullptr, position, lookAt, up, Float(0.9), Float(1.5)));
            OrthographicCamera * orthographic = allocator.make(OrthographicCamera(nullptr, position, lookAt, up, 2, Float(1.5)));
            SphericalCamera * spherical = allocator.make(SphericalCamera(nullptr, position, lookAt, up));

            Ray perspectiveRay = expectMatchesDirect(perspective, *perspective);
            Ray orthographicRay = expectMatchesDirect(orthographic, *orthographic);
            Ray sphericalRay = expectMatchesDirect(spherical, *spherical);

            EXPECT_FALSE(perspectiveRay.getDirection() == orthographicRay.getDirection());
            EXPECT_FALSE(perspectiveRay.getDirection() == sphericalRay.getDirection());
            EXPECT_FALSE(orthographicRay.getDirection() == sphericalRay.getDirection());
        }

        TEST_F(CameraTest, PerspectiveCenterRayLooksForward) {
            MediumPointer medium = allocator.make(HomogeneousMedium());

            PerspectiveCamera camera(medium, Vector<Float, 3>(0, 0, 5), Vector<Float, 3>(), Vector<Float, 3>(0, 1, 0), constants::PI / 2, 2);

            Ray r = camera.getRay(Float(0.5), Float(0.5), SampledSpectrum<Float>(550));

            expectNear(r.getOrigin(), Vector<Float, 3>(0, 0, 5));
            expectNear(r.getDirection(), Vector<Float, 3>(0, 0, -1));

            EXPECT_EQ(r.getLambdas(), SampledSpectrum<Float>(550));
            EXPECT_EQ(r.getMedium(), medium);
        }

        TEST_F(CameraTest, PerspectiveCornersFollowFieldOfViewAndAspect) {
            PerspectiveCamera camera(nullptr, Vector<Float, 3>(0, 0, 5), Vector<Float, 3>(), Vector<Float, 3>(0, 1, 0), constants::PI / 2, 2);

            SampledSpectrum<Float> lambdas(550);

            expectNear(camera.getRay(0, 0, lambdas).getDirection(), normalize(Vector<Float, 3>(-2, 1, -1)));
            expectNear(camera.getRay(1, 0, lambdas).getDirection(), normalize(Vector<Float, 3>(2, 1, -1)));
            expectNear(camera.getRay(0, 1, lambdas).getDirection(), normalize(Vector<Float, 3>(-2, -1, -1)));
            expectNear(camera.getRay(1, 1, lambdas).getDirection(), normalize(Vector<Float, 3>(2, -1, -1)));
        }

        TEST_F(CameraTest, PerspectiveRaysAreNormalized) {
            PerspectiveCamera camera(nullptr, Vector<Float, 3>(1, 2, 3), Vector<Float, 3>(-2, 0, 1), Vector<Float, 3>(0, 1, 0), Float(0.9), Float(1.5));

            for (Float u = 0; u <= 1; u += Float(0.25))
                for (Float v = 0; v <= 1; v += Float(0.25)) EXPECT_NEAR(camera.getRay(u, v, SampledSpectrum<Float>(550)).getDirection().length(), 1, tolerances::STANDARD);
        }

        TEST_F(CameraTest, OrthographicRaysAreParallel) {
            OrthographicCamera camera(nullptr, Vector<Float, 3>(0, 0, 5), Vector<Float, 3>(), Vector<Float, 3>(0, 1, 0), 4, 2);

            SampledSpectrum<Float> lambdas(550);

            for (Float u = 0; u <= 1; u += Float(0.5))
                for (Float v = 0; v <= 1; v += Float(0.5)) expectNear(camera.getRay(u, v, lambdas).getDirection(), Vector<Float, 3>(0, 0, -1));
        }

        TEST_F(CameraTest, OrthographicOriginsSpanImagePlane) {
            MediumPointer medium = allocator.make(HomogeneousMedium());

            OrthographicCamera camera(medium, Vector<Float, 3>(0, 0, 5), Vector<Float, 3>(), Vector<Float, 3>(0, 1, 0), 4, 2);

            SampledSpectrum<Float> lambdas(550);

            expectNear(camera.getRay(Float(0.5), Float(0.5), lambdas).getOrigin(), Vector<Float, 3>(0, 0, 5));
            expectNear(camera.getRay(0, 0, lambdas).getOrigin(), Vector<Float, 3>(-4, 2, 5));
            expectNear(camera.getRay(1, 1, lambdas).getOrigin(), Vector<Float, 3>(4, -2, 5));

            EXPECT_EQ(camera.getRay(0, 0, lambdas).getMedium(), medium);
        }

        TEST_F(CameraTest, SphericalMapsImageToDirections) {
            SphericalCamera camera(nullptr, Vector<Float, 3>(1, 2, 3), Vector<Float, 3>(1, 2, -2), Vector<Float, 3>(0, 1, 0));

            SampledSpectrum<Float> lambdas(550);

            expectNear(camera.getRay(Float(0.5), Float(0.5), lambdas).getOrigin(), Vector<Float, 3>(1, 2, 3));
            expectNear(camera.getRay(Float(0.5), Float(0.5), lambdas).getDirection(), Vector<Float, 3>(0, 0, -1));
            expectNear(camera.getRay(0, Float(0.5), lambdas).getDirection(), Vector<Float, 3>(0, 0, 1));
            expectNear(camera.getRay(Float(0.25), Float(0.5), lambdas).getDirection(), Vector<Float, 3>(-1, 0, 0));
            expectNear(camera.getRay(Float(0.75), Float(0.5), lambdas).getDirection(), Vector<Float, 3>(1, 0, 0));
            expectNear(camera.getRay(Float(0.5), 0, lambdas).getDirection(), Vector<Float, 3>(0, 1, 0));
            expectNear(camera.getRay(Float(0.5), 1, lambdas).getDirection(), Vector<Float, 3>(0, -1, 0));
        }

        TEST_F(CameraTest, DefaultCameraRayStartsAtOrigin) {
            PerspectiveCamera camera;

            EXPECT_NEAR(camera.getRay(Float(0.5), Float(0.5), SampledSpectrum<Float>(550)).getOrigin().length(), 0, tolerances::STANDARD);
        }

        TEST_F(CameraTest, WorldToCameraAlignsAxesWithView) {
            Vector<Float, 3> position(1, 2, 3);

            CameraPointer * cameras = allocator.allocate<CameraPointer>(2);

            cameras[0] = allocator.make(PerspectiveCamera(nullptr, position, Vector<Float, 3>(1, 2, -2), Vector<Float, 3>(0, 1, 0), Float(0.9), 1));
            cameras[1] = allocator.make(OrthographicCamera(nullptr, position, Vector<Float, 3>(1, 2, -2), Vector<Float, 3>(0, 1, 0), 2, 1));

            for (int i = 0; i < 2; i++) {
                Vector<Float, 3> point = position + Vector<Float, 3>(2, 3, -5);

                Vector<Float, 4> local = cameras[i].getWorldToCamera() * Vector<Float, 4>(point, 1);

                expectNear(Vector<Float, 3>(local), Vector<Float, 3>(2, 3, 5), tolerances::ACCUMULATED);

                EXPECT_NEAR(local[3], 1, tolerances::STANDARD);
            }
        }

        TEST_F(CameraTest, WorldToCameraSphericalAlignsAxesWithView) {
            Vector<Float, 3> position(1, 2, 3);

            SphericalCamera camera(nullptr, position, Vector<Float, 3>(1, 2, -2), Vector<Float, 3>(0, 1, 0));

            Vector<Float, 4> local = camera.getWorldToCamera() * Vector<Float, 4>(position + Vector<Float, 3>(2, 3, -5), 1);

            expectNear(Vector<Float, 3>(local), Vector<Float, 3>(2, 3, 5), tolerances::ACCUMULATED);
        }

        TEST_F(CameraTest, PerspectiveNDCInvertsRayGeneration) {
            PerspectiveCamera camera(nullptr, Vector<Float, 3>(1, 2, 3), Vector<Float, 3>(-2, 0, 1), Vector<Float, 3>(0, 1, 0), Float(0.9), Float(1.5));

            Matrix<Float, 4> worldToNDC = camera.getWorldToNDC();

            for (Float u = Float(0.1); u < 1; u += Float(0.2))
                for (Float v = Float(0.1); v < 1; v += Float(0.2)) {
                    Vector<Float, 4> ndc = worldToNDC * Vector<Float, 4>(camera.getRay(u, v, SampledSpectrum<Float>(550)).at(3), 1);

                    EXPECT_NEAR(ndc[0] / ndc[3], u, tolerances::ACCUMULATED);
                    EXPECT_NEAR(ndc[1] / ndc[3], v, tolerances::ACCUMULATED);
                }
        }

        TEST_F(CameraTest, OrthographicNDCInvertsRayGeneration) {
            OrthographicCamera camera(nullptr, Vector<Float, 3>(1, 2, 3), Vector<Float, 3>(-2, 0, 1), Vector<Float, 3>(0, 1, 0), 3, Float(1.5));

            Matrix<Float, 4> worldToNDC = camera.getWorldToNDC();

            for (Float u = Float(0.1); u < 1; u += Float(0.2))
                for (Float v = Float(0.1); v < 1; v += Float(0.2)) {
                    Vector<Float, 4> ndc = worldToNDC * Vector<Float, 4>(camera.getRay(u, v, SampledSpectrum<Float>(550)).at(3), 1);

                    EXPECT_NEAR(ndc[0] / ndc[3], u, tolerances::ACCUMULATED);
                    EXPECT_NEAR(ndc[1] / ndc[3], v, tolerances::ACCUMULATED);
                }
        }

        TEST_F(CameraTest, SphericalNDCIsIdentity) {
            SphericalCamera camera(nullptr, Vector<Float, 3>(1, 2, 3), Vector<Float, 3>(1, 2, -2), Vector<Float, 3>(0, 1, 0));

            expectEqual(camera.getWorldToNDC(), Matrix<Float, 4>());
        }

        class FilmTest : public RandomizedTest {};

        TEST_F(FilmTest, DefaultFilmIsEmpty) {
            Film film;

            EXPECT_EQ(film.getWidth(), 0);
            EXPECT_EQ(film.getHeight(), 0);
            EXPECT_EQ(film.getSpace(), ColorSpace::sRGB());
        }

        TEST_F(FilmTest, StoresConfiguration) {
            ColorSpace space(constants::CHROMATICITIES_SRGB);

            Film film(&space, 4, 3, 400, 700, allocator.allocate<Vector<Float, 3>>(12));

            EXPECT_EQ(film.getSpace(), &space);
            EXPECT_EQ(film.getWidth(), 4);
            EXPECT_EQ(film.getHeight(), 3);
            EXPECT_EQ(film.getLambdaMin(), 400);
            EXPECT_EQ(film.getLambdaMax(), 700);
        }

        TEST_F(FilmTest, PixelsStartAtZero) {
            ColorSpace space(constants::CHROMATICITIES_SRGB);

            Film film(&space, 2, 2, 400, 700, allocator.allocate<Vector<Float, 3>>(4));

            for (int i = 0; i < 2; i++)
                for (int j = 0; j < 2; j++) expectEqual(film(i, j), Vector<Float, 3>());
        }

        TEST_F(FilmTest, SampledWavelengthsStayWithinRange) {
            ColorSpace space(constants::CHROMATICITIES_SRGB);

            Float ranges[6][2] = {{360, 830}, {400, 700}, {300, 900}, {500, 1000}, {900, 1000}, {200, 300} };

            for (int r = 0; r < 6; r++) {
                Film film(&space, 1, 1, ranges[r][0], ranges[r][1], allocator.allocate<Vector<Float, 3>>(1));

                for (int i = 0; i < 1000; i++) {
                    SampledSpectrum<Float> lambdas = film.sampleLambdas(state);

                    for (int j = 0; j < constants::HERO_COUNT; j++) {
                        EXPECT_GE(lambdas[j], ranges[r][0]);
                        EXPECT_LE(lambdas[j], ranges[r][1]);
                    }
                }
            }
        }

        TEST_F(FilmTest, RangeOutsideVisibleSpectrumContributesNothingAndStaysFinite) {
            ColorSpace space(constants::CHROMATICITIES_SRGB);

            Float ranges[2][2] = {{900, 1000}, {200, 300} };

            for (int r = 0; r < 2; r++) {
                Film film(&space, 1, 1, ranges[r][0], ranges[r][1], allocator.allocate<Vector<Float, 3>>(1));

                for (int i = 0; i < 100; i++) film.addSample(0, 0, SampledSpectrum<Float>(1), film.sampleLambdas(state));

                Vector<Float, 3> pixel = film(0, 0);

                for (int k = 0; k < 3; k++) EXPECT_EQ(pixel[k], 0);
            }
        }

        TEST_F(FilmTest, SampledWavelengthsAreStratified) {
            ColorSpace space(constants::CHROMATICITIES_SRGB);

            Film film(&space, 1, 1, constants::CIE_LAMBDA_MIN, constants::CIE_LAMBDA_MAX, allocator.allocate<Vector<Float, 3>>(1));

            Float cdfMin = std::tanh(constants::WAVELENGTH_PDF_WIDTH * (constants::CIE_LAMBDA_MIN - constants::WAVELENGTH_PDF_CENTER));
            Float cdfMax = std::tanh(constants::WAVELENGTH_PDF_WIDTH * (constants::CIE_LAMBDA_MAX - constants::WAVELENGTH_PDF_CENTER));

            for (int i = 0; i < 100; i++) {
                SampledSpectrum<Float> lambdas = film.sampleLambdas(state);

                Float quantiles[constants::HERO_COUNT];

                for (int j = 0; j < constants::HERO_COUNT; j++) quantiles[j] = (std::tanh(constants::WAVELENGTH_PDF_WIDTH * (lambdas[j] - constants::WAVELENGTH_PDF_CENTER)) - cdfMin) / (cdfMax - cdfMin);

                std::sort(quantiles, quantiles + constants::HERO_COUNT);

                for (int j = 1; j < constants::HERO_COUNT; j++) EXPECT_NEAR(quantiles[j] - quantiles[j - 1], Float(1) / constants::HERO_COUNT, tolerances::COARSE);
            }
        }

        TEST_F(FilmTest, AddSampleAccumulatesIntoOnePixel) {
            ColorSpace space(constants::CHROMATICITIES_SRGB);

            Film film(&space, 2, 2, 400, 700, allocator.allocate<Vector<Float, 3>>(4));

            SampledSpectrum<Float> lambdas = film.sampleLambdas(state);

            film.addSample(1, 0, SampledSpectrum<Float>(1), lambdas);

            Vector<Float, 3> once = film(1, 0);

            EXPECT_GT(once[1], 0);

            film.addSample(1, 0, SampledSpectrum<Float>(1), lambdas);

            expectNear(film(1, 0), 2 * once);
            expectEqual(film(0, 0), Vector<Float, 3>());
            expectEqual(film(0, 1), Vector<Float, 3>());
            expectEqual(film(1, 1), Vector<Float, 3>());
        }

        TEST_F(FilmTest, AddSampleIsLinearInRadiance) {
            ColorSpace space(constants::CHROMATICITIES_SRGB);

            Film film(&space, 2, 1, 400, 700, allocator.allocate<Vector<Float, 3>>(2));

            SampledSpectrum<Float> lambdas = film.sampleLambdas(state);

            film.addSample(0, 0, SampledSpectrum<Float>(1), lambdas);
            film.addSample(1, 0, SampledSpectrum<Float>(3), lambdas);

            expectNear(film(1, 0), 3 * film(0, 0));
        }

        TEST_F(FilmTest, AddSampleOfZeroRadianceLeavesPixelBlack) {
            ColorSpace space(constants::CHROMATICITIES_SRGB);

            Film film(&space, 1, 1, 400, 700, allocator.allocate<Vector<Float, 3>>(1));

            film.addSample(0, 0, SampledSpectrum<Float>(), film.sampleLambdas(state));

            expectEqual(film(0, 0), Vector<Float, 3>());
        }

        TEST_F(FilmTest, EqualEnergyRadianceHasUnitTristimulus) {
            ColorSpace space(constants::CHROMATICITIES_SRGB);

            Float ranges[2][2] = {{360, 830}, {300, 900} };

            for (int r = 0; r < 2; r++) {
                int pixels = 4000;

                Film film(&space, pixels, 1, ranges[r][0], ranges[r][1], allocator.allocate<Vector<Float, 3>>(pixels));

                for (int i = 0; i < pixels; i++) film.addSample(i, 0, SampledSpectrum<Float>(1), film.sampleLambdas(state));

                for (int k = 0; k < 3; k++) {
                    Float sum = 0;
                    Float sumSquared = 0;

                    for (int i = 0; i < pixels; i++) {
                        Float value = film(i, 0)[k];

                        sum += value;
                        sumSquared += value * value;
                    }

                    Float mean = sum / Float(pixels);
                    Float variance = std::fmax(sumSquared / Float(pixels) - mean * mean, Float(0));

                    EXPECT_NEAR(mean, 1, 5 * std::sqrt(variance / Float(pixels)) + tolerances::COARSE);
                }
            }
        }

        TEST_F(FilmTest, NormalizePixelAveragesSamples) {
            ColorSpace space(constants::CHROMATICITIES_SRGB);

            Film film(&space, 2, 1, 400, 700, allocator.allocate<Vector<Float, 3>>(2));

            SampledSpectrum<Float> lambdas = film.sampleLambdas(state);

            for (int i = 0; i < 4; i++) film.addSample(0, 0, SampledSpectrum<Float>(1), lambdas);

            Vector<Float, 3> total = film(0, 0);

            film.normalizePixel(0, 0, 4);

            expectNear(film(0, 0), total / 4);
        }

        TEST_F(FilmTest, NormalizePixelIgnoresEmptySampleCount) {
            ColorSpace space(constants::CHROMATICITIES_SRGB);

            Film film(&space, 1, 1, 400, 700, allocator.allocate<Vector<Float, 3>>(1));

            film.addSample(0, 0, SampledSpectrum<Float>(1), film.sampleLambdas(state));

            Vector<Float, 3> before = film(0, 0);

            film.normalizePixel(0, 0, 0);

            expectEqual(film(0, 0), before);
        }

        TEST_F(IntegratorTest, DefaultIntegratorIsUnconfigured) {
            Integrator integrator;

            EXPECT_EQ(integrator.getSamples(), 0);
            EXPECT_EQ(integrator.getFilm(), nullptr);
            EXPECT_EQ(integrator.getCamera(), nullptr);
        }

        TEST_F(IntegratorTest, StoresConfiguration) {
            Film * film = makeFilm(2, 2);

            Scene scene;

            Integrator integrator = makeIntegrator(film, &scene, 25);

            EXPECT_EQ(integrator.getSamples(), 25);
            EXPECT_EQ(integrator.getFilm(), film);
            EXPECT_EQ(integrator.getCamera(), &camera);
        }

        TEST_F(IntegratorTest, EmptySceneRendersBlack) {
            Film * film = makeFilm(4, 4);

            Scene scene;

            Integrator integrator = makeIntegrator(film, &scene);

            render(integrator);

            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++) expectEqual((*film)(i, j), Vector<Float, 3>());
        }

        TEST_F(IntegratorTest, UniformEnvironmentRendersItsRadiance) {
            Film * film = makeFilm(8, 8);

            BackgroundPointer backgrounds[1] = {makeConstantBackground(Float(1.5))};

            Scene scene = makeScene({}, {}, backgrounds, 1);

            Integrator integrator = makeIntegrator(film, &scene);

            render(integrator);

            expectUniformLuminance(*film, Float(1.5));
        }

        TEST_F(IntegratorTest, EmissiveEnclosureRendersItsEmission) {
            Film * film = makeFilm(8, 8);

            MaterialPointer emission = allocator.make(EmissiveMaterial(makeSpectrumTexture(2)));

            ObjectPointer * sphere = allocator.allocate<ObjectPointer>(1);

            sphere[0] = allocator.make(Sphere(0, emission, nullptr, nullptr, 10));

            Instance * enclosure = makeInstance(sphere, 1);

            Scene scene = makeScene({enclosure}, {enclosure});

            Integrator integrator = makeIntegrator(film, &scene);

            render(integrator);

            expectUniformLuminance(*film, 2);
        }

        TEST_F(IntegratorTest, ConvexWhiteObjectIsInvisibleInUniformEnvironment) {
            Film * film = makeFilm(8, 8);

            BackgroundPointer backgrounds[1] = {makeConstantBackground(1)};

            MaterialPointer white = allocator.make(DiffuseMaterial(makeSpectrumTexture(1), nullptr));

            ObjectPointer * sphere = allocator.allocate<ObjectPointer>(1);

            sphere[0] = allocator.make(Sphere(0, white, nullptr, nullptr, 1));

            Scene scene = makeScene({makeInstance(sphere, 1)}, {}, backgrounds, 1);

            Integrator integrator = makeIntegrator(film, &scene, 64);

            render(integrator);

            expectUniformLuminance(*film, 1);
        }

        TEST_F(IntegratorTest, BlackObjectBlocksEnvironment) {
            Film * film = makeFilm(1, 1);

            BackgroundPointer backgrounds[1] = {makeConstantBackground(1)};

            MaterialPointer black = allocator.make(DiffuseMaterial(makeSpectrumTexture(0), nullptr));

            ObjectPointer * sphere = allocator.allocate<ObjectPointer>(1);

            sphere[0] = allocator.make(Sphere(0, black, nullptr, nullptr, 4));

            Scene scene = makeScene({makeInstance(sphere, 1)}, {}, backgrounds, 1);

            Integrator integrator = makeIntegrator(film, &scene, 16);

            render(integrator);

            expectEqual((*film)(0, 0), Vector<Float, 3>());
        }

        TEST_F(IntegratorTest, RenderingIsDeterministicForSeed) {
            BackgroundPointer backgrounds[1] = {makeConstantBackground(1)};

            MaterialPointer white = allocator.make(DiffuseMaterial(makeSpectrumTexture(Float(0.5)), nullptr));

            ObjectPointer * sphere = allocator.allocate<ObjectPointer>(1);

            sphere[0] = allocator.make(Sphere(0, white, nullptr, nullptr, 1));

            Scene scene = makeScene({makeInstance(sphere, 1)}, {}, backgrounds, 1);

            Film * first = makeFilm(4, 4);
            Film * second = makeFilm(4, 4);
            Film * other = makeFilm(4, 4);

            Integrator a = makeIntegrator(first, &scene, 4, 4, 7);
            Integrator b = makeIntegrator(second, &scene, 4, 4, 7);
            Integrator c = makeIntegrator(other, &scene, 4, 4, 8);

            render(a);
            render(b);
            render(c);

            int differing = 0;

            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++) {
                    expectEqual((*first)(i, j), (*second)(i, j));

                    if ((*first)(i, j) != (*other)(i, j)) differing++;
                }

            EXPECT_GT(differing, 0);
        }

        TEST_F(IntegratorTest, ConvexGrayObjectReflectsItsAlbedoInUniformEnvironment) {
            camera = PerspectiveCamera(nullptr, Vector<Float, 3>(0, 0, 5), Vector<Float, 3>(0, 0, 0), Vector<Float, 3>(0, 1, 0), Float(0.2), 1);

            Film * film = makeFilm(8, 8);

            BackgroundPointer backgrounds[1] = {makeConstantBackground(1)};

            MaterialPointer gray = allocator.make(DiffuseMaterial(makeSpectrumTexture(Float(0.5)), nullptr));

            ObjectPointer * sphere = allocator.allocate<ObjectPointer>(1);

            sphere[0] = allocator.make(Sphere(0, gray, nullptr, nullptr, 1));

            Scene scene = makeScene({makeInstance(sphere, 1)}, {}, allocator.allocate(backgrounds, 1), 1);

            Integrator integrator = makeIntegrator(film, &scene, 64, 16);

            render(integrator);

            expectUniformLuminance(*film, Float(0.5));
        }

        TEST_F(IntegratorTest, AbsorbingMediumAttenuatesBackgroundByBeerLambert) {
            camera = PerspectiveCamera(nullptr, Vector<Float, 3>(0, 0, 5), Vector<Float, 3>(0, 0, 0), Vector<Float, 3>(0, 1, 0), Float(0.001), 1);

            Film * film = makeFilm(4, 4);

            BackgroundPointer backgrounds[1] = {makeConstantBackground(1)};

            MediumPointer absorber = allocator.make(HomogeneousMedium(makeSpectrum(Float(0.5)), makeSpectrum(0), 0, nullptr));

            ObjectPointer * sphere = allocator.allocate<ObjectPointer>(1);

            sphere[0] = allocator.make(Sphere(0, nullptr, nullptr, absorber, 1));

            Scene scene = makeScene({makeInstance(sphere, 1)}, {}, allocator.allocate(backgrounds, 1), 1);

            Integrator integrator = makeIntegrator(film, &scene, 16);

            render(integrator);

            expectUniformLuminance(*film, std::exp(Float(-1)));
        }

        TEST_F(IntegratorTest, PurelyScatteringMediumConservesEnergyInUniformEnvironment) {
            camera = PerspectiveCamera(nullptr, Vector<Float, 3>(0, 0, 5), Vector<Float, 3>(0, 0, 0), Vector<Float, 3>(0, 1, 0), Float(0.2), 1);

            Film * film = makeFilm(8, 8);

            BackgroundPointer backgrounds[1] = {makeConstantBackground(1)};

            MediumPointer fog = allocator.make(HomogeneousMedium(makeSpectrum(0), makeSpectrum(Float(0.5)), Float(0.3), nullptr));

            ObjectPointer * sphere = allocator.allocate<ObjectPointer>(1);

            sphere[0] = allocator.make(Sphere(0, nullptr, nullptr, fog, 1));

            Scene scene = makeScene({makeInstance(sphere, 1)}, {}, allocator.allocate(backgrounds, 1), 1);

            Integrator integrator = makeIntegrator(film, &scene, 64, 32);

            render(integrator);

            expectUniformLuminance(*film, 1);
        }

        TEST_F(IntegratorTest, AbsorbingAndScatteringMediumDarkensWithinPhysicalBounds) {
            camera = PerspectiveCamera(nullptr, Vector<Float, 3>(0, 0, 5), Vector<Float, 3>(0, 0, 0), Vector<Float, 3>(0, 1, 0), Float(0.001), 1);

            Film * film = makeFilm(8, 8);

            BackgroundPointer backgrounds[1] = {makeConstantBackground(1)};

            Float sigmaA = Float(0.3);
            Float sigmaS = Float(0.4);

            MediumPointer smoke = allocator.make(HomogeneousMedium(makeSpectrum(sigmaA), makeSpectrum(sigmaS), 0, nullptr));

            ObjectPointer * sphere = allocator.allocate<ObjectPointer>(1);

            sphere[0] = allocator.make(Sphere(0, nullptr, nullptr, smoke, 1));

            Scene scene = makeScene({makeInstance(sphere, 1)}, {}, allocator.allocate(backgrounds, 1), 1);

            Integrator integrator = makeIntegrator(film, &scene, 64, 32);

            render(integrator);

            Float sum = 0;

            for (int j = 0; j < 8; j++)
                for (int i = 0; i < 8; i++) sum += (*film)(i, j)[1];

            Float mean = sum / 64;

            EXPECT_GT(mean, std::exp(-(sigmaA + sigmaS) * 2) - tolerances::STATISTICAL);
            EXPECT_LT(mean, 1);
        }

        TEST_F(IntegratorTest, FluorescentMediumNeverCreatesEnergyInUniformEnvironment) {
            camera = PerspectiveCamera(nullptr, Vector<Float, 3>(0, 0, 5), Vector<Float, 3>(0, 0, 0), Vector<Float, 3>(0, 1, 0), Float(0.2), 1);

            Film * film = makeFilm(8, 8);

            BackgroundPointer backgrounds[1] = {makeConstantBackground(1)};

            Fluorophore * fluorophore = allocator.make(Fluorophore(Float(0.2), 1, allocator.make(Float(450)), allocator.make(Float(550)), allocator.make(Float(900)), allocator.make(Float(900)), allocator.make(Float(0)), allocator.make(Float(1))));

            MediumPointer dye = allocator.make(HomogeneousMedium(makeSpectrum(0), makeSpectrum(Float(0.4)), 0, fluorophore));

            ObjectPointer * sphere = allocator.allocate<ObjectPointer>(1);

            sphere[0] = allocator.make(Sphere(0, nullptr, nullptr, dye, 1));

            Scene scene = makeScene({makeInstance(sphere, 1)}, {}, allocator.allocate(backgrounds, 1), 1);

            Integrator integrator = makeIntegrator(film, &scene, 64, 16);

            render(integrator);

            int pixels = 64;

            Float sum = 0;
            Float sumSquared = 0;

            for (int j = 0; j < 8; j++)
                for (int i = 0; i < 8; i++) {
                    Float value = (*film)(i, j)[1];

                    ASSERT_TRUE(std::isfinite(value));

                    sum += value;
                    sumSquared += value * value;
                }

            Float mean = sum / Float(pixels);
            Float variance = std::fmax(sumSquared / Float(pixels) - mean * mean, Float(0));

            EXPECT_GT(mean, 0);
            EXPECT_LT(mean, 1 + 5 * std::sqrt(variance / Float(pixels)) + tolerances::STATISTICAL);
        }

        TEST_F(IntegratorTest, DispersiveGlassSphereConservesEnergyInUniformEnvironment) {
            camera = PerspectiveCamera(nullptr, Vector<Float, 3>(0, 0, 5), Vector<Float, 3>(0, 0, 0), Vector<Float, 3>(0, 1, 0), Float(0.2), 1);

            Film * film = makeFilm(8, 8);

            BackgroundPointer backgrounds[1] = {makeConstantBackground(1)};

            Float lambdas[2] = {400, 700};
            Complex indices[2] = {Complex(Float(1.6)), Complex(Float(1.5))};

            MaterialPointer glass = allocator.make(FresnelMaterial(makeComplexSpectrum(Complex(1)), allocator.make(LinearSpectrum<Complex>(2, allocator.allocate(lambdas, 2), allocator.allocate(indices, 2))), makeScalarTexture(0), makeScalarTexture(0)));

            ObjectPointer * sphere = allocator.allocate<ObjectPointer>(1);

            sphere[0] = allocator.make(Sphere(0, glass, nullptr, nullptr, 1));

            Scene scene = makeScene({makeInstance(sphere, 1)}, {}, allocator.allocate(backgrounds, 1), 1);

            Integrator integrator = makeIntegrator(film, &scene, 64, 32);

            render(integrator);

            expectUniformLuminance(*film, 1);
        }

        TEST_F(IntegratorTest, NonDispersiveGlassSphereConservesEnergyInUniformEnvironment) {
            camera = PerspectiveCamera(nullptr, Vector<Float, 3>(0, 0, 5), Vector<Float, 3>(0, 0, 0), Vector<Float, 3>(0, 1, 0), Float(0.2), 1);

            Film * film = makeFilm(8, 8);

            BackgroundPointer backgrounds[1] = {makeConstantBackground(1)};

            MaterialPointer glass = allocator.make(FresnelMaterial(makeComplexSpectrum(Complex(1)), makeComplexSpectrum(Complex(Float(1.5))), makeScalarTexture(0), makeScalarTexture(0)));

            ObjectPointer * sphere = allocator.allocate<ObjectPointer>(1);

            sphere[0] = allocator.make(Sphere(0, glass, nullptr, nullptr, 1));

            Scene scene = makeScene({makeInstance(sphere, 1)}, {}, allocator.allocate(backgrounds, 1), 1);

            Integrator integrator = makeIntegrator(film, &scene, 64, 32);

            render(integrator);

            expectUniformLuminance(*film, 1);
        }
    }
}