#pragma once

#include "core/platform.h"
#include "core/pointer.h"

namespace lambda {
    class PerspectiveCamera;
    class OrthographicCamera;
    class SphericalCamera;

    template <typename T, int N>
    requires ((std::is_arithmetic_v<T> || std::is_same_v<T, Complex>) && N > 0)
    class Matrix;

    class Ray;

    template <typename T>
    requires (std::is_same_v<T, Float> || std::is_same_v<T, Complex>)
    class SampledSpectrum;

    class CameraPointer : public Pointer<PerspectiveCamera, OrthographicCamera, SphericalCamera> {
        public:
            using Pointer::Pointer;

            Matrix<Float, 4> getWorldToCamera() const;

            Matrix<Float, 4> getWorldToNDC() const;

            LAMBDA_DEVICE Ray getRay(Float u, Float v, const SampledSpectrum<Float> & lambdas) const;
    };
}