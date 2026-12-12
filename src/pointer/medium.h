#pragma once

#include "core/platform.h"
#include "core/pointer.h"

namespace lambda {
    class HomogeneousMedium;

    class Complex;
    class Intersection;
    class Random;
    class Ray;

    template <typename T>
    requires (std::is_same_v<T, Float> || std::is_same_v<T, Complex>)
    class SampledSpectrum;

    class MediumPointer : public Pointer<HomogeneousMedium> {
        public:
            using Pointer::Pointer;

            LAMBDA_DEVICE SampledSpectrum<Float> sampleLambdas(const SampledSpectrum<Float> & lambdas, SampledSpectrum<Float> & probabilityDensity, bool collapsed, Random & state) const;

            LAMBDA_DEVICE SampledSpectrum<Float> transmittance(const Intersection & intersection, const Ray & r, bool collapsed) const;

            LAMBDA_DEVICE SampledSpectrum<Float> sampleDistance(Intersection & intersection, const Ray & r, SampledSpectrum<Float> & probabilityDensity, bool collapsed, Random & state) const;

            LAMBDA_DEVICE SampledSpectrum<Float> evaluate(const Ray & rIn, const Ray & rOut, SampledSpectrum<Float> & probabilityDensity, bool collapsed) const;

            LAMBDA_DEVICE SampledSpectrum<Float> sample(const Intersection & intersection, Ray & r, SampledSpectrum<Float> & probabilityDensity, bool collapsed, Random & state) const;
    };
}