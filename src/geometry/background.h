#pragma once

#include <cmath>

#include "core/constants.h"
#include "core/platform.h"
#include "geometry/intersection.h"
#include "math/ray.h"
#include "math/spectrum.h"
#include "math/transform.h"
#include "math/vector.h"
#include "pointer/background.h"
#include "shading/texture.h"

namespace lambda {
    class Background {
        public:
            Background() : conditionalCDF(nullptr), marginalCDF(nullptr), area(4 * constants::PI) {}

            Background(SpectrumTexturePointer _emission, const Vector<Float, 3> & rotation) : emission(_emission), conditionalCDF(nullptr), marginalCDF(nullptr), area(4 * constants::PI), transform(Vector<Float, 3>(), rotation, Vector<Float, 3>(1, 1, 1)) {}

            void setCDF(Float * _conditionalCDF, Float * _marginalCDF) {
                conditionalCDF = _conditionalCDF;
                marginalCDF = _marginalCDF;
            }

            void setArea(Float radius) { area = 4 * constants::PI * radius * radius; }

            SpectrumTexturePointer getEmission() const { return emission; }

            LAMBDA_DEVICE Float getPower() const { return area * emission.getAverage(); }

        protected:
            LAMBDA_DEVICE const Transform & getTransform() const { return transform; }

            LAMBDA_DEVICE Float getProbabilityDensity(const Vector<Float, 2> & textureCoordinate, Float jacobian) const {
                int width = emission.getWidth();
                int height = emission.getHeight();

                if (width < 1) width = 1;
                if (height < 1) height = 1;

                int xIndex = int(utils::clamp(textureCoordinate[0] * Float(width), Float(0), Float(width - 1)));
                int yIndex = int(utils::clamp(textureCoordinate[1] * Float(height), Float(0), Float(height - 1)));

                Float marginal = marginalCDF[yIndex];
                Float conditional = conditionalCDF[yIndex * width + xIndex];

                if (yIndex > 0) marginal -= marginalCDF[yIndex - 1];
                if (xIndex > 0) conditional -= conditionalCDF[yIndex * width + xIndex - 1];

                return marginal * conditional * Float(width * height) / std::fmax(jacobian, 2 * constants::PI * constants::PI * constants::GRAZING_COS);
            }

            LAMBDA_DEVICE SampledSpectrum<Float> evaluate(const Ray & r, const Vector<Float, 2> & textureCoordinate) const {
                Intersection intersection;

                Vector<Float, 3> direction = transform.vectorToWorld(r.getDirection());

                intersection.point = direction;
                intersection.normal = direction;
                intersection.tangent = Vector<Float, 3>(-direction[2], 0, direction[0]);

                Float tangentLengthSquared = intersection.tangent.lengthSquared();

                if (tangentLengthSquared <= constants::EPSILON_RELATIVE_SQUARED) intersection.tangent = Vector<Float, 3>(1, 0, 0);
                else intersection.tangent /= std::sqrt(tangentLengthSquared);

                intersection.textureCoordinate = textureCoordinate;

                SampledSpectrum<Float> attenuation;

                for (int i = 0; i < constants::HERO_COUNT; i++) attenuation[i] = emission.evaluate(intersection, r.getLambdas()[i]);

                return attenuation;
            }

            LAMBDA_DEVICE Vector<Float, 2> sampleTextureCoordinate(Random & state) const {
                int width = emission.getWidth();
                int height = emission.getHeight();

                if (width < 1) width = 1;
                if (height < 1) height = 1;

                auto sampleIndex = [&](const Float * cdf, int size) {
                    Float value = utils::randomFloat(state);

                    int left = 0;
                    int right = size - 1;

                    while (left < right) {
                        int mid = left + (right - left) / 2;

                        if (cdf[mid] < value) left = mid + 1;
                        else right = mid;
                    }

                    return left;
                };

                int y = sampleIndex(marginalCDF, height);
                int x = sampleIndex(conditionalCDF + y * width, width);

                return Vector<Float, 2>((Float(x) + utils::randomFloat(state)) / Float(width), (Float(y) + utils::randomFloat(state)) / Float(height));
            }

        private:
            SpectrumTexturePointer emission;
            Float * conditionalCDF, * marginalCDF;
            Float area;
            Transform transform;
    };

    class EquirectangularBackground : public Background {
        public:
            using Background::Background;

            LAMBDA_HOST_DEVICE Float getJacobian(Float y) const { return 2 * constants::PI * constants::PI * std::sin(constants::PI * y); }

            LAMBDA_DEVICE Float getProbabilityDensity(const Vector<Float, 3> & direction) const {
                Vector<Float, 2> textureCoordinate = getTextureCoordinate(getTransform().vectorToWorld(direction));

                return Background::getProbabilityDensity(textureCoordinate, getJacobian(textureCoordinate[1]));
            }

            LAMBDA_DEVICE SampledSpectrum<Float> evaluate(const Ray & r) const { return Background::evaluate(r, getTextureCoordinate(getTransform().vectorToWorld(r.getDirection()))); }

            LAMBDA_DEVICE Vector<Float, 3> sample(Random & state) const {
                Vector<Float, 2> textureCoordinate = sampleTextureCoordinate(state);

                Float phi = textureCoordinate[0] * 2 * constants::PI - constants::PI;
                Float theta = textureCoordinate[1] * constants::PI;

                Float sinTheta = std::sin(theta);

                Vector<Float, 3> direction(sinTheta * std::cos(phi), std::cos(theta), sinTheta * std::sin(phi));

                return getTransform().vectorToLocal(direction);
            }

        private:
            LAMBDA_DEVICE Vector<Float, 2> getTextureCoordinate(const Vector<Float, 3> & direction) const { return Vector<Float, 2>((std::atan2(direction[2], direction[0]) + constants::PI) / (2 * constants::PI), std::acos(utils::clamp(direction[1], Float(-1), Float(1))) / constants::PI); }
    };

    class OctahedralBackground : public Background {
        public:
            using Background::Background;

            LAMBDA_HOST_DEVICE Float getJacobian(Float) const { return 4 * constants::PI; }

            LAMBDA_DEVICE Float getProbabilityDensity(const Vector<Float, 3> & direction) const {
                Vector<Float, 2> textureCoordinate = getTextureCoordinate(getTransform().vectorToWorld(direction));

                return Background::getProbabilityDensity(textureCoordinate, getJacobian(textureCoordinate[1]));
            }

            LAMBDA_DEVICE SampledSpectrum<Float> evaluate(const Ray & r) const { return Background::evaluate(r, getTextureCoordinate(getTransform().vectorToWorld(r.getDirection()))); }

            LAMBDA_DEVICE Vector<Float, 3> sample(Random & state) const {
                Vector<Float, 2> textureCoordinate = sampleTextureCoordinate(state) * 2 - Vector<Float, 2>(1, 1);

                Float sum = std::fabs(textureCoordinate[0]) + std::fabs(textureCoordinate[1]);

                Float r = (sum < 1) ? sum : 2 - sum;

                Vector<Float, 3> direction(0, 1 - r * r, 0);

                if (sum > 1) direction[1] *= -1;

                if (r > constants::GRAZING_COS_SQUARED) {
                    Float delta = std::fabs(textureCoordinate[1]) - std::fabs(textureCoordinate[0]);

                    Float phi = (constants::PI / 4) * (delta / r + 1);

                    Float denominator = r * std::sqrt(std::fmax(2 - r * r, Float(0)));

                    direction[0] = std::copysign(denominator * std::cos(phi), textureCoordinate[0]);
                    direction[2] = std::copysign(denominator * std::sin(phi), textureCoordinate[1]);
                }

                return getTransform().vectorToLocal(direction);
            }

        private:
            LAMBDA_DEVICE Vector<Float, 2> getTextureCoordinate(const Vector<Float, 3> & direction) const {
                Float r = std::sqrt(std::fmax(1 - std::fabs(direction[1]), Float(0)));
                Float denominator = r * std::sqrt(std::fmax(2 - r * r, Float(0)));

                Float cosPhi = r > constants::GRAZING_COS_SQUARED ? direction[0] / denominator : 1;
                Float sinPhi = r > constants::GRAZING_COS_SQUARED ? direction[2] / denominator : 0;

                Float phi = std::atan2(std::fabs(sinPhi), std::fabs(cosPhi));

                Float delta = r * (4 * phi / constants::PI - 1);
                Float sum = (direction[1] > 0) ? r : 2 - r;

                return Vector<Float, 2>(std::copysign((sum - delta) / 2, cosPhi), std::copysign((sum + delta) / 2, sinPhi)) * Float(0.5) + Vector<Float, 2>(Float(0.5));
            }
    };

    inline void BackgroundPointer::setCDF(Float * conditionalCDF, Float * marginalCDF) { dispatchHost([&](auto * background) { background->setCDF(conditionalCDF, marginalCDF); }); }

    inline void BackgroundPointer::setArea(Float radius) { dispatchHost([&](auto * background) { background->setArea(radius); }); }

    inline SpectrumTexturePointer BackgroundPointer::getEmission() const { return dispatchHost([&](auto * background) { return background->getEmission(); }); }

    LAMBDA_HOST_DEVICE inline Float BackgroundPointer::getJacobian(Float y) const { return dispatch([&](auto * background) { return background->getJacobian(y); }); }

    LAMBDA_DEVICE inline Float BackgroundPointer::getPower() const { return dispatchDevice([&](auto * background) { return background->getPower(); }); }

    LAMBDA_DEVICE inline Float BackgroundPointer::getProbabilityDensity(const Vector<Float, 3> & direction) const { return dispatchDevice([&](auto * background) { return background->getProbabilityDensity(direction); }); }

    LAMBDA_DEVICE inline SampledSpectrum<Float> BackgroundPointer::evaluate(const Ray & r) const { return dispatchDevice([&](auto * background) { return background->evaluate(r); }); }

    LAMBDA_DEVICE inline Vector<Float, 3> BackgroundPointer::sample(Random & state) const { return dispatchDevice([&](auto * background) { return background->sample(state); }); }
}