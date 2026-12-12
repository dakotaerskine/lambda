#pragma once

#include "core/platform.h"
#include "core/pointer.h"

namespace lambda {
    class CoatedMaterial;
    class DiffuseMaterial;
    class EmissiveMaterial;
    class FresnelMaterial;

    class Intersection;
    class MediumPointer;
    class Random;
    class Ray;

    template <typename T>
    requires (std::is_same_v<T, Float> || std::is_same_v<T, Complex>)
    class SampledSpectrum;

    class MaterialPointer : public Pointer<DiffuseMaterial, FresnelMaterial, CoatedMaterial, EmissiveMaterial> {
        public:
            using Pointer::Pointer;

            LAMBDA_DEVICE bool isSpecular(const Intersection & intersection) const;

            LAMBDA_DEVICE SampledSpectrum<Float> sampleLambdas(const Intersection & intersection, const SampledSpectrum<Float> & lambdas, SampledSpectrum<Float> & probabilityDensity, bool collapsed, Random & state) const;

            LAMBDA_DEVICE SampledSpectrum<Float> evaluate(const Intersection & intersection, const Ray & rIn, const Ray & rOut, SampledSpectrum<Float> & probabilityDensity, bool collapsed) const;

            LAMBDA_DEVICE SampledSpectrum<Float> sample(const Intersection & intersection, Ray & r, MediumPointer medium1, SampledSpectrum<Float> & probabilityDensity, Float & radianceScale, bool & collapsed, Random & state) const;
    };
}