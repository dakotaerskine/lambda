#pragma once

#include <atomic>
#include <cmath>

#include <omp.h>

#include "core/constants.h"
#include "core/platform.h"
#include "geometry/background.h"
#include "geometry/bvh.h"
#include "geometry/instance.h"
#include "geometry/intersection.h"
#include "geometry/object.h"
#include "geometry/scene.h"
#include "math/random.h"
#include "math/ray.h"
#include "math/spectrum.h"
#include "math/vector.h"
#include "render/camera.h"
#include "render/film.h"
#include "shading/material.h"
#include "shading/medium.h"

namespace lambda {
    class Integrator {
        public:
            Integrator() : samples(0), sqrtSamples(0), depth(0), seed(0), scene(nullptr), camera(nullptr), film(nullptr) {}

            Integrator(int _samples, int _depth, uint64_t _seed, Film * _film) : samples(_samples), sqrtSamples(int(std::lround(std::sqrt(_samples)))), depth(_depth), seed(_seed), scene(nullptr), camera(nullptr), film(_film) {}

            void setScene(Scene * s) { scene = s; }

            void setCamera(CameraPointer c) { camera = c; }

            int getSamples() const { return samples; }

            CameraPointer getCamera() const { return camera; }

            const Film * getFilm() const { return film; }

            LAMBDA_DEVICE void renderImage(int * completed) {
                #pragma omp parallel for schedule(guided)
                for (int py = 0; py < film->getHeight(); py++)
                    for (int px = 0; px < film->getWidth(); px++) {
                        Random state(seed, py * film->getWidth() + px);

                        renderPixel(px, py, state);

                        std::atomic_ref<int>(*completed).fetch_add(1, std::memory_order_relaxed);
                    }
            }

        private:
            int samples, sqrtSamples, depth;
            uint64_t seed;
            Scene * scene;
            CameraPointer camera;
            Film * film;

            LAMBDA_DEVICE void renderPixel(int px, int py, Random & state) {
                Float invSqrtSamples = 1 / Float(sqrtSamples);
                Float invWidth = 1 / Float(film->getWidth());
                Float invHeight = 1 / Float(film->getHeight());

                for (int i = 0; i < sqrtSamples; i++)
                    for (int j = 0; j < sqrtSamples; j++) {
                        Float u = (Float(px) + (Float(i) + utils::randomFloat(state)) * invSqrtSamples) * invWidth;
                        Float v = (Float(py) + (Float(j) + utils::randomFloat(state)) * invSqrtSamples) * invHeight;

                        Ray ray = camera.getRay(u, v, film->sampleLambdas(state));

                        SampledSpectrum<Float> radiance = trace(ray, state);

                        bool isFinite = true;

                        for (int k = 0; k < constants::HERO_COUNT; k++)
                            if (!std::isfinite(radiance[k])) isFinite = false;

                        if (isFinite) film->addSample(px, py, radiance, ray.getLambdas());
                    }

                film->normalizePixel(px, py, sqrtSamples * sqrtSamples);
            }

            LAMBDA_DEVICE SampledSpectrum<Float> trace(Ray r, Random & state) const {
                SampledSpectrum<Float> radiance;
                SampledSpectrum<Float> throughput(1);
                SampledSpectrum<Float> unidirectionalDensity(1);
                SampledSpectrum<Float> lightSamplingDensity;

                Float throughputScale = 1;

                bool collapsed = false;

                Vector<Float, 3> scatterPoint;

                Float totalPower = scene->getTotalPower();

                for (int i = 0; i <= depth; i++) {
                    Intersection intersection;

                    const Instance * instance = nullptr;
                    int objectIndex = -1;

                    MaterialPointer material = nullptr;
                    MediumPointer medium0 = nullptr;
                    MediumPointer medium1 = nullptr;

                    bool hitSurface = false;

                    while (!material && intersection.isSurface) {
                        intersection = Intersection();

                        hitSurface = scene->hit(intersection, r);

                        if (r.getMedium()) {
                            SampledSpectrum<Float> distanceDensity, attenuation = r.getMedium().sampleDistance(intersection, r, distanceDensity, collapsed, state);

                            if (attenuation.max() <= 0 || !(distanceDensity[0] > 0)) return radiance;

                            throughput *= attenuation;

                            distanceDensity /= distanceDensity[0];

                            unidirectionalDensity *= distanceDensity;
                            lightSamplingDensity *= distanceDensity;
                        }

                        instance = intersection.instance;
                        objectIndex = intersection.index;

                        material = nullptr;
                        medium0 = nullptr;
                        medium1 = nullptr;

                        if (instance) {
                            material = instance->getMaterial(objectIndex);
                            medium0 = intersection.frontFacing ? instance->getMedium0(objectIndex) : instance->getMedium1(objectIndex);
                            medium1 = intersection.frontFacing ? instance->getMedium1(objectIndex) : instance->getMedium0(objectIndex);
                        }

                        if (intersection.isSurface) {
                            if (!hitSurface) break;

                            if (!material) r = Ray(intersection.transformedPoint - intersection.geometricNormal * intersection.pointError, r.getDirection(), r.getLambdas(), dot(intersection.transformedNormal, r.getDirection()) >= constants::GRAZING_COS ? medium0 : medium1);
                        }
                    }

                    const EmissiveMaterial * emissiveMaterial = cast<EmissiveMaterial>(material);

                    if ((!hitSurface && intersection.isSurface) || emissiveMaterial) {
                        SampledSpectrum<Float> combinedDensity = unidirectionalDensity;

                        if (totalPower > 0) {
                            lightSamplingDensity *= scene->lightProbabilityDensity(instance, objectIndex, scatterPoint, r.getDirection());

                            combinedDensity += lightSamplingDensity;
                        }

                        Float denominator = combinedDensity.average();

                        if (denominator <= 0) break;

                        SampledSpectrum<Float> emission;

                        if (emissiveMaterial) emission = emissiveMaterial->evaluate(intersection, r, collapsed);
                        else
                            for (int j = 0; j < scene->getNumBackgrounds(); j++) emission += scene->getBackground(j)->evaluate(r);

                        radiance += throughput * emission / denominator;

                        break;
                    }

                    radiance += throughput * directLighting(intersection, r, unidirectionalDensity, collapsed, i == depth, state);

                    if (i == depth) break;

                    bool previousCollapsed = collapsed;

                    Float radianceScale = 1;

                    SampledSpectrum<Float> scatterDensity, attenuation = intersection.isSurface ? material.sample(intersection, r, medium1, scatterDensity, radianceScale, collapsed, state) : r.getMedium().sample(intersection, r, scatterDensity, collapsed, state);

                    throughputScale /= radianceScale;

                    if (attenuation.max() <= 0 || !(scatterDensity[0] > 0)) break;

                    if (!previousCollapsed && collapsed) {
                        unidirectionalDensity = SampledSpectrum<Float>();
                        unidirectionalDensity[0] = 1;
                    }

                    lightSamplingDensity = (!intersection.isSurface || (dot(intersection.transformedNormal, r.getDirection()) > constants::GRAZING_COS && !material.isSpecular(intersection))) ? unidirectionalDensity / scatterDensity[0] : SampledSpectrum<Float>();
                    unidirectionalDensity *= scatterDensity / scatterDensity[0];

                    scatterPoint = intersection.transformedPoint;

                    throughput *= attenuation;

                    if (!(r.getDirection().lengthSquared() > 0)) break;

                    if (i >= constants::RR_START_DEPTH) {
                        Float beta = (throughput * throughputScale / unidirectionalDensity.average()).max();

                        if (beta < 1) {
                            Float q = std::fmax(beta, Float(0.05));

                            if (utils::randomFloat(state) >= q) break;

                            throughput /= q;
                        }
                    }
                }

                return radiance;
            }

            LAMBDA_DEVICE SampledSpectrum<Float> directLighting(const Intersection & intersection, const Ray & r, const SampledSpectrum<Float> & unidirectionalDensity, bool collapsed, bool last, Random & state) const {
                MaterialPointer material = intersection.isSurface ? intersection.instance->getMaterial(intersection.index) : nullptr;

                if ((!intersection.isSurface || (material && !material.isSpecular(intersection))) && scene->getTotalPower() > 0) {
                    const Instance * lightInstance = nullptr;
                    int lightObjectIndex;

                    Float lightDensity;

                    Vector<Float, 3> lightDirection = scene->sampleLight(intersection.transformedPoint, lightDensity, lightInstance, lightObjectIndex, state);

                    SampledSpectrum<Float> shadowLambdas = r.getLambdas();
                    SampledSpectrum<Float> shiftDensity(1);

                    if (intersection.isSurface) shadowLambdas = material.sampleLambdas(intersection, shadowLambdas, shiftDensity, collapsed, state);
                    else shadowLambdas = r.getMedium().sampleLambdas(shadowLambdas, shiftDensity, collapsed, state);

                    Ray shadowRay(intersection.transformedPoint + intersection.geometricNormal * intersection.pointError, lightDirection, shadowLambdas, r.getMedium());

                    Intersection shadowIntersection;

                    Float cosTheta = intersection.isSurface ? dot(intersection.transformedNormal, lightDirection) : 1;

                    if (lightDensity > 0 && cosTheta > 0 && !scene->hit(shadowIntersection, shadowRay, lightInstance, lightObjectIndex)) {
                        SampledSpectrum<Float> emission;

                        if (lightInstance) emission = cast<EmissiveMaterial>(lightInstance->getMaterial(lightObjectIndex))->evaluate(shadowIntersection, shadowRay, collapsed);
                        else
                            for (int i = 0; i < scene->getNumBackgrounds(); i++) emission += scene->getBackground(i)->evaluate(shadowRay);

                        SampledSpectrum<Float> scatterToLightDensity, attenuation = !intersection.isSurface ? r.getMedium().evaluate(r, shadowRay, scatterToLightDensity, collapsed) : material.evaluate(intersection, r, shadowRay, scatterToLightDensity, collapsed);

                        for (int i = 0; i < constants::HERO_COUNT; i++)
                            if (!(shiftDensity[i] > 0)) return SampledSpectrum<Float>();

                        attenuation /= shiftDensity;

                        SampledSpectrum<Float> transmittance = SampledSpectrum<Float>(1);

                        const Instance * interfaceInstance = nullptr;
                        int interfaceObjectIndex;

                        do {
                            shadowIntersection = Intersection();

                            bool hit = scene->hit(shadowIntersection, shadowRay);

                            if (!hit) shadowIntersection.t = constants::MAX;

                            SampledSpectrum<Float> mediumTransmittance = shadowRay.getMedium() ? shadowRay.getMedium().transmittance(shadowIntersection, shadowRay, collapsed) : SampledSpectrum<Float>(1);

                            if (utils::randomFloat(state) >= mediumTransmittance[0]) {
                                transmittance = SampledSpectrum<Float>();

                                break;
                            }

                            transmittance *= mediumTransmittance / mediumTransmittance[0];

                            interfaceInstance = shadowIntersection.instance;

                            if (!interfaceInstance) break;

                            interfaceObjectIndex = shadowIntersection.index;

                            shadowRay = Ray(shadowIntersection.transformedPoint - shadowIntersection.geometricNormal * shadowIntersection.pointError, lightDirection, shadowLambdas, shadowIntersection.frontFacing ? interfaceInstance->getMedium1(interfaceObjectIndex) : interfaceInstance->getMedium0(interfaceObjectIndex));
                        } while (!interfaceInstance->getMaterial(interfaceObjectIndex));

                        if (transmittance.max() > 0) {
                            SampledSpectrum<Float> directLightingDensity = lightDensity;

                            if (!last) directLightingDensity += scatterToLightDensity;

                            directLightingDensity *= unidirectionalDensity * transmittance;

                            Float denominator = directLightingDensity.average();

                            if (denominator > 0) return attenuation * transmittance * cosTheta * emission / denominator;
                        }
                    }
                }

                return 0;
            }

            friend LAMBDA_GLOBAL void renderKernel(Integrator * integrator, int * completed);
    };
}