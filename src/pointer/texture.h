#pragma once

#include "core/platform.h"
#include "core/pointer.h"

namespace lambda {
    class ScalarTexturePointer;
    class SpectrumTexturePointer;

    template <typename T>
    requires (std::is_same_v<T, ScalarTexturePointer> || std::is_same_v<T, SpectrumTexturePointer>)
    class ScaleTexture;

    template <typename T>
    requires (std::is_same_v<T, ScalarTexturePointer> || std::is_same_v<T, SpectrumTexturePointer>)
    class MixTexture;

    template <typename T>
    requires (std::is_same_v<T, ScalarTexturePointer> || std::is_same_v<T, SpectrumTexturePointer>)
    class CheckerTexture;

    template <int N>
    requires (N == 1 || N == 3)
    class ImageTexture;

    class ConstantScalarTexture;
    class PerlinScalarTexture;
    class WorleyScalarTexture;
    class ConstantSpectrumTexture;
    class ScalarSpectrumTexture;

    class Intersection;
    class ScalarTexturePointer : public Pointer<ConstantScalarTexture, ScaleTexture<ScalarTexturePointer>, MixTexture<ScalarTexturePointer>, CheckerTexture<ScalarTexturePointer>, PerlinScalarTexture, WorleyScalarTexture, ImageTexture<1>> {
        public:
            using Pointer::Pointer;

            Float getMin() const;

            Float getMax() const;

            Float getAverage(int x, int y) const;

            LAMBDA_HOST_DEVICE int getWidth() const;

            LAMBDA_HOST_DEVICE int getHeight() const;

            LAMBDA_HOST_DEVICE Float getAverage() const;

            LAMBDA_DEVICE_NOINLINE Float evaluate(const Intersection & intersection) const;
    };

    class SpectrumTexturePointer : public Pointer<ConstantSpectrumTexture, ScalarSpectrumTexture, ScaleTexture<SpectrumTexturePointer>, MixTexture<SpectrumTexturePointer>, CheckerTexture<SpectrumTexturePointer>, ImageTexture<3>> {
        public:
            using Pointer::Pointer;

            Float getMin() const;

            Float getMax() const;

            Float getAverage(int x, int y) const;

            LAMBDA_HOST_DEVICE int getWidth() const;

            LAMBDA_HOST_DEVICE int getHeight() const;

            LAMBDA_HOST_DEVICE Float getAverage() const;

            LAMBDA_DEVICE_NOINLINE Float evaluate(const Intersection & intersection, Float lambda) const;
    };
}