#pragma once

#include <cmath>

#include "core/color.h"
#include "core/platform.h"
#include "core/utils.h"
#include "geometry/intersection.h"
#include "math/spectrum.h"
#include "pointer/texture.h"
#include "shading/image.h"

namespace lambda {
    class Texture {
        public:
            Texture() : width(0), height(0), min(0), max(0), average(0) {}

            Texture(int _width, int _height, Float _min, Float _max, Float _average) : width(_width), height(_height), min(_min), max(_max), average(_average) {}

            Float getMin() const { return min; }

            Float getMax() const { return max; }

            LAMBDA_HOST_DEVICE int getWidth() const { return width; }

            LAMBDA_HOST_DEVICE int getHeight() const { return height; }

            LAMBDA_HOST_DEVICE Float getAverage() const { return average; }

        private:
            int width, height;
            Float min, max, average;
    };

    template <typename T>
    requires (std::is_same_v<T, ScalarTexturePointer> || std::is_same_v<T, SpectrumTexturePointer>)
    class ScaleTexture : public Texture {
        public:
            ScaleTexture() {}

            ScaleTexture(T _texture1, T _texture2) : Texture(computeDimension(_texture1.getWidth(), _texture2.getWidth()), computeDimension(_texture1.getHeight(), _texture2.getHeight()), std::fmin(_texture1.getMin() * _texture2.getMin(), std::fmin(_texture1.getMin() * _texture2.getMax(), std::fmin(_texture1.getMax() * _texture2.getMin(), _texture1.getMax() * _texture2.getMax()))), std::fmax(_texture1.getMin() * _texture2.getMin(), std::fmax(_texture1.getMin() * _texture2.getMax(), std::fmax(_texture1.getMax() * _texture2.getMin(), _texture1.getMax() * _texture2.getMax()))), _texture1.getAverage() * _texture2.getAverage()), texture1(_texture1), texture2(_texture2) {}

            using Texture::getAverage;

            Float getAverage(int x, int y) const { return texture1.getAverage(getWidth() != 0 ? x * texture1.getWidth() / getWidth() : x, getHeight() != 0 ? y * texture1.getHeight() / getHeight() : y) * texture2.getAverage(getWidth() != 0 ? x * texture2.getWidth() / getWidth() : x, getHeight() != 0 ? y * texture2.getHeight() / getHeight() : y); }

            LAMBDA_DEVICE_NOINLINE Float evaluate(const Intersection & intersection) const requires (std::is_same_v<T, ScalarTexturePointer>) { return texture1.evaluate(intersection) * texture2.evaluate(intersection); }

            LAMBDA_DEVICE_NOINLINE Float evaluate(const Intersection & intersection, Float lambda) const requires (std::is_same_v<T, SpectrumTexturePointer>) { return texture1.evaluate(intersection, lambda) * texture2.evaluate(intersection, lambda); }

        private:
            T texture1, texture2;

            static int computeDimension(int dimension1, int dimension2) {
                int minDimension = std::min(dimension1, dimension2);
                int maxDimension = std::max(dimension1, dimension2);

                if (dimension1 == 0 || dimension2 == 0) return 0;
                else if (maxDimension % minDimension == 0) return maxDimension;
                else return 0;
            }
    };

    template <typename T>
    requires (std::is_same_v<T, ScalarTexturePointer> || std::is_same_v<T, SpectrumTexturePointer>)
    class MixTexture : public Texture {
        public:
            MixTexture() {}

            MixTexture(T _texture1, T _texture2, ScalarTexturePointer _factor) : Texture(computeDimension(_texture1.getWidth(), _texture2.getWidth(), _factor.getWidth()), computeDimension(_texture1.getHeight(), _texture2.getHeight(), _factor.getHeight()), std::fmin(_texture1.getMin(), _texture2.getMin()), std::fmax(_texture1.getMax(), _texture2.getMax()), utils::interpolate(_texture1.getAverage(), _texture2.getAverage(), _factor.getAverage())), texture1(_texture1), texture2(_texture2), factor(_factor) {}

            using Texture::getAverage;

            Float getAverage(int x, int y) const { return utils::interpolate(texture1.getAverage(getWidth() != 0 ? x * texture1.getWidth() / getWidth() : x, getHeight() != 0 ? y * texture1.getHeight() / getHeight() : y), texture2.getAverage(getWidth() != 0 ? x * texture2.getWidth() / getWidth() : x, getHeight() != 0 ? y * texture2.getHeight() / getHeight() : y), factor.getAverage(getWidth() != 0 ? x * factor.getWidth() / getWidth() : x, getHeight() != 0 ? y * factor.getHeight() / getHeight() : y)); }

            LAMBDA_DEVICE_NOINLINE Float evaluate(const Intersection & intersection) const requires (std::is_same_v<T, ScalarTexturePointer>) { return utils::interpolate(texture1.evaluate(intersection), texture2.evaluate(intersection), factor.evaluate(intersection)); }

            LAMBDA_DEVICE_NOINLINE Float evaluate(const Intersection & intersection, Float lambda) const requires (std::is_same_v<T, SpectrumTexturePointer>) { return utils::interpolate(texture1.evaluate(intersection, lambda), texture2.evaluate(intersection, lambda), factor.evaluate(intersection)); }

        private:
            T texture1, texture2;
            ScalarTexturePointer factor;

            static int computeDimension(int dimension1, int dimension2, int dimension3) {
                int minDimension = std::min(dimension1, std::min(dimension2, dimension3));
                int maxDimension = std::max(dimension1, std::max(dimension2, dimension3));
                int midDimension = dimension1 + dimension2 + dimension3 - minDimension - maxDimension;

                if (dimension1 == 0 || dimension2 == 0 || dimension3 == 0) return 0;
                else if (maxDimension % minDimension == 0 && maxDimension % midDimension == 0) return maxDimension;
                else return 0;
            }
    };

    template <typename T>
    requires (std::is_same_v<T, ScalarTexturePointer> || std::is_same_v<T, SpectrumTexturePointer>)
    class CheckerTexture : public Texture {
        public:
            CheckerTexture() : uScale(1), vScale(1), uOffset(0), vOffset(0) {}

            CheckerTexture(T _texture1, T _texture2, Float _uScale, Float _vScale, Float _uOffset, Float _vOffset) : Texture(0, 0, std::fmin(_texture1.getMin(), _texture2.getMin()), std::fmax(_texture1.getMax(), _texture2.getMax()), Float(0.5) * (_texture1.getAverage() + _texture2.getAverage())), texture1(_texture1), texture2(_texture2), uScale(_uScale), vScale(_vScale), uOffset(_uOffset), vOffset(_vOffset) {}

            using Texture::getAverage;

            Float getAverage(int, int) const { return getAverage(); }

            LAMBDA_DEVICE_NOINLINE Float evaluate(const Intersection & intersection) const requires (std::is_same_v<T, ScalarTexturePointer>) { return getTexture(intersection).evaluate(intersection); }

            LAMBDA_DEVICE_NOINLINE Float evaluate(const Intersection & intersection, Float lambda) const requires (std::is_same_v<T, SpectrumTexturePointer>) { return getTexture(intersection).evaluate(intersection, lambda); }

        private:
            T texture1, texture2;
            Float uScale, vScale, uOffset, vOffset;

            LAMBDA_DEVICE_NOINLINE T getTexture(const Intersection & intersection) const {
                int x = int(std::floor(intersection.textureCoordinate[0] * uScale + uOffset));
                int y = int(std::floor(intersection.textureCoordinate[1] * vScale + vOffset));

                return abs(x + y) % 2 == 0 ? texture1 : texture2;
            }
    };

    template <int N>
    requires (N == 1 || N == 3)
    class ImageTexture : public Texture {
        public:
            ImageTexture() : image(nullptr), uScale(1), vScale(1), uOffset(0), vOffset(0) {}

            ImageTexture(Image<N> * _image, Float _uScale, Float _vScale, Float _uOffset, Float _vOffset) : Texture((_uScale == 1 && _vScale == 1 && _uOffset == 0 && _vOffset == 0) ? _image->getWidth() : 0, (_uScale == 1 && _vScale == 1 && _uOffset == 0 && _vOffset == 0) ? _image->getHeight() : 0, _image->getMin(), _image->getMax(), _image->getAverage()), image(_image), uScale(_uScale), vScale(_vScale), uOffset(_uOffset), vOffset(_vOffset) {}

            using Texture::getAverage;

            Float getAverage(int x, int y) const {
                if (uScale != 1 || vScale != 1 || uOffset != 0 || vOffset != 0) return getAverage();

                x = ((x % image->getWidth()) + image->getWidth()) % image->getWidth();
                y = ((y % image->getHeight()) + image->getHeight()) % image->getHeight();

                return image->getAverage(x, y);
            }

            LAMBDA_DEVICE Float evaluate(const Intersection & intersection) const requires (N == 1) {
                Vector<Float, 2> textureCoordinate = getTextureCoordinate(intersection);

                return image->evaluate(textureCoordinate[0], textureCoordinate[1]);
            }

            LAMBDA_DEVICE Float evaluate(const Intersection & intersection, Float lambda) const requires (N == 3) {
                Vector<Float, 2> textureCoordinate = getTextureCoordinate(intersection);

                return image->evaluate(textureCoordinate[0], textureCoordinate[1], lambda);
            }

        private:
            Image<N> * image;
            Float uScale, vScale, uOffset, vOffset;

            LAMBDA_DEVICE Vector<Float, 2> getTextureCoordinate(const Intersection & intersection) const {
                Vector<Float, 2> textureCoordinate;

                textureCoordinate[0] = intersection.textureCoordinate[0] * uScale + uOffset;
                textureCoordinate[1] = intersection.textureCoordinate[1] * vScale + vOffset;

                textureCoordinate[0] = textureCoordinate[0] - std::floor(textureCoordinate[0]);
                textureCoordinate[1] = utils::clamp(textureCoordinate[1], Float(0), Float(1));

                return textureCoordinate;
            }
    };

    class ConstantScalarTexture : public Texture {
        public:
            ConstantScalarTexture() : value(0) {}

            ConstantScalarTexture(Float _value) : Texture(1, 1, _value, _value, _value), value(_value) {}

            using Texture::getAverage;

            Float getAverage(int, int) const { return value; }

            LAMBDA_DEVICE Float evaluate(const Intersection &) const { return value; }

        private:
            Float value;
    };

    class PerlinScalarTexture : public Texture {
        public:
            PerlinScalarTexture() : frequency(1), roughness(Float(0.5)), octaves(1) {}

            PerlinScalarTexture(Float _frequency, Float _roughness, int _octaves) : Texture(0, 0, 0, 1, 0.5), frequency(_frequency), roughness(_roughness), octaves(_octaves) {}

            using Texture::getAverage;

            Float getAverage(int, int) const { return getAverage(); }

            LAMBDA_DEVICE Float evaluate(const Intersection & intersection) const {
                Float value = 0;
                Float amplitude = 1;
                Float factor = 0;

                Vector<Float, 3> point = intersection.useTransformed ? intersection.transformedPoint : intersection.point;

                point *= frequency;

                for (int i = 0; i < octaves; i++) {
                    value += utils::perlin(point) * amplitude;
                    factor += amplitude;

                    amplitude *= roughness;
                    point *= 2;
                }

                return value / factor;
            }

        private:
            Float frequency, roughness;
            int octaves;
    };

    class WorleyScalarTexture : public Texture {
        public:
            WorleyScalarTexture() : frequency(1), roughness(Float(0.5)), octaves(1) {}

            WorleyScalarTexture(Float _frequency, Float _roughness, int _octaves) : Texture(0, 0, 0, 1, 0.5), frequency(_frequency), roughness(_roughness), octaves(_octaves) {}

            using Texture::getAverage;

            Float getAverage(int, int) const { return getAverage(); }

            LAMBDA_DEVICE Float evaluate(const Intersection & intersection) const {
                Float value = 0;
                Float amplitude = 1;
                Float factor = 0;

                Vector<Float, 3> point = intersection.useTransformed ? intersection.transformedPoint : intersection.point;

                point *= frequency;

                for (int i = 0; i < octaves; i++) {
                    value += utils::worley(point) * amplitude;
                    factor += amplitude;

                    amplitude *= roughness;
                    point *= 2;
                }

                return value / factor;
            }

        private:
            Float frequency, roughness;
            int octaves;
    };

    class ConstantSpectrumTexture : public Texture {
        public:
            ConstantSpectrumTexture() : value(nullptr) {}

            ConstantSpectrumTexture(LinearSpectrum<Float> * _value) : Texture(1, 1, std::fmin(_value->min(), Float(0)), std::fmax(_value->max(), Float(0)), _value->average()), value(_value) {}

            using Texture::getAverage;

            Float getAverage(int, int) const { return getAverage(); }

            LAMBDA_DEVICE Float evaluate(const Intersection &, Float lambda) const { return (*value)[lambda]; }

        private:
            LinearSpectrum<Float> * value;
    };

    class ScalarSpectrumTexture : public Texture {
        public:
            ScalarSpectrumTexture() {}

            ScalarSpectrumTexture(ScalarTexturePointer _texture) : Texture(_texture.getWidth(), _texture.getHeight(), _texture.getMin(), _texture.getMax(), _texture.getAverage()), texture(_texture) {}

            using Texture::getAverage;

            Float getAverage(int x, int y) const { return texture.getAverage(x, y); }

            LAMBDA_DEVICE_NOINLINE Float evaluate(const Intersection & intersection, Float) const { return texture.evaluate(intersection); }

        private:
            ScalarTexturePointer texture;
    };

    inline Float ScalarTexturePointer::getMin() const { return dispatchHost([&](auto * texture) { return texture->getMin(); }); }

    inline Float ScalarTexturePointer::getMax() const { return dispatchHost([&](auto * texture) { return texture->getMax(); }); }

    inline Float ScalarTexturePointer::getAverage(int x, int y) const { return dispatchHost([&](auto * texture) { return texture->getAverage(x, y); }); }

    LAMBDA_HOST_DEVICE inline int ScalarTexturePointer::getWidth() const { return dispatch([&](auto * texture) { return texture->getWidth(); }); }

    LAMBDA_HOST_DEVICE inline int ScalarTexturePointer::getHeight() const { return dispatch([&](auto * texture) { return texture->getHeight(); }); }

    LAMBDA_HOST_DEVICE inline Float ScalarTexturePointer::getAverage() const { return dispatch([&](auto * texture) { return texture->getAverage(); }); }

    LAMBDA_DEVICE_NOINLINE inline Float ScalarTexturePointer::evaluate(const Intersection & intersection) const { return dispatchDevice([&](auto * texture) { return texture->evaluate(intersection); }); }

    inline Float SpectrumTexturePointer::getMin() const { return dispatchHost([&](auto * texture) { return texture->getMin(); }); }

    inline Float SpectrumTexturePointer::getMax() const { return dispatchHost([&](auto * texture) { return texture->getMax(); }); }

    inline Float SpectrumTexturePointer::getAverage(int x, int y) const { return dispatchHost([&](auto * texture) { return texture->getAverage(x, y); }); }

    LAMBDA_HOST_DEVICE inline int SpectrumTexturePointer::getWidth() const { return dispatch([&](auto * texture) { return texture->getWidth(); }); }

    LAMBDA_HOST_DEVICE inline int SpectrumTexturePointer::getHeight() const { return dispatch([&](auto * texture) { return texture->getHeight(); }); }

    LAMBDA_HOST_DEVICE inline Float SpectrumTexturePointer::getAverage() const { return dispatch([&](auto * texture) { return texture->getAverage(); }); }

    LAMBDA_DEVICE_NOINLINE inline Float SpectrumTexturePointer::evaluate(const Intersection & intersection, Float lambda) const { return dispatchDevice([&](auto * texture) { return texture->evaluate(intersection, lambda); }); }
}