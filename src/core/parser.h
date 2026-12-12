#pragma once

#define STB_IMAGE_IMPLEMENTATION
#define TINYEXR_IMPLEMENTATION
#define TINYEXR_USE_MINIZ 0
#define TINYEXR_USE_STB_ZLIB 1

#include <algorithm>
#include <bit>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <memory_resource>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include <stb/stb_image.h>
#include <tinyexr/tinyexr.h>

#include "core/allocator.h"
#include "core/builder.h"
#include "core/color.h"
#include "core/constants.h"
#include "core/error.h"
#include "core/platform.h"
#include "core/utils.h"
#include "geometry/background.h"
#include "geometry/instance.h"
#include "geometry/mesh.h"
#include "geometry/object.h"
#include "math/complex.h"
#include "math/matrix.h"
#include "math/spectrum.h"
#include "math/vector.h"
#include "render/camera.h"
#include "render/film.h"
#include "render/integrator.h"
#include "shading/fluorophore.h"
#include "shading/image.h"
#include "shading/material.h"
#include "shading/medium.h"
#include "shading/texture.h"

namespace lambda {
    class Parser {
        public:
            Parser() = delete;

            static void parseArguments(int argc, char * argv[], std::string & program, std::string & input, std::string & output) {
                if (argc > 0) program = argv[0];

                if (argc != 2 && argc != 3) throw Error("invalid number of arguments");

                input = argv[1];

                if (!utils::hasExtension(input, ".lrd")) throw FileError(input, "invalid file extension");

                if (argc == 3) {
                    output = argv[2];

                    if (!utils::hasExtension(output, ".exr") && !utils::hasExtension(output, ".pfm") && !utils::hasExtension(output, ".png")) throw FileError(output, "invalid file extension");
                } else {
                    output = input;

                    output.erase(std::ssize(output) - 4);

                    output += ".exr";
                }
            }

            static Integrator * parseLRD(const std::string & input, Allocator & allocator) {
                std::ifstream inputFile(input);

                if (!inputFile.is_open()) throw FileError::failedToOpen(input);

                Registry registry;

                Integrator * integrator = nullptr;

                std::string currentObjectName = "";
                std::vector<ObjectPointer> currentObjects;

                std::map<ObjectPointer *, BVHNode<ObjectPointer> *> objectsToNodes;
                std::map<std::pair<ObjectPointer *, bool>, BVHNode<ObjectPointer> *> lightObjectsToNodes;

                std::vector<Instance *> instances, lightInstances;

                std::vector<BackgroundPointer> backgrounds;

                std::string line;

                Stream stream(input);
                Validator validator(stream);

                while (std::getline(inputFile, line)) {
                    stream.load(stripComments(line));

                    if (!stream.hasNext<char>()) continue;

                    std::string command = stream.next<std::string>();

                    if (!integrator) validator.expected("", command, {"Render"});
                    else if (!integrator->getCamera()) validator.expected("", command, {"Background", "Camera", "Instance", "Material", "Medium", "Object", "Texture"});
                    else validator.expected("", command, {"Background", "Instance", "Material", "Medium", "Object", "Texture"});

                    if (command == "Render") {
                        std::string spaceName = stream.next<std::string>("space");

                        validator.expected("space", spaceName, {"srgb", "rec2020", "aces2065-1"});

                        const ColorSpace * space = ColorSpace::get(spaceName);

                        int width = stream.next<int>("width");

                        validator.positive("width", width);

                        int height = stream.next<int>("height");

                        validator.positive("height", height);

                        validator.validate(width <= std::numeric_limits<int>::max() / 3 && height <= (std::numeric_limits<int>::max() / 3) / width, "'width' times 'height' times 3 must be at most " + std::to_string(std::numeric_limits<int>::max()));

                        int samples = stream.next<int>("samples");
                        int sqrtSamples = int(std::lround(std::sqrt(samples)));

                        validator.atLeast("samples", samples, 1);
                        validator.validate(samples == sqrtSamples * sqrtSamples, "'samples' must be a perfect square, got " + std::to_string(samples));

                        int depth = stream.next<int>("depth");

                        validator.nonNegative("depth", depth);

                        Float lambdaMin = stream.next<Float>("lambdaMin");

                        validator.positive("lambdaMin", lambdaMin);

                        Float lambdaMax = stream.next<Float>("lambdaMax");

                        validator.positive("lambdaMax", lambdaMax);
                        validator.validate(lambdaMin < lambdaMax, "'lambdaMin' must be less than 'lambdaMax', got " + std::to_string(lambdaMin) + " and " + std::to_string(lambdaMax));

                        uint64_t seed = stream.next<uint64_t>("seed");

                        integrator = allocator.make(Integrator(samples, depth, seed, allocator.make(Film(space, width, height, lambdaMin, lambdaMax, allocator.allocate<Vector<Float, 3>>(width * height)))));
                    }
                    else if (command == "Texture") {
                        std::string name = stream.next<std::string>("name");

                        validator.notDefined<ScalarTexturePointer>("name", registry, name);
                        validator.notDefined<SpectrumTexturePointer>("name", registry, name);

                        std::string type = stream.next<std::string>("type");

                        validator.expected("type", type, {"scalar", "spectrum"});

                        if (type == "scalar") {
                            ScalarTexturePointer texture;

                            std::string subtype = stream.next<std::string>("subtype");

                            validator.expected("subtype", subtype, {"checker", "constant", "image", "mix", "perlin", "scale", "worley"});

                            if (subtype == "constant") texture = allocator.make(ConstantScalarTexture(stream.next<Float>("value")));
                            else if (subtype == "scale") {
                                ScalarTexturePointer texture1 = parseScalarTexture(allocator, "texture1", stream, registry, validator);
                                ScalarTexturePointer texture2 = parseScalarTexture(allocator, "texture2", stream, registry, validator);

                                texture = allocator.make(ScaleTexture<ScalarTexturePointer>(texture1, texture2));
                            }
                            else if (subtype == "mix") {
                                ScalarTexturePointer texture1 = parseScalarTexture(allocator, "texture1", stream, registry, validator);
                                ScalarTexturePointer texture2 = parseScalarTexture(allocator, "texture2", stream, registry, validator);
                                ScalarTexturePointer factor = parseScalarTexture(allocator, "factor", stream, registry, validator);

                                validator.atLeast("factor", factor.getMin(), Float(0));
                                validator.atMost("factor", factor.getMax(), Float(1));

                                texture = allocator.make(MixTexture<ScalarTexturePointer>(texture1, texture2, factor));
                            }
                            else if (subtype == "checker") {
                                ScalarTexturePointer texture1 = parseScalarTexture(allocator, "texture1", stream, registry, validator);
                                ScalarTexturePointer texture2 = parseScalarTexture(allocator, "texture2", stream, registry, validator);

                                Float uScale = stream.next<Float>("uScale");

                                validator.nonZero("uScale", uScale);

                                Float vScale = stream.next<Float>("vScale");

                                validator.nonZero("vScale", vScale);

                                Float uOffset = stream.next<Float>("uOffset");
                                Float vOffset = stream.next<Float>("vOffset");

                                texture = allocator.make(CheckerTexture<ScalarTexturePointer>(texture1, texture2, uScale, vScale, uOffset, vOffset));
                            }
                            else if (subtype == "perlin" || subtype == "worley") {
                                Float frequency = stream.next<Float>("frequency");

                                validator.nonNegative("frequency", frequency);

                                Float roughness = stream.next<Float>("roughness");

                                validator.inRange("roughness", roughness, Float(0), Float(1));

                                int octaves = stream.next<int>("octaves");

                                validator.atLeast("octaves", octaves, 1);

                                if (subtype == "perlin") texture = allocator.make(PerlinScalarTexture(frequency, roughness, octaves));
                                else if (subtype == "worley") texture = allocator.make(WorleyScalarTexture(frequency, roughness, octaves));
                            }
                            else if (subtype == "image") {
                                std::string file = stream.next<std::string>("file");

                                Image<1> * image = nullptr;

                                if (!registry.has(file, image)) {
                                    const ColorSpace * space = nullptr;
                                    int width, height;

                                    std::vector<Vector<Float, 1>> pixels = parseImageFile<1>(file, space, width, height);

                                    image = allocator.make(Image<1>(width, height, allocator.allocate(pixels.data(), int(std::ssize(pixels)))));

                                    registry.add(file, image);
                                }

                                Float uScale = stream.next<Float>("uScale");

                                validator.nonZero("uScale", uScale);

                                Float vScale = stream.next<Float>("vScale");

                                validator.nonZero("vScale", vScale);

                                Float uOffset = stream.next<Float>("uOffset");
                                Float vOffset = stream.next<Float>("vOffset");

                                texture = allocator.make(ImageTexture<1>(image, uScale, vScale, uOffset, vOffset));
                            }

                            registry.add(name, texture);
                        }
                        else if (type == "spectrum") {
                            SpectrumTexturePointer texture;

                            std::string subtype = stream.next<std::string>("subtype");

                            if (ColorSpace::sRGB()->hasUpsampling() || ColorSpace::Rec2020()->hasUpsampling() || ColorSpace::ACES2065()->hasUpsampling()) validator.expected("subtype", subtype, {"constant", "checker", "image", "mix", "scalar", "scale"});
                            else validator.expected("subtype", subtype, {"constant", "checker", "mix", "scalar", "scale"});

                            if (subtype == "constant") texture = allocator.make(ConstantSpectrumTexture(parseSpectrum<Float>(allocator, "value", stream, registry, validator)));
                            else if (subtype == "scale") {
                                SpectrumTexturePointer texture1 = parseSpectrumTexture(allocator, "texture1", stream, registry, validator);
                                SpectrumTexturePointer texture2 = parseSpectrumTexture(allocator, "texture2", stream, registry, validator);

                                texture = allocator.make(ScaleTexture<SpectrumTexturePointer>(texture1, texture2));
                            }
                            else if (subtype == "scalar") {
                                ScalarTexturePointer scalarTexture = parseScalarTexture(allocator, "texture", stream, registry, validator);

                                texture = allocator.make(ScalarSpectrumTexture(scalarTexture));
                            }
                            else if (subtype == "mix") {
                                SpectrumTexturePointer texture1 = parseSpectrumTexture(allocator, "texture1", stream, registry, validator);
                                SpectrumTexturePointer texture2 = parseSpectrumTexture(allocator, "texture2", stream, registry, validator);
                                ScalarTexturePointer factor = parseScalarTexture(allocator, "factor", stream, registry, validator);

                                validator.atLeast("factor", factor.getMin(), Float(0));
                                validator.atMost("factor", factor.getMax(), Float(1));

                                texture = allocator.make(MixTexture<SpectrumTexturePointer>(texture1, texture2, factor));
                            }
                            else if (subtype == "checker") {
                                SpectrumTexturePointer texture1 = parseSpectrumTexture(allocator, "texture1", stream, registry, validator);
                                SpectrumTexturePointer texture2 = parseSpectrumTexture(allocator, "texture2", stream, registry, validator);

                                Float uScale = stream.next<Float>("uScale");

                                validator.nonZero("uScale", uScale);

                                Float vScale = stream.next<Float>("vScale");

                                validator.nonZero("vScale", vScale);

                                Float uOffset = stream.next<Float>("uOffset");
                                Float vOffset = stream.next<Float>("vOffset");

                                texture = allocator.make(CheckerTexture<SpectrumTexturePointer>(texture1, texture2, uScale, vScale, uOffset, vOffset));
                            }
                            else if (subtype == "image") {
                                std::string file = stream.next<std::string>("file");

                                Image<3> * image = nullptr;

                                if (!registry.has(file, image)) {
                                    const ColorSpace * space = nullptr;
                                    int width, height;

                                    std::vector<Vector<Float, 3>> pixels = parseImageFile<3>(file, space, width, height);

                                    image = allocator.make(Image<3>(space, width, height, allocator.allocate(pixels.data(), int(std::ssize(pixels)))));

                                    registry.add(file, image);
                                }

                                Float uScale = stream.next<Float>("uScale");

                                validator.nonZero("uScale", uScale);

                                Float vScale = stream.next<Float>("vScale");

                                validator.nonZero("vScale", vScale);

                                Float uOffset = stream.next<Float>("uOffset");
                                Float vOffset = stream.next<Float>("vOffset");

                                texture = allocator.make(ImageTexture<3>(image, uScale, vScale, uOffset, vOffset));
                            }

                            registry.add(name, texture);
                        }
                    }
                    else if (command == "Medium") {
                        MediumPointer medium;

                        std::string name = stream.next<std::string>("name");

                        validator.notDefined<MediumPointer>("name", registry, name);

                        std::string type = stream.next<std::string>("type");

                        validator.expected("type", type, {"homogeneous"});

                        if (type == "homogeneous") {
                            LinearSpectrum<Float> * sigmaA = parseSpectrum<Float>(allocator, "sigmaA", stream, registry, validator);

                            validator.nonNegative("sigmaA", sigmaA->min());

                            LinearSpectrum<Float> * sigmaS = parseSpectrum<Float>(allocator, "sigmaS", stream, registry, validator);

                            validator.nonNegative("sigmaS", sigmaS->min());

                            Float g = stream.next<Float>("g");

                            validator.inRangeExclusive("g", g, Float(-1), Float(1));

                            Fluorophore * fluorophore = parseFluorophore(allocator, stream, registry, validator);

                            medium = allocator.make(HomogeneousMedium(sigmaA, sigmaS, g, fluorophore));
                        }

                        registry.add(name, medium);
                    }
                    else if (command == "Material") {
                        MaterialPointer material;

                        std::string name = stream.next<std::string>("name");

                        validator.notDefined<MaterialPointer>("name", registry, name);

                        std::string type = stream.next<std::string>("type");

                        validator.expected("type", type, {"coated", "diffuse", "emissive", "fresnel"});

                        if (type == "diffuse") {
                            SpectrumTexturePointer reflectance = parseSpectrumTexture(allocator, "reflectance", stream, registry, validator);

                            validator.atLeast("reflectance", reflectance.getMin(), Float(0));
                            validator.atMost("reflectance", reflectance.getMax(), Float(1));

                            Fluorophore * fluorophore = parseFluorophore(allocator, stream, registry, validator);

                            if (fluorophore) {
                                Float maxTransfer = reflectance.getMax() + fluorophore->getMaxOutShift();

                                validator.validate(maxTransfer <= 1, "'reflectance' plus fluorescence must not exceed " + std::to_string(Float(1)) + ", got " + std::to_string(maxTransfer));
                            }

                            material = allocator.make(DiffuseMaterial(reflectance, fluorophore));
                        }
                        else if (type == "fresnel") {
                            LinearSpectrum<Complex> * n0 = parseSpectrum<Complex>(allocator, "n0", stream, registry, validator);

                            Complex n0Min = n0->min();

                            validator.positive("n0", n0Min.real());
                            validator.validate(n0Min.imag() >= 0, "'n0' must have a non-negative imaginary component, got " + std::to_string(n0Min.imag()));
                            validator.validate(n0->contains(0) && n0->contains(integrator->getFilm()->getLambdaMax()), "'n0' must be positive, got " + std::to_string(Float(0)));

                            LinearSpectrum<Complex> * n1 = parseSpectrum<Complex>(allocator, "n1", stream, registry, validator);

                            Complex n1Min = n1->min();

                            validator.positive("n1", n1Min.real());
                            validator.validate(n1Min.imag() >= 0, "'n1' must have a non-negative imaginary component, got " + std::to_string(n1Min.imag()));
                            validator.validate(n1->contains(0) && n1->contains(integrator->getFilm()->getLambdaMax()), "'n1' must be positive, got " + std::to_string(Float(0)));

                            ScalarTexturePointer alphaX = parseScalarTexture(allocator, "alphaX", stream, registry, validator);

                            validator.atLeast("alphaX", alphaX.getMin(), Float(0));
                            validator.atMost("alphaX", alphaX.getMax(), Float(1));

                            ScalarTexturePointer alphaY = parseScalarTexture(allocator, "alphaY", stream, registry, validator);

                            validator.atLeast("alphaY", alphaY.getMin(), Float(0));
                            validator.atMost("alphaY", alphaY.getMax(), Float(1));

                            material = allocator.make(FresnelMaterial(n0, n1, alphaX, alphaY));
                        }
                        else if (type == "coated") {
                            std::vector<LinearSpectrum<Complex> *> n = parseArray<LinearSpectrum<Complex> *>(allocator, "n", stream, registry, validator);

                            int numLayers = int(std::ssize(n));

                            validator.validate(numLayers >= 1, "'n' must have at least 1 entry, got " + std::to_string(numLayers));

                            for (int i = 0; i < numLayers; i++) {
                                Complex nMin = n[i]->min();

                                validator.positive("n", nMin.real());
                                validator.validate(nMin.imag() >= 0, "'n' must have a non-negative imaginary component, got " + std::to_string(nMin.imag()));
                                validator.validate(n[i]->contains(0) && n[i]->contains(integrator->getFilm()->getLambdaMax()), "'n' must be positive, got " + std::to_string(Float(0)));
                            }

                            std::vector<ScalarTexturePointer> d = parseArray<ScalarTexturePointer>(allocator, "d", stream, registry, validator);

                            validator.entries("d", d, numLayers);

                            for (int i = 0; i < numLayers; i++) validator.positive("d", d[i].getMin());

                            std::string substrateName = stream.next<std::string>("substrate");

                            MaterialPointer substratePointer;

                            validator.defined("substrate", registry, substrateName, substratePointer);

                            FresnelMaterial * substrate = const_cast<FresnelMaterial *>(cast<FresnelMaterial>(substratePointer));

                            validator.validate(substrate, "'substrate' is not defined");

                            material = allocator.make(CoatedMaterial(numLayers, allocator.allocate(n.data(), numLayers), allocator.allocate(d.data(), numLayers), substrate));
                        }
                        else if (type == "emissive") {
                            SpectrumTexturePointer emission = parseSpectrumTexture(allocator, "emission", stream, registry, validator);

                            validator.nonNegative("emission", emission.getMin());

                            material = allocator.make(EmissiveMaterial(emission));
                        }

                        registry.add(name, material);
                    }
                    else if (command == "Object") {
                        ObjectPointer object;

                        std::string name = stream.next<std::string>("name");

                        if (name != currentObjectName) {
                            validator.notDefined<ObjectPointer>("name", registry, name);

                            if (!currentObjectName.empty()) flushObjects(allocator, registry, currentObjectName, currentObjects);

                            currentObjectName = name;
                        }

                        std::string type = stream.next<std::string>("type");

                        validator.expected("type", type, {"cylinder", "disk", "patch", "sphere", "triangle"});

                        std::string materialName = stream.next<std::string>("material");

                        MaterialPointer material = nullptr;

                        if (materialName != "none") validator.defined("material", registry, materialName, material);

                        std::string medium0Name = stream.next<std::string>("medium0");

                        MediumPointer medium0 = nullptr;

                        if (medium0Name != "none") validator.defined("medium0", registry, medium0Name, medium0);

                        std::string medium1Name = stream.next<std::string>("medium1");

                        MediumPointer medium1 = nullptr;

                        if (medium1Name != "none") validator.defined("medium1", registry, medium1Name, medium1);

                        if (type == "sphere") {
                            Float radius = stream.next<Float>("radius");

                            validator.positive("radius", radius);

                            currentObjects.push_back(allocator.make(Sphere(int(std::ssize(currentObjects)), material, medium0, medium1, radius)));
                        }
                        else if (type == "disk") {
                            Float radius = stream.next<Float>("radius");

                            validator.positive("radius", radius);

                            currentObjects.push_back(allocator.make(Disk(int(std::ssize(currentObjects)), material, medium0, medium1, radius)));
                        }
                        else if (type == "cylinder") {
                            Float radius = stream.next<Float>("radius");

                            validator.positive("radius", radius);

                            Float height = stream.next<Float>("height");

                            validator.positive("height", height);

                            currentObjects.push_back(allocator.make(Cylinder(int(std::ssize(currentObjects)), material, medium0, medium1, radius, height)));
                        }
                        else if (type == "triangle") {
                            Mesh<3> * mesh = parseMesh<3>(allocator, stream, registry, validator);

                            std::vector<Triangle> meshTriangles;

                            for (int i = 0; i < mesh->getNumFaces(); i++) meshTriangles.push_back(Triangle(int(std::ssize(currentObjects)) + i, material, medium0, medium1, mesh, i));

                            Triangle * triangles = allocator.allocate(meshTriangles.data(), int(std::ssize(meshTriangles)));

                            for (int i = 0; i < mesh->getNumFaces(); i++) currentObjects.push_back(triangles + i);
                        }
                        else if (type == "patch") {
                            Mesh<4> * mesh = parseMesh<4>(allocator, stream, registry, validator);

                            std::vector<Patch> meshPatches;

                            for (int i = 0; i < mesh->getNumFaces(); i++) meshPatches.push_back(Patch(int(std::ssize(currentObjects)) + i, material, medium0, medium1, mesh, i));

                            Patch * patches = allocator.allocate(meshPatches.data(), int(std::ssize(meshPatches)));

                            for (int i = 0; i < mesh->getNumFaces(); i++) currentObjects.push_back(patches + i);
                        }
                    }
                    else if (command == "Instance") {
                        std::string objectName = stream.next<std::string>("object");

                        if (objectName == currentObjectName) flushObjects(allocator, registry, currentObjectName, currentObjects);

                        std::pair<ObjectPointer *, int> objectData;

                        validator.defined("object", registry, objectName, objectData);

                        ObjectPointer * object = objectData.first;
                        int count = objectData.second;

                        std::string materialName = stream.next<std::string>("material");

                        MaterialPointer material = nullptr;

                        if (materialName != "none") validator.defined("material", registry, materialName, material);

                        std::string medium0Name = stream.next<std::string>("medium0");

                        MediumPointer medium0 = nullptr;

                        if (medium0Name != "none") validator.defined("medium0", registry, medium0Name, medium0);

                        std::string medium1Name = stream.next<std::string>("medium1");

                        MediumPointer medium1 = nullptr;

                        if (medium1Name != "none") validator.defined("medium1", registry, medium1Name, medium1);

                        Vector<Float, 3> translation = stream.next<Vector<Float, 3>>("translation");
                        Vector<Float, 3> rotation = stream.next<Vector<Float, 3>>("rotation");
                        Vector<Float, 3> scale = stream.next<Vector<Float, 3>>("scale");

                        validator.nonZero("scale", scale[0]);
                        validator.nonZero("scale", scale[1]);
                        validator.nonZero("scale", scale[2]);

                        BVHNode<ObjectPointer> * node = nullptr;
                        BVHNode<ObjectPointer> * lightNode = nullptr;

                        auto nodeIterator = objectsToNodes.find(object);

                        if (nodeIterator != objectsToNodes.end()) node = nodeIterator->second;

                        auto lightNodeIterator = (!material || cast<EmissiveMaterial>(material)) ? lightObjectsToNodes.find(std::make_pair(object, material != nullptr)) : lightObjectsToNodes.end();

                        if (lightNodeIterator != lightObjectsToNodes.end()) lightNode = lightNodeIterator->second;

                        std::vector<ObjectPointer> objects;
                        std::vector<ObjectPointer> lightObjects;

                        for (int i = 0; i < count; i++) {
                            if (!node) objects.push_back(object[i]);

                            MaterialPointer currentMaterial = material ? material : object[i].getMaterial();

                            if (!currentMaterial) continue;

                            if (!lightNode && cast<EmissiveMaterial>(currentMaterial)) lightObjects.push_back(*(object + i));

                            if (scale[0] != scale[1] || scale[1] != scale[2]) validator.validate(!cast<EmissiveMaterial>(currentMaterial), "'scale' must be uniform for emissive objects, got (" + std::to_string(scale[0]) + ", " + std::to_string(scale[1]) + ", " + std::to_string(scale[2]) + ")");
                        }

                        if (!objects.empty()) {
                            std::vector<BVHNode<ObjectPointer>> nodes = Builder::buildBVH<ObjectPointer, false>(allocator.allocate(objects.data(), int(std::ssize(objects))), int(std::ssize(objects)));

                            node = allocator.allocate(nodes.data(), int(std::ssize(nodes)));

                            objectsToNodes[object] = node;
                        }

                        if (!lightObjects.empty()) {
                            std::vector<BVHNode<ObjectPointer>> nodes = Builder::buildBVH<ObjectPointer, true>(allocator.allocate(lightObjects.data(), int(std::ssize(lightObjects))), int(std::ssize(lightObjects)), material != nullptr);

                            lightNode = allocator.allocate(nodes.data(), int(std::ssize(nodes)));

                            lightObjectsToNodes[std::make_pair(object, material != nullptr)] = lightNode;
                        }

                        Instance instance(object, count, node, lightNode, material, medium0, medium1, translation, rotation, scale);

                        instances.push_back(allocator.make(instance));

                        if (lightNode) lightInstances.push_back(instances.back());
                    }
                    else if (command == "Background") {
                        BackgroundPointer background;

                        std::string type = stream.next<std::string>("type");

                        validator.expected("type", type, {"equirectangular", "octahedral"});

                        SpectrumTexturePointer emission = parseSpectrumTexture(allocator, "emission", stream, registry, validator);

                        validator.nonNegative("emission", emission.getMin());

                        Vector<Float, 3> rotation = stream.next<Vector<Float, 3>>("rotation");

                        if (type == "equirectangular") background = allocator.make(EquirectangularBackground(emission, rotation));
                        else if (type == "octahedral") background = allocator.make(OctahedralBackground(emission, rotation));

                        std::vector<Float> conditionalCDF, marginalCDF;

                        Builder::buildCDF(background, conditionalCDF, marginalCDF);

                        background.setCDF(allocator.allocate(conditionalCDF.data(), int(std::ssize(conditionalCDF))), allocator.allocate(marginalCDF.data(), int(std::ssize(marginalCDF))));

                        backgrounds.push_back(background);
                    }
                    else if (command == "Camera") {
                        CameraPointer camera;

                        std::string type = stream.next<std::string>("type");

                        validator.expected("type", type, {"orthographic", "perspective", "spherical"});

                        std::string mediumName = stream.next<std::string>("medium");

                        MediumPointer medium = nullptr;

                        if (mediumName != "none") validator.defined("medium", registry, mediumName, medium);

                        Vector<Float, 3> position = stream.next<Vector<Float, 3>>("position");
                        Vector<Float, 3> lookAt = stream.next<Vector<Float, 3>>("lookAt");

                        validator.nonZero("lookAt' - 'position", (lookAt - position).length());

                        Vector<Float, 3> up = stream.next<Vector<Float, 3>>("up");

                        validator.nonZero("up", up.length());
                        validator.validate(cross(normalize(lookAt - position), normalize(up)).length() > constants::GRAZING_COS, "'lookAt' minus 'position' and 'up' must be non-parallel");

                        if (type == "perspective") {
                            Float fov = stream.next<Float>("fov");

                            validator.inRangeExclusive("fov", fov, Float(0), constants::PI);

                            camera = allocator.make(PerspectiveCamera(medium, position, lookAt, up, fov, Float(integrator->getFilm()->getWidth()) / Float(integrator->getFilm()->getHeight())));
                        }
                        else if (type == "orthographic") {
                            Float height = stream.next<Float>("height");

                            validator.positive("height", height);

                            camera = allocator.make(OrthographicCamera(medium, position, lookAt, up, height, Float(integrator->getFilm()->getWidth()) / Float(integrator->getFilm()->getHeight())));
                        }
                        else if (type == "spherical") camera = allocator.make(SphericalCamera(medium, position, lookAt, up));

                        integrator->setCamera(camera);
                    }

                    validator.unexpected(stream.peek<char>());
                }

                inputFile.close();

                validator.validate(integrator, "expected \"Render\"");
                validator.validate(bool(integrator->getCamera()), "expected \"Camera\"");

                if (backgrounds.empty()) {
                    BackgroundPointer background = allocator.make(EquirectangularBackground(allocator.make(ConstantSpectrumTexture(allocator.make(LinearSpectrum<Float>()))), Vector<Float, 3>()));

                    std::vector<Float> conditionalCDF, marginalCDF;

                    Builder::buildCDF(background, conditionalCDF, marginalCDF);

                    background.setCDF(allocator.allocate(conditionalCDF.data(), int(std::ssize(conditionalCDF))), allocator.allocate(marginalCDF.data(), int(std::ssize(marginalCDF))));

                    backgrounds.push_back(background);
                }

                Float radius = Builder::computeSceneRadius(instances);

                for (int i = 0; i < std::ssize(backgrounds); i++) backgrounds[i].setArea(radius);

                std::vector<BVHNode<Instance *>> nodes = Builder::buildBVH<Instance *, false>(allocator.allocate(instances.data(), int(std::ssize(instances))), int(std::ssize(instances)));
                std::vector<BVHNode<Instance *>> lightNodes = Builder::buildBVH<Instance *, true>(allocator.allocate(lightInstances.data(), int(std::ssize(lightInstances))), int(std::ssize(lightInstances)));

                integrator->setScene(allocator.make(Scene(allocator.allocate(nodes.data(), int(std::ssize(nodes))), allocator.allocate(lightNodes.data(), int(std::ssize(lightNodes))), allocator.allocate(backgrounds.data(), int(std::ssize(backgrounds))), int(std::ssize(backgrounds)))));

                return integrator;
            }

        private:
            class Stream {
                public:
                    Stream(const std::string & _input) : input(_input), lineNumber(0), columnNumber(1) {}

                    void load(const std::string & line) {
                        ss.clear();
                        ss.str(line);

                        lineNumber++;
                        columnNumber = 1;
                    }

                    void setSkipWhitespace(bool skip) {
                        if (skip) ss >> std::skipws;
                        else ss >> std::noskipws;
                    }

                    template <typename T>
                    T next(const std::string & parameter = "") {
                        T value;

                        if (!attemptNext(value, true)) raiseError("'" + parameter + "' is missing or invalid");

                        return value;
                    }

                    template <typename T>
                    T peek() {
                        T value = T();

                        attemptNext(value, false);

                        return value;
                    }

                    template <typename T>
                    bool hasNext() {
                        T value;

                        return attemptNext(value, false);
                    }

                    template <typename T>
                    bool hasNext(const T & expected) {
                        T value;

                        std::streampos current = ss.tellg();

                        bool success = attemptNext(value, true);

                        if (success && value != expected) {
                            ss.clear();
                            ss.seekg(current);

                            success = false;
                        }

                        return success;
                    }

                    [[noreturn]] void raiseError(const std::string & message) const { throw FileError(input, lineNumber, columnNumber, message); }

                private:
                    std::stringstream ss;
                    std::string input;
                    int lineNumber;
                    int columnNumber;

                    template <typename T>
                    bool attemptNext(T & value, bool consumeOnSuccess) {
                        if (ss.flags() & std::ios_base::skipws) ss >> std::ws;

                        if (ss.eof()) ss.clear();

                        std::streampos current = ss.tellg();

                        bool success = tryNext(value);

                        if (!success || !consumeOnSuccess) {
                            ss.clear();
                            ss.seekg(current);
                        }

                        columnNumber = std::max(int(current) + 1, 1);

                        return success;
                    }

                    template <typename T>
                    bool tryNext(T & value) { return bool(ss >> value); }

                    template <typename T>
                    requires (std::is_same_v<T, std::string>)
                    bool tryNext(T & value) {
                        setSkipWhitespace(false);

                        while (true) {
                            int i = ss.peek();

                            if (i == EOF || std::isspace(i) || i == '(' || i == ')' || i == '[' || i == ']') break;

                            char c;

                            if (!tryNext(c)) break;

                            value += c;
                        }

                        setSkipWhitespace(true);

                        return !value.empty();
                    }

                    template <typename T>
                    requires (std::is_same_v<T, Complex>)
                    bool tryNext(T & value) {
                        if (hasNext('i')) value = T(0, 1);
                        else {
                            Float real = 0, imaginary = 0;

                            bool hasReal = hasNext<Float>();

                            if (hasReal && !tryNext(real)) return false;

                            setSkipWhitespace(false);

                            if (hasNext('i')) value = T(0, real);
                            else {
                                if (hasNext('+')) imaginary = 1;
                                else if (hasNext('-')) imaginary = -1;
                                else {
                                    setSkipWhitespace(true);

                                    if (hasReal) {
                                        value = T(real);

                                        return true;
                                    }
                                    else return false;
                                }

                                if (!hasNext('i')) {
                                    Float factor;

                                    if (!tryNext(factor) || !hasNext('i')) {
                                        setSkipWhitespace(true);

                                        return false;
                                    }

                                    imaginary *= factor;
                                }

                                value = Complex(real, imaginary);
                            }
                        }

                        setSkipWhitespace(true);

                        return true;
                    }

                    template <typename T, int N>
                    requires ((std::is_arithmetic_v<T> || std::is_same_v<T, Complex>) && N > 0)
                    bool tryNext(Vector<T, N> & value) {
                        if (!hasNext('(')) return false;

                        for (int i = 0; i < N; i++) if (!tryNext(value[i])) return false;

                        if (!hasNext(')')) return false;

                        return true;
                    }

                    template <typename T>
                    requires (std::is_same_v<T, Float> || std::is_same_v<T, Complex>)
                    bool tryNext(std::map<Float, T> & value) {
                        if (!hasNext('(')) return false;

                        while (hasNext<char>()) {
                            if (hasNext(')')) return true;

                            Float lambda;

                            if (!tryNext(lambda)) return false;
                            if (lambda < 0 || value.contains(lambda) || !tryNext(value[lambda])) return false;
                        }

                        return false;
                    }
            };

            class Registry {
                public:
                    Registry() {}

                    template <typename T>
                    requires (std::is_same_v<T, LinearSpectrum<Float> *> || std::is_same_v<T, LinearSpectrum<Complex> *> || std::is_same_v<T, Image<1> *> || std::is_same_v<T, Image<3> *> || std::is_same_v<T, ScalarTexturePointer> || std::is_same_v<T, SpectrumTexturePointer> || std::is_same_v<T, MediumPointer> || std::is_same_v<T, MaterialPointer> || std::is_same_v<T, std::pair<ObjectPointer *, int>>)
                    void add(const std::string & name, T value) {
                        if constexpr (std::is_same_v<T, LinearSpectrum<Float> *>) spectrumPointers[name] = value;
                        else if constexpr (std::is_same_v<T, LinearSpectrum<Complex> *>) complexSpectrumPointers[name] = value;
                        else if constexpr (std::is_same_v<T, Image<1> *>) scalarImagePointers[name] = value;
                        else if constexpr (std::is_same_v<T, Image<3> *>) spectrumImagePointers[name] = value;
                        else if constexpr (std::is_same_v<T, ScalarTexturePointer>) scalarTexturePointers[name] = value;
                        else if constexpr (std::is_same_v<T, SpectrumTexturePointer>) spectrumTexturePointers[name] = value;
                        else if constexpr (std::is_same_v<T, MediumPointer>) mediumPointers[name] = value;
                        else if constexpr (std::is_same_v<T, MaterialPointer>) materialPointers[name] = value;
                        else if constexpr (std::is_same_v<T, std::pair<ObjectPointer *, int>>) objectPointers[name] = value;
                    }

                    template <typename T>
                    requires (std::is_same_v<T, LinearSpectrum<Float> *> || std::is_same_v<T, LinearSpectrum<Complex> *> || std::is_same_v<T, Image<1> *> || std::is_same_v<T, Image<3> *> || std::is_same_v<T, ScalarTexturePointer> || std::is_same_v<T, SpectrumTexturePointer> || std::is_same_v<T, MediumPointer> || std::is_same_v<T, MaterialPointer> || std::is_same_v<T, ObjectPointer>)
                    bool has(const std::string & name) const {
                        if constexpr (std::is_same_v<T, LinearSpectrum<Float> *>) return spectrumPointers.contains(name);
                        else if constexpr (std::is_same_v<T, LinearSpectrum<Complex> *>) return complexSpectrumPointers.contains(name);
                        else if constexpr (std::is_same_v<T, Image<1> *>) return scalarImagePointers.contains(name);
                        else if constexpr (std::is_same_v<T, Image<3> *>) return spectrumImagePointers.contains(name);
                        else if constexpr (std::is_same_v<T, ScalarTexturePointer>) return scalarTexturePointers.contains(name);
                        else if constexpr (std::is_same_v<T, SpectrumTexturePointer>) return spectrumTexturePointers.contains(name);
                        else if constexpr (std::is_same_v<T, MediumPointer>) return mediumPointers.contains(name);
                        else if constexpr (std::is_same_v<T, MaterialPointer>) return materialPointers.contains(name);
                        else if constexpr (std::is_same_v<T, ObjectPointer>) return objectPointers.contains(name);
                        else return false;
                    }

                    template <typename T>
                    requires (std::is_same_v<T, LinearSpectrum<Float> *> || std::is_same_v<T, LinearSpectrum<Complex> *> || std::is_same_v<T, Image<1> *> || std::is_same_v<T, Image<3> *> || std::is_same_v<T, ScalarTexturePointer> || std::is_same_v<T, SpectrumTexturePointer> || std::is_same_v<T, MediumPointer> || std::is_same_v<T, MaterialPointer> || std::is_same_v<T, std::pair<ObjectPointer *, int>>)
                    bool has(const std::string & name, T & reference) const {
                        if constexpr (std::is_same_v<T, LinearSpectrum<Float> *>) return has(name, reference, spectrumPointers);
                        else if constexpr (std::is_same_v<T, LinearSpectrum<Complex> *>) return has(name, reference, complexSpectrumPointers);
                        else if constexpr (std::is_same_v<T, Image<1> *>) return has(name, reference, scalarImagePointers);
                        else if constexpr (std::is_same_v<T, Image<3> *>) return has(name, reference, spectrumImagePointers);
                        else if constexpr (std::is_same_v<T, ScalarTexturePointer>) return has(name, reference, scalarTexturePointers);
                        else if constexpr (std::is_same_v<T, SpectrumTexturePointer>) return has(name, reference, spectrumTexturePointers);
                        else if constexpr (std::is_same_v<T, MediumPointer>) return has(name, reference, mediumPointers);
                        else if constexpr (std::is_same_v<T, MaterialPointer>) return has(name, reference, materialPointers);
                        else if constexpr (std::is_same_v<T, std::pair<ObjectPointer *, int>>) return has(name, reference, objectPointers);
                        else return false;
                    }

                private:
                    std::map<std::string, LinearSpectrum<Float> *> spectrumPointers;
                    std::map<std::string, LinearSpectrum<Complex> *> complexSpectrumPointers;
                    std::map<std::string, Image<1> *> scalarImagePointers;
                    std::map<std::string, Image<3> *> spectrumImagePointers;
                    std::map<std::string, ScalarTexturePointer> scalarTexturePointers;
                    std::map<std::string, SpectrumTexturePointer> spectrumTexturePointers;
                    std::map<std::string, MediumPointer> mediumPointers;
                    std::map<std::string, MaterialPointer> materialPointers;
                    std::map<std::string, std::pair<ObjectPointer *, int>> objectPointers;

                    template <typename T>
                    bool has(const std::string & name, T & reference, const std::map<std::string, T> & references) const {
                        auto iterator = references.find(name);

                        if (iterator == references.end()) return false;

                        reference = iterator->second;

                        return true;
                    }
            };

            class Validator {
                public:
                    Validator(const Stream & s) : stream(s) {}

                    void validate(bool condition, const std::string & message) const { if (!condition) stream.raiseError(message); }

                    [[noreturn]] void invalid(const std::string & parameter) const { stream.raiseError(prefix(parameter) + " is missing or invalid"); }

                    void valid(const std::string & parameter, bool condition) const { if (!condition) invalid(parameter); }

                    template <typename T>
                    requires (std::is_arithmetic_v<T>)
                    void positive(const std::string & parameter, T value) const { validate(value > 0, prefix(parameter) + " must be positive" + suffix(std::to_string(value))); }

                    template <typename T>
                    requires (std::is_arithmetic_v<T>)
                    void nonNegative(const std::string & parameter, T value) const { validate(value >= 0, prefix(parameter) + " must be non-negative" + suffix(std::to_string(value))); }

                    template <typename T>
                    requires (std::is_arithmetic_v<T> || std::is_same_v<T, Complex>)
                    void nonZero(const std::string & parameter, T value) const { validate(value != 0, prefix(parameter) + " must be non-zero" + suffix(std::to_string(value))); }

                    template <typename T>
                    requires (std::is_arithmetic_v<T>)
                    void atLeast(const std::string & parameter, T value, T min) const { validate(value >= min, prefix(parameter) + " must be at least " + std::to_string(min) + suffix(std::to_string(value))); }

                    template <typename T>
                    requires (std::is_arithmetic_v<T>)
                    void atMost(const std::string & parameter, T value, T max) const { validate(value <= max, prefix(parameter) + " must be at most " + std::to_string(max) + suffix(std::to_string(value))); }

                    template <typename T>
                    requires (std::is_arithmetic_v<T>)
                    void inRange(const std::string & parameter, T value, T min, T max) const {
                        atLeast(parameter, value, min);
                        atMost(parameter, value, max);
                    }

                    template <typename T>
                    requires (std::is_arithmetic_v<T>)
                    void greaterThan(const std::string & parameter, T value, T min) const { validate(value > min, prefix(parameter) + " must be greater than " + std::to_string(min) + suffix(std::to_string(value))); }

                    template <typename T>
                    requires (std::is_arithmetic_v<T>)
                    void lessThan(const std::string & parameter, T value, T max) const { validate(value < max, prefix(parameter) + " must be less than " + std::to_string(max) + suffix(std::to_string(value))); }

                    template <typename T>
                    requires (std::is_arithmetic_v<T>)
                    void inRangeExclusive(const std::string & parameter, T value, T min, T max) const {
                        greaterThan(parameter, value, min);
                        lessThan(parameter, value, max);
                    }

                    template <typename T>
                    requires (std::is_same_v<T, LinearSpectrum<Float> *> || std::is_same_v<T, LinearSpectrum<Complex> *> || std::is_same_v<T, Image<1> *> || std::is_same_v<T, Image<3> *> || std::is_same_v<T, ScalarTexturePointer> || std::is_same_v<T, SpectrumTexturePointer> || std::is_same_v<T, MediumPointer> || std::is_same_v<T, MaterialPointer> || std::is_same_v<T, std::pair<ObjectPointer *, int>>)
                    void defined(const std::string & parameter, const Registry & registry, const std::string & name, T & reference) const { validate(registry.has(name, reference), prefix(parameter) + " is not defined"); }

                    template <typename T>
                    requires (std::is_same_v<T, LinearSpectrum<Float> *> || std::is_same_v<T, LinearSpectrum<Complex> *> || std::is_same_v<T, Image<1> *> || std::is_same_v<T, Image<3> *> || std::is_same_v<T, ScalarTexturePointer> || std::is_same_v<T, SpectrumTexturePointer> || std::is_same_v<T, MediumPointer> || std::is_same_v<T, MaterialPointer> || std::is_same_v<T, ObjectPointer>)
                    void notDefined(const std::string & parameter, const Registry & registry, const std::string & name) const { validate(!registry.has<T>(name), prefix(parameter) + " is already defined"); }

                    template <typename T>
                    requires (std::is_same_v<T, LinearSpectrum<Float> *> || std::is_same_v<T, LinearSpectrum<Complex> *> || std::is_same_v<T, Image<1> *> || std::is_same_v<T, Image<3> *> || std::is_same_v<T, ScalarTexturePointer> || std::is_same_v<T, SpectrumTexturePointer> || std::is_same_v<T, MediumPointer> || std::is_same_v<T, MaterialPointer> || std::is_same_v<T, std::pair<ObjectPointer *, int>>)
                    void notDefined(const std::string & parameter, const Registry & registry, const std::string & name, T & reference) const { validate((!registry.has(name, reference)), prefix(parameter) + " is already defined"); }

                    void expected(const std::string & parameter, const std::string & value, const std::vector<std::string> & expectedValues) const {
                        bool found = false;

                        std::string comparisons = "";

                        for (int j = 0; j < std::ssize(expectedValues); j++) {
                            if (expectedValues[j] == value) {
                                found = true;
                                break;
                            }

                            std::string comparison = "\"" + expectedValues[j] + "\"";

                            if (j != 0) {
                                if (j == int(std::ssize(expectedValues)) - 1) {
                                    if (j == 1) comparison = " or " + comparison;
                                    else comparison = ", or " + comparison;
                                }
                                else comparison = ", " + comparison;
                            }

                            comparisons += comparison;
                        }

                        validate(found, (parameter.empty() ? "expected " : prefix(parameter) + " must be ") + comparisons + suffix("\"" + value + "\""));
                    }

                    void unexpected(char token) const { validate(token == '\0', "unexpected token \"" + std::string(1, token) + "\""); }

                    template <typename T>
                    void entries(const std::string & parameter, const std::vector<T> & value, int expectedEntries) const { validate(int(std::ssize(value)) == expectedEntries, prefix(parameter) + " must have " + std::to_string(expectedEntries) + (expectedEntries == 1 ? " entry" : " entries") + suffix(std::to_string(int(std::ssize(value))))); }

                private:
                    const Stream & stream;

                    static std::string prefix(const std::string & parameter) { return "'" + parameter + "'"; }

                    static std::string suffix(const std::string & value) { return ", got " + value; }
            };

            static std::string stripComments(const std::string & s) {
                size_t commentPos = s.find('#');

                return commentPos == std::string::npos ? s : s.substr(0, commentPos);
            }

            static void flushObjects(Allocator & allocator, Registry & registry, std::string & name, std::vector<ObjectPointer> & objects) {
                if (!objects.empty()) {
                    registry.add(name, std::make_pair(allocator.allocate(objects.data(), int(std::ssize(objects))), int(std::ssize(objects))));

                    objects.clear();
                }

                name = "";
            }

            template <typename T>
            static std::vector<T> parseArray(Allocator & allocator, const std::string & parameter, Stream & stream, Registry & registry, const Validator & validator) {
                validator.valid(parameter, stream.hasNext('['));

                std::vector<T> values;

                while (stream.hasNext<char>()) {
                    if (stream.hasNext(']')) return values;

                    if constexpr (std::is_same_v<T, LinearSpectrum<Float> *>) values.push_back(parseSpectrum<Float>(allocator, parameter, stream, registry, validator));
                    else if constexpr (std::is_same_v<T, LinearSpectrum<Complex> *>) values.push_back(parseSpectrum<Complex>(allocator, parameter, stream, registry, validator));
                    else if constexpr (std::is_same_v<T, ScalarTexturePointer>) values.push_back(parseScalarTexture(allocator, parameter, stream, registry, validator));
                    else if constexpr (std::is_same_v<T, SpectrumTexturePointer>) values.push_back(parseSpectrumTexture(allocator, parameter, stream, registry, validator));
                    else values.push_back(stream.next<T>(parameter));
                }

                validator.invalid(parameter);
            }

            template <typename T>
            static LinearSpectrum<T> * parseSpectrum(Allocator & allocator, const std::string & parameter, Stream & stream, Registry & registry, const Validator & validator) {
                std::string name;

                std::map<Float, T> samples;

                LinearSpectrum<T> * spectrum;

                if (utils::hasExtension(stream.peek<std::string>(), ".spd")) {
                    std::string file = stream.next<std::string>(parameter);

                    if (registry.has(file, spectrum)) return spectrum;

                    samples = parseSPD<T>(file);

                    name = file;
                }
                else if (stream.hasNext<T>()) {
                    T value = stream.next<T>(parameter);

                    samples[0] = value;
                    samples[constants::MAX] = value;
                }
                else samples = stream.next<std::map<Float, T>>(parameter);

                validator.valid("samples", !samples.empty());

                std::vector<Float> lambdas;
                std::vector<T> values;

                for (auto iterator = samples.begin(); iterator != samples.end(); iterator++) {
                    lambdas.push_back(iterator->first);
                    values.push_back(iterator->second);
                }

                spectrum = allocator.make(LinearSpectrum<T>(int(std::ssize(lambdas)), allocator.allocate(lambdas.data(), int(std::ssize(lambdas))), allocator.allocate(values.data(), int(std::ssize(values)))));

                if (!name.empty()) registry.add(name, spectrum);

                return spectrum;
            }

            static ScalarTexturePointer parseScalarTexture(Allocator & allocator, const std::string & parameter, Stream & stream, const Registry & registry, const Validator & validator) {
                if (stream.hasNext<Float>()) return allocator.make(ConstantScalarTexture(stream.next<Float>()));

                ScalarTexturePointer texture;

                validator.defined(parameter, registry, stream.next<std::string>(parameter), texture);

                return texture;
            }

            static SpectrumTexturePointer parseSpectrumTexture(Allocator & allocator, const std::string & parameter, Stream & stream, Registry & registry, const Validator & validator) {
                if (stream.hasNext<Float>() || stream.peek<char>() == '(' || utils::hasExtension(stream.peek<std::string>(), ".spd")) return allocator.make(ConstantSpectrumTexture(parseSpectrum<Float>(allocator, parameter, stream, registry, validator)));
                else {
                    std::string name = stream.next<std::string>(parameter);

                    SpectrumTexturePointer texture;

                    if (registry.has(name, texture)) return texture;

                    ScalarTexturePointer scalarTexture;

                    validator.defined(parameter, registry, name, scalarTexture);

                    return allocator.make(ScalarSpectrumTexture(scalarTexture));
                }
            }

            static Fluorophore * parseFluorophore(Allocator & allocator, Stream & stream, Registry & registry, const Validator & validator) {
                std::vector<Float> lambdasExcitation = parseArray<Float>(allocator, "lambdasExcitation", stream, registry, validator);

                int numFluorophores = int(std::ssize(lambdasExcitation));

                for (int i = 0; i < numFluorophores; i++) validator.positive("lambdasExcitation", lambdasExcitation[i]);

                std::vector<Float> stokesShifts = parseArray<Float>(allocator, "stokesShifts", stream, registry, validator);

                validator.entries("stokesShifts", stokesShifts, numFluorophores);

                for (int i = 0; i < numFluorophores; i++) validator.positive("stokesShifts", stokesShifts[i]);

                std::vector<Float> widthsExcitation = parseArray<Float>(allocator, "widthsExcitation", stream, registry, validator);

                validator.entries("widthsExcitation", widthsExcitation, numFluorophores);

                for (int i = 0; i < numFluorophores; i++) validator.positive("widthsExcitation", widthsExcitation[i]);

                std::vector<Float> widthsEmission = parseArray<Float>(allocator, "widthsEmission", stream, registry, validator);

                validator.entries("widthsEmission", widthsEmission, numFluorophores);

                for (int i = 0; i < numFluorophores; i++) validator.positive("widthsEmission", widthsEmission[i]);

                std::vector<Float> redEdgeSlopes = parseArray<Float>(allocator, "redEdgeSlopes", stream, registry, validator);

                validator.entries("redEdgeSlopes", redEdgeSlopes, numFluorophores);

                for (int i = 0; i < numFluorophores; i++) {
                    Float maxSlope = widthsEmission[i] / widthsExcitation[i];

                    validator.inRangeExclusive("redEdgeSlopes", redEdgeSlopes[i], -maxSlope, maxSlope);
                }

                std::vector<Float> efficiencies = parseArray<Float>(allocator, "efficiencies", stream, registry, validator);

                validator.entries("efficiencies", efficiencies, numFluorophores);

                for (int i = 0; i < numFluorophores; i++) validator.inRange("efficiencies", efficiencies[i], Float(0), Float(1));

                if (std::ssize(lambdasExcitation) == 0) return nullptr;

                Float scale = 0;

                std::vector<Float> lambdasEmission = lambdasExcitation;

                std::vector<Float> variancesExcitation, variancesEmission, covariances, weights;

                for (int i = 0; i < numFluorophores; i++) {
                    lambdasEmission[i] += stokesShifts[i];

                    Float slopeRatio = redEdgeSlopes[i] * widthsExcitation[i] / widthsEmission[i];

                    variancesExcitation.push_back(widthsExcitation[i] * widthsExcitation[i] / (Float(8 * std::log(2)) * (1 - slopeRatio * slopeRatio)));
                    variancesEmission.push_back(widthsEmission[i] * widthsEmission[i] / (Float(8 * std::log(2)) * (1 - slopeRatio * slopeRatio)));
                    covariances.push_back(redEdgeSlopes[i] * variancesExcitation[i]);
                    weights.push_back(efficiencies[i] * std::sqrt(2 * constants::PI * variancesExcitation[i]));

                    scale += weights[i];
                }

                if (scale > 0) {
                    Float normalization = 0;

                    for (int i = 0; i < numFluorophores; i++) {
                        weights[i] /= scale;

                        normalization += weights[i] * Float(0.5) * std::erfc(-stokesShifts[i] / Float(std::sqrt(2 * (variancesExcitation[i] + variancesEmission[i] - 2 * covariances[i]))));
                    }

                    scale /= normalization;
                }

                return allocator.make(Fluorophore(scale, numFluorophores, allocator.allocate(lambdasExcitation.data(), numFluorophores), allocator.allocate(lambdasEmission.data(), numFluorophores), allocator.allocate(variancesExcitation.data(), numFluorophores), allocator.allocate(variancesEmission.data(), numFluorophores), allocator.allocate(covariances.data(), numFluorophores), allocator.allocate(weights.data(), numFluorophores)));
            }

            template <int N>
            static Mesh<N> * parseMesh(Allocator & allocator, Stream & stream, Registry & registry, const Validator & validator) {
                std::vector<Vector<Float, 3>> vertices, normals;
                std::vector<Vector<Float, 2>> textureCoordinates;
                std::vector<Vector<int, N>> faces;

                if (stream.hasNext<std::string>()) {
                    std::string file = stream.next<std::string>("file");

                    if (utils::hasExtension(file, ".obj")) faces = parseOBJ<N>(file, vertices, normals, textureCoordinates);
                    else if (utils::hasExtension(file, ".ply")) faces = parsePLY<N>(file, vertices, normals, textureCoordinates);
                    else throw FileError(file, "invalid file extension");
                }
                else {
                    vertices = parseArray<Vector<Float, 3>>(allocator, "vertices", stream, registry, validator);

                    int numVertices = int(std::ssize(vertices));

                    normals = parseArray<Vector<Float, 3>>(allocator, "normals", stream, registry, validator);

                    if (std::ssize(normals) > 0) validator.entries("normals", normals, numVertices);

                    textureCoordinates = parseArray<Vector<Float, 2>>(allocator, "textureCoordinates", stream, registry, validator);

                    if (std::ssize(textureCoordinates) > 0) validator.entries("textureCoordinates", textureCoordinates, numVertices);

                    faces = parseArray<Vector<int, N>>(allocator, "faces", stream, registry, validator);

                    for (const Vector<int, N> & face : faces)
                        for (int i = 0; i < N; i++) {
                            validator.inRange("faces", face[i], 0, numVertices - 1);

                            for (int j = i + 1; j < N; j++) validator.validate(face[i] != face[j], "'faces' must be non-degenerate");
                        }
                }

                return allocator.make(Mesh<N>(int(std::ssize(faces)), allocator.allocate(vertices.data(), int(std::ssize(vertices))), std::ssize(normals) > 0 ? allocator.allocate(normals.data(), int(std::ssize(normals))) : nullptr, std::ssize(textureCoordinates) > 0 ? allocator.allocate(textureCoordinates.data(), int(std::ssize(textureCoordinates))) : nullptr, allocator.allocate(faces.data(), int(std::ssize(faces)))));
            }

            template <int N>
            static std::vector<Vector<Float, N>> parseImageFile(const std::string & input, const ColorSpace * & space, int & width, int & height) {
                bool is16Bit = stbi_is_16_bit(input.c_str());
                bool is32Bit = stbi_is_hdr(input.c_str());
                bool isEXR = IsEXR(input.c_str()) == TINYEXR_SUCCESS;

                bool sRGB = !isEXR && !is32Bit && N == 3;

                int nativeChannels = 0;

                unsigned char * data8 = nullptr;
                unsigned short * data16 = nullptr;
                float * data32 = nullptr;
                float * dataEXR = nullptr;

                auto freeData = [&]() {
                    if (data8) stbi_image_free(data8);
                    if (data16) stbi_image_free(data16);
                    if (data32) stbi_image_free(data32);
                    if (dataEXR) free(dataEXR);
                };

                const char * errorEXR = nullptr;

                space = ColorSpace::sRGB();

                double chromaticities[8] = {space->chromaticity(0), space->chromaticity(1), space->chromaticity(2), space->chromaticity(3), space->chromaticity(4), space->chromaticity(5), space->chromaticity(6), space->chromaticity(7)};

                if (isEXR) {
                    EXRVersion version;

                    if (ParseEXRVersionFromFile(&version, input.c_str()) == TINYEXR_SUCCESS) {
                        EXRHeader header;

                        InitEXRHeader(&header);

                        if (ParseEXRHeaderFromFile(&header, &version, input.c_str(), &errorEXR) == TINYEXR_SUCCESS) {
                            for (int i = 0; i < header.num_custom_attributes; i++) {
                                if (std::strcmp(header.custom_attributes[i].name, "chromaticities") == 0 && header.custom_attributes[i].size == sizeof(float) * 8) {
                                    const float * chromas = reinterpret_cast<const float *>(header.custom_attributes[i].value);

                                    for (int j = 0; j < 8; j++) chromaticities[j] = double(chromas[j]);
                                }
                            }
                        }

                        FreeEXRHeader(&header);
                        FreeEXRErrorMessage(errorEXR);

                        errorEXR = nullptr;
                    }

                    int status = LoadEXR(&dataEXR, &width, &height, input.c_str(), &errorEXR);

                    if (status != TINYEXR_SUCCESS) {
                        std::string error = errorEXR ? std::string(errorEXR) : "";

                        FreeEXRErrorMessage(errorEXR);

                        errorEXR = nullptr;

                        while (!error.empty() && std::isspace((unsigned char)(error.back()))) error.pop_back();

                        if (!error.empty()) error = " (" + error + ")";

                        throw FileError(input, (status == TINYEXR_ERROR_CANT_OPEN_FILE ? "failed to open file" : "failed to read image") + error);
                    }
                }
                else if (is32Bit) data32 = stbi_loadf(input.c_str(), &width, &height, &nativeChannels, N);
                else if (is16Bit) data16 = stbi_load_16(input.c_str(), &width, &height, &nativeChannels, N);
                else data8 = stbi_load(input.c_str(), &width, &height, &nativeChannels, N);

                if (!data8 && !data16 && !data32 && !dataEXR) {
                    const char * failureReason = stbi_failure_reason();

                    std::string error = failureReason ? " (" + std::string(failureReason) + ")" : "";

                    throw FileError(input, (error == " (can't fopen)" ? "failed to open file" : "failed to read image") + error);
                }

                ColorSpace sourceSpace(chromaticities);

                bool needsTransform = false;

                if constexpr (N == 3) {
                    if (ColorSpace::sRGB()->hasUpsampling() && ColorSpace::sRGB()->contains(sourceSpace)) space = ColorSpace::sRGB();
                    else if (ColorSpace::Rec2020()->hasUpsampling() && ColorSpace::Rec2020()->contains(sourceSpace)) space = ColorSpace::Rec2020();
                    else if (ColorSpace::ACES2065()->hasUpsampling() && ColorSpace::ACES2065()->contains(sourceSpace)) space = ColorSpace::ACES2065();
                    else {
                        freeData();

                        throw FileError(input, "unsupported color space");
                    }

                    for (int i = 0; i < 8; i++)
                        if (std::fabs(sourceSpace.chromaticity(i) - space->chromaticity(i)) > constants::EPSILON_RELATIVE * std::fmax(std::fabs(sourceSpace.chromaticity(i)), std::fabs(space->chromaticity(i)))) needsTransform = true;
                }

                Matrix<double, 3> bradfordAdaptation = ColorSpace::bradfordAdaptation(sourceSpace, *space);

                if (width > std::numeric_limits<int>::max() / height) {
                    freeData();

                    throw FileError(input, "'width' * 'height' must be at most " + std::to_string(std::numeric_limits<int>::max()));
                }

                std::vector<Vector<Float, N>> pixels(width * height);

                for (int i = 0; i < std::ssize(pixels); i++) {
                    for (int j = 0; j < N; j++) {
                        pixels[i][j] = isEXR ? (std::isfinite(dataEXR[i * 4 + j]) ? Float(dataEXR[i * 4 + j]) : Float(0)) : is32Bit ? (std::isfinite(data32[i * N + j]) ? Float(data32[i * N + j]) : Float(0)) : is16Bit ? Float(data16[i * N + j]) / Float(65535) : Float(data8[i * N + j]) / Float(255);

                        if (sRGB) pixels[i][j] = utils::sRGBDecode(pixels[i][j]);
                    }

                    if constexpr (N == 3)
                        if (needsTransform) pixels[i] = space->toRGB(bradfordAdaptation * sourceSpace.toXYZ(pixels[i]));
                }

                freeData();

                return pixels;
            }

            template <int N>
            static std::vector<Vector<int, N>> parseOBJ(const std::string & input, std::vector<Vector<Float, 3>> & meshVertices, std::vector<Vector<Float, 3>> & meshNormals, std::vector<Vector<Float, 2>> & meshTextureCoordinates) {
                std::ifstream inputFile(input);

                if (!inputFile.is_open()) throw FileError::failedToOpen(input);

                std::vector<Vector<Float, 3>> vertices, normals;
                std::vector<Vector<Float, 2>> textureCoordinates;

                bool customNormals = false;
                bool customTextureCoordinates = false;

                std::vector<int> vertexIndices, textureIndices, normalIndices;

                std::vector<Vector<int, N>> faces;

                std::string line;

                Stream stream(input);
                Validator validator(stream);

                while (std::getline(inputFile, line)) {
                    stream.load(stripComments(line));

                    if (!stream.hasNext<char>()) continue;

                    std::string tag = std::string(stream.next<std::pmr::string>(""));

                    if (tag == "v") {
                        Float x = stream.next<Float>("x");
                        Float y = stream.next<Float>("y");
                        Float z = stream.next<Float>("z");

                        vertices.push_back(Vector<Float, 3>(x, y, z));
                    }
                    else if (tag == "vn") {
                        Float x = stream.next<Float>("x");
                        Float y = stream.next<Float>("y");
                        Float z = stream.next<Float>("z");

                        normals.push_back(Vector<Float, 3>(x, y, z));
                    }
                    else if (tag == "vt") {
                        Float u = stream.next<Float>("u");
                        Float v = stream.next<Float>("v");

                        textureCoordinates.push_back(Vector<Float, 2>(u, v));
                    }
                    else if (tag == "f") {
                        vertexIndices.clear();
                        textureIndices.clear();
                        normalIndices.clear();

                        while (stream.hasNext<char>()) {
                            int vertexIndex = stream.next<int>("v");

                            if (vertexIndex < 0) vertexIndex += int(std::ssize(vertices));
                            else if (vertexIndex >= 0) vertexIndex--;

                            validator.inRange("v", vertexIndex + 1, 1, int(std::ssize(vertices)));

                            vertexIndices.push_back(vertexIndex);

                            int textureIndex = -1, normalIndex = -1;

                            stream.setSkipWhitespace(false);

                            if (stream.hasNext('/')) {
                                if (!stream.hasNext('/')) {
                                    textureIndex = stream.next<int>("vt");

                                    if (textureIndex < 0) textureIndex += int(std::ssize(textureCoordinates));
                                    else if (textureIndex >= 0) textureIndex--;

                                    validator.inRange("vt", textureIndex + 1, 1, int(std::ssize(textureCoordinates)));

                                    stream.hasNext('/');

                                    customTextureCoordinates = true;
                                }

                                if (stream.hasNext<char>() && !std::isspace(stream.peek<char>())) {
                                    normalIndex = stream.next<int>("vn");

                                    if (normalIndex < 0) normalIndex += int(std::ssize(normals));
                                    else if (normalIndex >= 0) normalIndex--;

                                    validator.inRange("vn", normalIndex + 1, 1, int(std::ssize(normals)));
                                    validator.valid("vn", !stream.hasNext<char>() || std::isspace(stream.peek<char>()));

                                    customNormals = true;
                                }
                            }

                            stream.setSkipWhitespace(true);

                            textureIndices.push_back(textureIndex);
                            normalIndices.push_back(normalIndex);
                        }

                        validator.validate(std::ssize(vertexIndices) >= N, "'f' must have at least " + std::to_string(N) + " vertices, got " + std::to_string(std::ssize(vertexIndices)));
                        validator.validate(std::ssize(vertexIndices) % (N - 2) == 0, "'f' must have a multiple of " + std::to_string(N - 2) + " vertices, got " + std::to_string(std::ssize(vertexIndices)));

                        std::map<std::tuple<int, int, int>, int> indexMap;

                        for (int i = 0; i < std::ssize(vertexIndices); i++) {
                            auto iterator = indexMap.find(std::make_tuple(vertexIndices[i], textureIndices[i], normalIndices[i]));

                            if (iterator == indexMap.end()) {
                                indexMap[std::make_tuple(vertexIndices[i], textureIndices[i], normalIndices[i])] = int(std::ssize(meshVertices));

                                meshVertices.push_back(vertices[vertexIndices[i]]);
                                meshNormals.push_back(normalIndices[i] >= 0 ? normals[normalIndices[i]] : Vector<Float, 3>());
                                meshTextureCoordinates.push_back(textureIndices[i] >= 0 ? textureCoordinates[textureIndices[i]] : Vector<Float, 2>());
                            }
                        }

                        Vector<int, N> face;

                        face[0] = indexMap.at(std::make_tuple(vertexIndices[0], textureIndices[0], normalIndices[0]));

                        for (int i = 1; i < std::ssize(vertexIndices) - N + 2; i += N - 2) {
                            bool degenerate = false;

                            for (int j = 0; j < N - 1; j++) {
                                face[j + 1] = indexMap.at(std::make_tuple(vertexIndices[i + j], textureIndices[i + j], normalIndices[i + j]));

                                if (vertices[vertexIndices[0]] == vertices[vertexIndices[i + j]]) degenerate = true;

                                for (int k = 0; k < j; k++)
                                    if (vertices[vertexIndices[i + k]] == vertices[vertexIndices[i + j]]) degenerate = true;
                            }

                            if (!degenerate) faces.push_back(face);
                        }
                    }
                    else continue;
                }

                if (!customNormals) meshNormals.clear();
                if (!customTextureCoordinates) meshTextureCoordinates.clear();

                inputFile.close();

                return faces;
            }

            template <int N>
            static std::vector<Vector<int, N>> parsePLY(const std::string & input, std::vector<Vector<Float, 3>> & meshVertices, std::vector<Vector<Float, 3>> & meshNormals, std::vector<Vector<Float, 2>> & meshTextureCoordinates) {
                std::ifstream inputFile(input, std::ios::in | std::ios::binary);

                if (!inputFile.is_open()) throw FileError::failedToOpen(input);

                std::vector<Vector<Float, 3>> vertices, normals;
                std::vector<Vector<Float, 2>> textureCoordinates;

                bool customNormals = false;
                bool customTextureCoordinates = false;

                std::vector<int> vertexIndices, textureIndices, normalIndices;

                std::vector<Vector<int, N>> faces;

                std::string line;

                Stream stream(input);
                Validator validator(stream);

                bool ply = false;
                bool format = false;

                std::string formatType;

                std::vector<std::string> elementNames;
                std::vector<int> elementCounts;
                std::vector<std::vector<std::tuple<std::string, bool, std::string, std::string>>> elementProperties;

                while (std::getline(inputFile, line)) {
                    stream.load(line);

                    std::string tag = std::string(stream.next<std::pmr::string>(""));

                    if (!ply) validator.expected("", tag, {"ply"});
                    else if (!format) validator.expected("", tag, {"format"});
                    else validator.expected("", tag, {"comment", "element", "end_header", "obj_info", "property"});

                    if (tag == "ply") ply = true;
                    else if (tag == "format") {
                        formatType = stream.next<std::string>("type");

                        validator.expected("type", formatType, {"ascii", "binary_little_endian", "binary_big_endian"});

                        Float version = stream.next<Float>("version");

                        validator.expected("version", std::to_string(version), {std::to_string(Float(1.0))});

                        format = true;
                    }
                    else if (tag == "element") {
                        std::string name = stream.next<std::string>("name");

                        int count = stream.next<int>("count");

                        validator.nonNegative("count", count);

                        elementNames.push_back(name);
                        elementCounts.push_back(count);
                        elementProperties.push_back(std::vector<std::tuple<std::string, bool, std::string, std::string>>());

                        if (name == "vertex") {
                            customNormals = false;
                            customTextureCoordinates = false;

                            meshVertices.clear();
                            meshVertices.reserve(count);
                        }
                        else if (name == "face") {
                            faces.clear();
                            faces.reserve(count);
                        }
                    }
                    else if (tag == "property") {
                        validator.validate(!elementNames.empty(), "'property' must follow 'element'");

                        std::string type = stream.next<std::string>("type");

                        validator.expected("type", type, {"char", "int8", "uchar", "uint8", "short", "int16", "ushort", "uint16", "int", "int32", "uint", "uint32", "float", "float32", "double", "float64", "list"});

                        if (type != "list") {
                            std::string name = stream.next<std::string>("name");

                            if (elementNames.back() == "vertex" && (name == "nx" || name == "ny" || name == "nz")) {
                                customNormals = true;

                                meshNormals.clear();
                                meshNormals.reserve(elementCounts.back());
                            }
                            else if (elementNames.back() == "vertex" && (name == "s" || name == "t" || name == "u" || name == "v")) {
                                customTextureCoordinates = true;

                                meshTextureCoordinates.clear();
                                meshTextureCoordinates.reserve(elementCounts.back());
                            }

                            elementProperties.back().push_back(std::make_tuple(name, false, type, ""));
                        }
                        else {
                            std::string countType = stream.next<std::string>("countType");

                            validator.expected("countType", countType, {"char", "int8", "uchar", "uint8", "short", "int16", "ushort", "uint16", "int", "int32", "uint", "uint32"});

                            std::string valueType = stream.next<std::string>("valueType");

                            validator.expected("valueType", valueType, {"char", "int8", "uchar", "uint8", "short", "int16", "ushort", "uint16", "int", "int32", "uint", "uint32", "float", "float32", "double", "float64"});

                            std::string name = stream.next<std::string>("name");

                            elementProperties.back().push_back(std::make_tuple(name, true, countType, valueType));
                        }
                    }
                    else if (tag == "comment" || tag == "obj_info") continue;
                    else if (tag == "end_header") break;
                }

                validator.validate(ply, "expected \"ply\"");
                validator.validate(format, "expected \"format\"");

                for (int i = 0; i < std::ssize(elementNames); i++) {
                    for (int j = 0; j < elementCounts[i]; j++) {
                        if (formatType == "ascii") {
                            std::getline(inputFile, line);

                            stream.load(line);
                        }

                        auto parseValue = [&]<typename T>(const std::string & name, const std::string & type) {
                            if (formatType == "ascii") {
                                if (type == "char" || type == "int8" || type == "short" || type == "int16" || type == "int" || type == "int32") return T(stream.next<int>(name));
                                else if (type == "uchar" || type == "uint8" || type == "ushort" || type == "uint16" || type == "uint" || type == "uint32") return T(stream.next<unsigned int>(name));
                                else if (type == "float" || type == "float32") return T(stream.next<float>(name));
                                else if (type == "double" || type == "float64") return T(stream.next<double>(name));
                            }
                            else {
                                bool littleEndian = formatType == "binary_little_endian";

                                auto parseBinary = [&]<typename U>() {
                                    U value;

                                    inputFile.read(reinterpret_cast<char *>(&value), sizeof(U));

                                    if (!inputFile) throw FileError(input, "'" + name + "' is missing or invalid");

                                    if (littleEndian != (std::endian::native == std::endian::little)) {
                                        unsigned char * pointer = reinterpret_cast<unsigned char *>(&value);

                                        std::reverse(pointer, pointer + sizeof(U));
                                    }

                                    return value;
                                };

                                if (type == "char" || type == "int8") return T(parseBinary.template operator()<int8_t>());
                                else if (type == "uchar" || type == "uint8") return T(parseBinary.template operator()<uint8_t>());
                                else if (type == "short" || type == "int16") return T(parseBinary.template operator()<int16_t>());
                                else if (type == "ushort" || type == "uint16") return T(parseBinary.template operator()<uint16_t>());
                                else if (type == "int" || type == "int32") return T(parseBinary.template operator()<int32_t>());
                                else if (type == "uint" || type == "uint32") return T(parseBinary.template operator()<uint32_t>());
                                else if (type == "float" || type == "float32") return T(parseBinary.template operator()<float>());
                                else if (type == "double" || type == "float64") return T(parseBinary.template operator()<double>());
                            }

                            return T();
                        };

                        if (elementNames[i] == "vertex") {
                            Vector<Float, 3> vertex, normal;
                            Vector<Float, 2> textureCoordinate;

                            for (const std::tuple<std::string, bool, std::string, std::string> & property : elementProperties[i]) {
                                std::string name = std::get<0>(property);
                                bool isList = std::get<1>(property);
                                std::string countType = std::get<2>(property);
                                std::string valueType = std::get<3>(property);

                                if (!isList) {
                                    Float value = parseValue.template operator()<Float>(name, countType);

                                    if (name == "x") vertex[0] = value;
                                    else if (name == "y") vertex[1] = value;
                                    else if (name == "z") vertex[2] = value;
                                    else if (name == "nx") normal[0] = value;
                                    else if (name == "ny") normal[1] = value;
                                    else if (name == "nz") normal[2] = value;
                                    else if (name == "s" || name == "u") textureCoordinate[0] = value;
                                    else if (name == "t" || name == "v") textureCoordinate[1] = value;
                                }
                                else {
                                    int count = parseValue.template operator()<int>(name, countType);

                                    for (int k = 0; k < count; k++) parseValue.template operator()<Float>(name, valueType);
                                }
                            }

                            meshVertices.push_back(vertex);
                            if (customNormals) meshNormals.push_back(normal);
                            if (customTextureCoordinates) meshTextureCoordinates.push_back(textureCoordinate);
                        }
                        else if (elementNames[i] == "face") {
                            for (const std::tuple<std::string, bool, std::string, std::string> & property : elementProperties[i]) {
                                std::string name = std::get<0>(property);
                                bool isList = std::get<1>(property);
                                std::string countType = std::get<2>(property);
                                std::string valueType = std::get<3>(property);

                                vertexIndices.clear();

                                if (!isList) parseValue.template operator()<Float>(name, countType);
                                else {
                                    int count = parseValue.template operator()<int>(name, countType);

                                    for (int k = 0; k < count; k++) vertexIndices.push_back(parseValue.template operator()<int>(name, valueType));

                                    if (name == "vertex_index" || name == "vertex_indices") {
                                        validator.validate(count >= N, "'" + name + "' must have at least " + std::to_string(N) + " entries, got " + std::to_string(count));
                                        validator.validate(count % (N - 2) == 0, "'" + name + "' must have a multiple of " + std::to_string(N - 2) + " entries, got " + std::to_string(count));

                                        for (int k = 0; k < std::ssize(vertexIndices); k++) validator.inRange(name, vertexIndices[k], 0, int(std::ssize(meshVertices)) - 1);

                                        Vector<int, N> face;

                                        face[0] = vertexIndices[0];

                                        for (int k = 1; k < std::ssize(vertexIndices) - N + 2; k += N - 2) {
                                            bool degenerate = false;

                                            for (int l = 0; l < N - 1; l++) {
                                                face[l + 1] = vertexIndices[k + l];

                                                if (meshVertices[vertexIndices[0]] == meshVertices[vertexIndices[k + l]]) degenerate = true;

                                                for (int m = 0; m < l; m++)
                                                    if (meshVertices[vertexIndices[k + m]] == meshVertices[vertexIndices[k + l]]) degenerate = true;
                                            }

                                            if (!degenerate) faces.push_back(face);
                                        }
                                    }
                                }
                            }
                        }
                        else {
                            for (const std::tuple<std::string, bool, std::string, std::string> & property : elementProperties[i]) {
                                std::string name = std::get<0>(property);
                                bool isList = std::get<1>(property);
                                std::string countType = std::get<2>(property);
                                std::string valueType = std::get<3>(property);

                                if (!isList) parseValue.template operator()<Float>(name, countType);
                                else {
                                    int count = parseValue.template operator()<int>(name, countType);

                                    for (int k = 0; k < count; k++) parseValue.template operator()<Float>(name, valueType);
                                }
                            }
                        }
                    }
                }

                inputFile.close();

                return faces;
            }

            template <typename T>
            static std::map<Float, T> parseSPD(const std::string & input) {
                std::ifstream inputFile(input);

                if (!inputFile.is_open()) throw FileError::failedToOpen(input);

                std::map<Float, T> samples;

                std::string line;

                Stream stream(input);
                Validator validator(stream);

                while (std::getline(inputFile, line)) {
                    stream.load(stripComments(line));

                    if (!stream.hasNext<char>()) continue;

                    Float lambda = stream.next<Float>("lambda");

                    if (lambda < 0 || samples.contains(lambda)) stream.raiseError("'lambda' is missing or invalid");

                    samples[lambda] = stream.next<T>("value");

                    validator.unexpected(stream.peek<char>());
                }

                inputFile.close();

                return samples;
            }
    };
}