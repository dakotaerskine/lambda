#pragma once

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define TINYEXR_IMPLEMENTATION
#define TINYEXR_USE_MINIZ 0
#define TINYEXR_USE_STB_ZLIB 1

#include <cctype>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include <stb/stb_image_write.h>
#include <tinyexr/tinyexr.h>

#include "core/error.h"
#include "core/utils.h"
#include "render/camera.h"
#include "render/film.h"
#include "render/integrator.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/vector.h"

namespace lambda {
    class Writer {
        public:
            Writer() = delete;

            static void writeImage(const std::string & output, const Integrator * integrator, Float duration) {
                if (utils::hasExtension(output, ".exr")) writeEXR(output, integrator, duration);
                else if (utils::hasExtension(output, ".pfm")) writePFM(output, integrator->getFilm());
                else if (utils::hasExtension(output, ".png")) writePNG(output, integrator->getFilm());
                else throw FileError(output, "invalid file extension");
            }

        private:
            static void writePNG(const std::string & output, const Film * film) {
                std::vector<unsigned char> pixels(film->getWidth() * film->getHeight() * 3);

                Random state(0, 0);

                for (int j = 0; j < film->getHeight(); j++)
                    for (int i = 0; i < film->getWidth(); i++) {
                        Vector<Float, 3> color = ColorSpace::sRGB()->toRGB((*film)(i, j));

                        for (int k = 0; k < 3; k++) {
                            Float dither = utils::randomFloat(state) - Float(0.5);

                            pixels[(j * film->getWidth() + i) * 3 + k] = uint8_t(utils::clamp(int(std::round(utils::sRGBEncode(utils::clamp(color[k], Float(0), Float(1))) * 255 + dither)), 0, 255));
                        }
                    }

                if (!stbi_write_png(output.c_str(), film->getWidth(), film->getHeight(), 3, pixels.data(), film->getWidth() * 3)) throw FileError(output, "failed to write file");
            }

            static void writePFM(const std::string & output, const Film * film) {
                std::ofstream outputFile(output, std::ios::binary);

                if (!outputFile.is_open()) throw FileError::failedToOpen(output);

                outputFile << "PF\n" << film->getWidth() << " " << film->getHeight() << "\n-1.0\n";

                for (int j = film->getHeight() - 1; j >= 0; j--)
                    for (int i = 0; i < film->getWidth(); i++) {
                        Vector<float, 3> color = film->getSpace()->toRGB((*film)(i, j));

                        for (int k = 0; k < 3; k++) outputFile.write(reinterpret_cast<const char *>(&color[k]), sizeof(float));
                    }

                outputFile.close();
            }

            static void writeEXR(const std::string & output, const Integrator * integrator, Float duration) {
                const Film * film = integrator->getFilm();

                EXRHeader header;
                InitEXRHeader(&header);

                EXRImage image;
                InitEXRImage(&image);

                image.num_channels = 3;
                image.width = film->getWidth();
                image.height = film->getHeight();

                std::vector<float> images(image.width * image.height * 3);

                for (int j = 0; j < image.height; j++)
                    for (int i = 0; i < image.width; i++) {
                        Vector<float, 3> color = film->getSpace()->toRGB((*film)(i, j));

                        for (int k = 0; k < 3; k++) images[image.width * image.height * k + j * image.width + i] = std::fmin(color[k], float(65504));
                    }

                float * imagePointers[3] = {images.data() + image.width * image.height * 2, images.data() + image.width * image.height, images.data()};

                image.images = reinterpret_cast<unsigned char **>(imagePointers);

                std::vector<EXRChannelInfo> channels(3);

                header.num_channels = 3;
                header.channels = channels.data();

                strncpy(header.channels[0].name, "B", 255);
                strncpy(header.channels[1].name, "G", 255);
                strncpy(header.channels[2].name, "R", 255);

                std::vector<int> pixelTypes(3, TINYEXR_PIXELTYPE_FLOAT);
                std::vector<int> requestedPixelTypes(3, TINYEXR_PIXELTYPE_HALF);

                header.pixel_types = pixelTypes.data();
                header.requested_pixel_types = requestedPixelTypes.data();

                header.compression_type = TINYEXR_COMPRESSIONTYPE_PIZ;

                std::vector<EXRAttribute> customAttributes(8);

                header.num_custom_attributes = 8;
                header.custom_attributes = customAttributes.data();

                std::string software = "Lambda";

                float chromaticities[8];

                for (int i = 0; i < 8; i++) chromaticities[i] = float(film->getSpace()->chromaticity(i));

                float worldToCamera[16];

                Matrix<Float, 4> worldToCameraMatrix = integrator->getCamera().getWorldToCamera();

                for (int i = 0; i < 4; i++)
                    for (int j = 0; j < 4; j++) worldToCamera[i * 4 + j] = float(worldToCameraMatrix(j, i));

                float worldToNDC[16];

                Matrix<Float, 4> worldToNDCMatrix = integrator->getCamera().getWorldToNDC();

                for (int i = 0; i < 4; i++)
                    for (int j = 0; j < 4; j++) worldToNDC[i * 4 + j] = float(worldToNDCMatrix(j, i));

                int samplesPerPixel = integrator->getSamples();
                float renderTimeSeconds = float(duration);
                float lambdaMin = float(film->getLambdaMin());
                float lambdaMax = float(film->getLambdaMax());

                std::vector<unsigned char> bytesVector(std::ssize(software) + sizeof(chromaticities) + sizeof(worldToCamera) + sizeof(worldToNDC) + sizeof(samplesPerPixel) + sizeof(renderTimeSeconds) + sizeof(lambdaMin) + sizeof(lambdaMax));

                unsigned char * bytes = bytesVector.data();

                auto writeAttribute = [&]<typename T>(int index, const std::string & name, const std::string & type, const T * value, int size) {
                    int totalSize = sizeof(T) * size;

                    strncpy(header.custom_attributes[index].name, name.c_str(), 255);
                    strncpy(header.custom_attributes[index].type, type.c_str(), 255);
                    header.custom_attributes[index].size = totalSize;
                    header.custom_attributes[index].value = bytes;
                    memcpy(header.custom_attributes[index].value, value, totalSize);

                    bytes += totalSize;
                };

                writeAttribute(0, "software", "string", software.c_str(), int(std::ssize(software)));
                writeAttribute(1, "chromaticities", "chromaticities", chromaticities, 8);
                writeAttribute(2, "worldToCamera", "m44f", worldToCamera, 16);
                writeAttribute(3, "worldToNDC", "m44f", worldToNDC, 16);
                writeAttribute(4, "samplesPerPixel", "int", &samplesPerPixel, 1);
                writeAttribute(5, "renderTimeSeconds", "float", &renderTimeSeconds, 1);
                writeAttribute(6, "lambdaMin", "float", &lambdaMin, 1);
                writeAttribute(7, "lambdaMax", "float", &lambdaMax, 1);

                const char * error = nullptr;

                if (SaveEXRImageToFile(&image, &header, output.c_str(), &error) != TINYEXR_SUCCESS) {
                    std::string errorMessage = error ? " (" + std::string(error) + ")" : "";

                    FreeEXRErrorMessage(error);

                    throw FileError(output, "failed to open file" + errorMessage);
                }
            }
    };
}