#pragma once

#include <cmath>

#include "core/color.h"
#include "core/constants.h"
#include "core/platform.h"
#include "core/utils.h"
#include "math/vector.h"

namespace lambda {
    template <int N>
    requires (N == 1 || N == 3)
    class Image {
        public:
            Image() : space(nullptr), width(0), height(0), pixels(nullptr) {}

            Image(int _width, int _height, Vector<Float, N> * _pixels) requires (N == 1) : space(nullptr), width(_width), height(_height), pixels(_pixels) {}

            Image(const ColorSpace * _space, int _width, int _height, Vector<Float, N> * _pixels) requires (N == 3) : space(_space), width(_width), height(_height), pixels(_pixels) {}

            int getWidth() const { return width; }

            int getHeight() const { return height; }

            Float getMin() const {
                Float minimum = constants::MAX;

                for (int j = 0; j < height; j++)
                    for (int i = 0; i < width; i++)
                        for (int k = 0; k < N; k++) minimum = std::fmin(minimum, pixels[j * width + i][k]);

                if constexpr (N == 3) minimum = std::fmax(minimum, Float(0));

                return minimum;
            }

            Float getMax() const {
                Float maximum = -constants::MAX;

                for (int j = 0; j < height; j++)
                    for (int i = 0; i < width; i++)
                        for (int k = 0; k < N; k++) maximum = std::fmax(maximum, pixels[j * width + i][k]);

                if constexpr (N == 3) maximum = std::fmax(maximum, Float(0));

                return maximum;
            }

            Float getAverage() const {
                Float average = 0;

                for (int j = 0; j < height; j++) {
                    Float rowSum = 0;

                    for (int i = 0; i < width; i++)
                        for (int k = 0; k < N; k++) rowSum += pixels[j * width + i][k];

                    average += rowSum / Float(height);
                }

                average /= Float(width * N);

                if constexpr (N == 3) average = std::fmax(average, Float(0));

                return average;
            }

            Float getAverage(int i, int j) const {
                Float average = 0;

                for (int k = 0; k < N; k++) average += pixels[j * width + i][k];

                average /= Float(N);

                if constexpr (N == 3) average = std::fmax(average, Float(0));

                return average;
            }

            LAMBDA_DEVICE Float evaluate(Float u, Float v) const requires (N == 1) { return interpolate(u, v)[0]; }

            LAMBDA_DEVICE Float evaluate(Float u, Float v, Float lambda) const requires (N == 3) {
                Vector<Float, 3> pixel = interpolate(u, v);

                Float upsamplingScale = std::fmax(pixel[0], std::fmax(pixel[1], pixel[2]));

                if (upsamplingScale <= 1) upsamplingScale = 1;
                else pixel /= upsamplingScale;

                Vector<Float, 3> coefficients = space->upsample(pixel);

                return utils::sigmoid((coefficients[0] * lambda + coefficients[1]) * lambda + coefficients[2]) * upsamplingScale;
            }

        private:
            const ColorSpace * space;
            int width, height;
            Vector<Float, N> * pixels;

            LAMBDA_DEVICE Vector<Float, N> interpolate(Float u, Float v) const {
                Float x = u * Float(width) - Float(0.5);
                Float y = v * Float(height) - Float(0.5);

                int x0 = int(std::floor(x));
                int y0 = int(std::floor(y));

                int x1 = x0 + 1;
                int y1 = y0 + 1;

                Float tx = x - Float(x0);
                Float ty = y - Float(y0);

                x0 = ((x0 % width) + width) % width;
                x1 = ((x1 % width) + width) % width;

                y1 = utils::clamp(y1, 0, height - 1);
                y0 = utils::clamp(y0, 0, height - 1);

                return utils::interpolate(utils::interpolate(pixels[y0 * width + x0], pixels[y0 * width + x1], tx), utils::interpolate(pixels[y1 * width + x0], pixels[y1 * width + x1], tx), ty);
            }
    };
}