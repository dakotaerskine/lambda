#pragma once

#include "core/platform.h"
#include "core/pointer.h"

namespace lambda {
    class EquirectangularBackground;
    class OctahedralBackground;

    class Random;
    class Ray;

    template <typename T>
    requires (std::is_same_v<T, Float> || std::is_same_v<T, Complex>)
    class SampledSpectrum;

    class SpectrumTexturePointer;

    template <typename T, int N>
    requires ((std::is_arithmetic_v<T> || std::is_same_v<T, Complex>) && N > 0)
    class Vector;

    class BackgroundPointer : public Pointer<EquirectangularBackground, OctahedralBackground> {
        public:
            using Pointer::Pointer;

            void setCDF(Float * conditionalCDF, Float * marginalCDF);

            void setArea(Float radius);

            SpectrumTexturePointer getEmission() const;

            LAMBDA_HOST_DEVICE Float getJacobian(Float y) const;

            LAMBDA_DEVICE Float getPower() const;

            LAMBDA_DEVICE Float getProbabilityDensity(const Vector<Float, 3> & direction) const;

            LAMBDA_DEVICE SampledSpectrum<Float> evaluate(const Ray & r) const;

            LAMBDA_DEVICE Vector<Float, 3> sample(Random & state) const;
    };
}