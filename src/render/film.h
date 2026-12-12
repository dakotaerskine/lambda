#pragma once

#include "core/color.h"
#include "core/constants.h"
#include "core/platform.h"
#include "core/utils.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/spectrum.h"
#include "math/vector.h"

namespace lambda {
    class Film {
        public:
            Film() : space(ColorSpace::sRGB()), width(0), height(0), lambdaMin(0), lambdaMax(0), visibleMin(0), visibleMax(0), visibleWeight(0), wavelengthCDFMin(0), wavelengthCDFMax(0), pixels(nullptr) {}

            Film(const ColorSpace * _space, int _width, int _height, Float _lambdaMin, Float _lambdaMax, Vector<Float, 3> * _pixels) : space(_space), width(_width), height(_height), lambdaMin(_lambdaMin), lambdaMax(_lambdaMax), visibleMin(std::fmax(_lambdaMin, Float(constants::CIE_LAMBDA_MIN))), visibleMax(std::fmax(std::fmin(_lambdaMax, Float(constants::CIE_LAMBDA_MAX)), std::fmax(_lambdaMin, Float(constants::CIE_LAMBDA_MIN)))), pixels(_pixels) {
                visibleWeight = std::fmax(visibleMax - visibleMin, Float(0)) / (_lambdaMax - _lambdaMin);

                wavelengthCDFMin = std::tanh(constants::WAVELENGTH_PDF_WIDTH * (visibleMin - constants::WAVELENGTH_PDF_CENTER));
                wavelengthCDFMax = std::tanh(constants::WAVELENGTH_PDF_WIDTH * (visibleMax - constants::WAVELENGTH_PDF_CENTER));
            }

            const ColorSpace * getSpace() const { return space; }

            Float getLambdaMin() const { return lambdaMin; }

            Float getLambdaMax() const { return lambdaMax; }

            Vector<Float, 3> & operator()(int i, int j) { return pixels[j * width + i]; }

            const Vector<Float, 3> & operator()(int i, int j) const { return pixels[j * width + i]; }

            LAMBDA_HOST_DEVICE int getWidth() const { return width; }

            LAMBDA_HOST_DEVICE int getHeight() const { return height; }

            LAMBDA_DEVICE SampledSpectrum<Float> sampleLambdas(Random & state) const {
                Float u = utils::randomFloat(state);

                SampledSpectrum<Float> lambdas;

                for (int i = 0; i < constants::HERO_COUNT; i++) {
                    Float v = u + Float(i) / constants::HERO_COUNT;

                    if (v >= 1) v -= 1;

                    if (v < visibleWeight) lambdas[i] = utils::clamp(constants::WAVELENGTH_PDF_CENTER + std::atanh(utils::clamp(utils::interpolate(wavelengthCDFMin, wavelengthCDFMax, v / visibleWeight), -constants::NEXT_AFTER, constants::NEXT_AFTER)) / constants::WAVELENGTH_PDF_WIDTH, std::fmax(lambdaMin, Float(constants::CIE_LAMBDA_MIN)), std::fmin(lambdaMax, Float(constants::CIE_LAMBDA_MAX)));
                    else {
                        lambdas[i] = utils::interpolate(lambdaMin, lambdaMax - (visibleMax - visibleMin), (v - visibleWeight) / (1 - visibleWeight));

                        if (lambdas[i] >= visibleMin) lambdas[i] += visibleMax - visibleMin;
                    }
                }

                return lambdas;
            }

            LAMBDA_DEVICE void addSample(int i, int j, const SampledSpectrum<Float> & radiance, const SampledSpectrum<Float> & lambdas) {
                Vector<Float, 3> channel;

                for (int k = 0; k < constants::HERO_COUNT; k++) {
                    Float probabilityDensity = 0;

                    if (visibleWeight > 0 && lambdas[k] >= visibleMin && lambdas[k] <= visibleMax) {
                        probabilityDensity = 1 / std::cosh(constants::WAVELENGTH_PDF_WIDTH * (lambdas[k] - constants::WAVELENGTH_PDF_CENTER));

                        probabilityDensity *= visibleWeight * probabilityDensity * constants::WAVELENGTH_PDF_WIDTH / (wavelengthCDFMax - wavelengthCDFMin);
                    }
                    else probabilityDensity = (1 - visibleWeight) / ((lambdaMax - lambdaMin) - (visibleMax - visibleMin));

                    int minLambda = int(lambdas[k]);
                    int maxLambda = minLambda + 1;

                    Vector<Float, 3> minChannel = (minLambda >= constants::CIE_LAMBDA_MIN && minLambda <= constants::CIE_LAMBDA_MAX) ? Vector<Float, 3>(constants::CIE_XYZ_1931[minLambda - constants::CIE_LAMBDA_MIN]) : Vector<Float, 3>();
                    Vector<Float, 3> maxChannel = (maxLambda >= constants::CIE_LAMBDA_MIN && maxLambda <= constants::CIE_LAMBDA_MAX) ? Vector<Float, 3>(constants::CIE_XYZ_1931[maxLambda - constants::CIE_LAMBDA_MIN]) : Vector<Float, 3>();

                    channel += utils::interpolate(minChannel, maxChannel, lambdas[k] - Float(minLambda)) * radiance[k] / (constants::HERO_COUNT * probabilityDensity);
                }

                pixels[j * width + i] += channel / constants::CIE_Y_INTEGRAL;
            }

            LAMBDA_DEVICE void normalizePixel(int i, int j, int n) { if (n > 0) pixels[j * width + i] /= Float(n); }

        private:
            const ColorSpace * space;
            int width, height;
            Float lambdaMin, lambdaMax, visibleMin, visibleMax, visibleWeight, wavelengthCDFMin, wavelengthCDFMax;
            Vector<Float, 3> * pixels;
    };
}