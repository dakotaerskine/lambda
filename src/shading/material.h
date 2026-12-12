#pragma once

#include <cmath>

#include "core/platform.h"
#include "core/utils.h"
#include "geometry/intersection.h"
#include "math/complex.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/ray.h"
#include "math/spectrum.h"
#include "math/vector.h"
#include "pointer/material.h"
#include "pointer/medium.h"
#include "shading/fluorophore.h"
#include "shading/texture.h"

namespace lambda {
    class DiffuseMaterial {
        public:
            DiffuseMaterial() : fluorophore(nullptr) {}

            DiffuseMaterial(SpectrumTexturePointer _reflectance, Fluorophore * _fluorophore) : reflectance(_reflectance), fluorophore(_fluorophore) {}

            LAMBDA_DEVICE bool isSpecular(const Intersection &) const { return false; }

            LAMBDA_DEVICE SampledSpectrum<Float> sampleLambdas(const Intersection & intersection, const SampledSpectrum<Float> & lambdas, SampledSpectrum<Float> & probabilityDensity, bool collapsed, Random & state) const {
                if (!fluorophore) return lambdas;

                SampledSpectrum<Float> lambdasExcitation = lambdas;

                for (int i = 0; i < (!collapsed ? constants::HERO_COUNT : 1); i++) {
                    Float lambdaEmission = lambdas[i];

                    lambdasExcitation[i] = fluorophore->sample(lambdaEmission, reflectance.evaluate(intersection, lambdaEmission), probabilityDensity[i], state);
                }

                return lambdasExcitation;
            }

            LAMBDA_DEVICE SampledSpectrum<Float> evaluate(const Intersection & intersection, const Ray & rIn, const Ray & rOut, SampledSpectrum<Float> & probabilityDensity, bool collapsed) const {
                Float cosTheta = dot(intersection.transformedNormal, rOut.getDirection());

                probabilityDensity = cosTheta > constants::GRAZING_COS ? SampledSpectrum<Float>(cosTheta / constants::PI) : SampledSpectrum<Float>();

                if (cosTheta <= constants::GRAZING_COS) return SampledSpectrum<Float>();

                SampledSpectrum<Float> attenuation;

                for (int i = 0; i < (!collapsed ? constants::HERO_COUNT : 1); i++) {
                    attenuation[i] = reflectance.evaluate(intersection, rIn.getLambdas()[i]);

                    if (fluorophore) attenuation[i] = fluorophore->evaluate(rOut.getLambdas()[i], rIn.getLambdas()[i], attenuation[i]);

                    attenuation[i] /= constants::PI;
                }

                return attenuation;
            }

            LAMBDA_DEVICE SampledSpectrum<Float> sample(const Intersection & intersection, Ray & r, MediumPointer, SampledSpectrum<Float> & probabilityDensity, Float & radianceScale, bool & collapsed, Random & state) const {
                SampledSpectrum<Float> lambdas = r.getLambdas();
                SampledSpectrum<Float> shiftProbabilityDensity(1);

                if (fluorophore) lambdas = sampleLambdas(intersection, lambdas, shiftProbabilityDensity, collapsed, state);

                Ray rOut = Ray(intersection.transformedPoint + intersection.geometricNormal * intersection.pointError, utils::randomInHemisphere(intersection.transformedNormal, state), lambdas, r.getMedium());

                radianceScale = 1;

                SampledSpectrum<Float> attenuation = evaluate(intersection, r, rOut, probabilityDensity, collapsed);

                r = rOut;

                if (!(probabilityDensity[0] > 0)) return SampledSpectrum<Float>();

                for (int i = 0; i < (!collapsed ? constants::HERO_COUNT : 1); i++)
                    if (!(shiftProbabilityDensity[i] > 0)) return SampledSpectrum<Float>();

                return attenuation * dot(intersection.transformedNormal, r.getDirection()) / (probabilityDensity[0] * shiftProbabilityDensity);
            }

        private:
            SpectrumTexturePointer reflectance;
            Fluorophore * fluorophore;
    };

    class FresnelMaterial {
        public:
            FresnelMaterial() : n0(nullptr), n1(nullptr) {}

            FresnelMaterial(LinearSpectrum<Complex> * _n0, LinearSpectrum<Complex> * _n1, ScalarTexturePointer _alphaX, ScalarTexturePointer _alphaY) : n0(_n0), n1(_n1), alphaX(_alphaX), alphaY(_alphaY) {}

            LAMBDA_DEVICE bool isSpecular(const Intersection & intersection) const { return alphaX.evaluate(intersection) <= constants::SPECULAR_ALPHA || alphaY.evaluate(intersection) <= constants::SPECULAR_ALPHA; }

            LAMBDA_DEVICE SampledSpectrum<Float> sampleLambdas(const Intersection &, const SampledSpectrum<Float> & lambdas, SampledSpectrum<Float> &, bool, Random &) const { return lambdas; }

            LAMBDA_DEVICE SampledSpectrum<Float> evaluate(const Intersection & intersection, const Ray & rIn, const Ray & rOut, SampledSpectrum<Float> & probabilityDensity, bool collapsed) const { return evaluate(this, intersection, rIn, rOut, probabilityDensity, collapsed); }

            LAMBDA_DEVICE SampledSpectrum<Float> sample(const Intersection & intersection, Ray & r, MediumPointer medium1, SampledSpectrum<Float> & probabilityDensity, Float & radianceScale, bool & collapsed, Random & state) const { return sample(this, intersection, r, medium1, probabilityDensity, radianceScale, collapsed, state); }

            LAMBDA_DEVICE void fresnel(const Intersection &, const Complex & nI, const Complex & nT, Float cosThetaI, Float, Float & reflectance, Float & transmittance) const {
                bool absorptive = nT.imag() > constants::ABSORPTIVE_EXTINCTION;

                Complex cosThetaT = Complex(0);

                Float R_s = 0;
                Float R_p = 0;

                Float T_s = 0;
                Float T_p = 0;

                if (!absorptive) {
                    Float sinTheta = nI.real() / nT.real();

                    sinTheta *= sinTheta * (1 - cosThetaI * cosThetaI);

                    if (sinTheta >= 1) {
                        R_s = 1;
                        R_p = 1;
                    }
                    else {
                        cosThetaT = std::sqrt(1 - sinTheta);

                        R_s = std::fabs((nI.real() * cosThetaI - nT.real() * cosThetaT.real()) / (nI.real() * cosThetaI + nT.real() * cosThetaT.real()));
                        R_p = std::fabs((nI.real() * cosThetaT.real() - nT.real() * cosThetaI) / (nI.real() * cosThetaT.real() + nT.real() * cosThetaI));

                        T_s = std::fabs(2 * nI.real() * cosThetaI / (nI.real() * cosThetaI + nT.real() * cosThetaT.real()));
                        T_p = std::fabs(2 * nI.real() * cosThetaI / (nI.real() * cosThetaT.real() + nT.real() * cosThetaI));
                    }
                }
                else {
                    Complex sinTheta = nI / nT;
                    sinTheta *= sinTheta * (1 - cosThetaI * cosThetaI);

                    cosThetaT = sqrt(1 - sinTheta);

                    R_s = abs((nI * cosThetaI - nT * cosThetaT) / (nI * cosThetaI + nT * cosThetaT));
                    R_p = abs((nI * cosThetaT - nT * cosThetaI) / (nI * cosThetaT + nT * cosThetaI));
                }

                R_s *= R_s;
                R_p *= R_p;

                reflectance = Float(0.5) * (R_s + R_p);

                if (!absorptive) {
                    Float factor = (nT.real() * cosThetaT.real()) / (nI.real() * cosThetaI);

                    T_s *= T_s * factor;
                    T_p *= T_p * factor;

                    transmittance = Float(0.5) * (T_s + T_p);
                }
                else transmittance = 0;
            }

        private:
            friend class CoatedMaterial;

            LinearSpectrum<Complex> * n0, * n1;
            ScalarTexturePointer alphaX, alphaY;

            template <typename T>
            requires (std::is_same_v<T, FresnelMaterial> || std::is_same_v<T, CoatedMaterial>)
            LAMBDA_DEVICE SampledSpectrum<Float> evaluate(const T * interface, const Intersection & intersection, const Ray & rIn, const Ray & rOut, SampledSpectrum<Float> & probabilityDensity, bool collapsed) const {
                Float evaluatedAlphaX = alphaX.evaluate(intersection);
                Float evaluatedAlphaY = alphaY.evaluate(intersection);

                if (evaluatedAlphaX <= constants::SPECULAR_ALPHA || evaluatedAlphaY <= constants::SPECULAR_ALPHA) {
                    probabilityDensity = SampledSpectrum<Float>(1);

                    return SampledSpectrum<Float>();
                }

                Vector<Float, 3> vIn = -rIn.getDirection();
                Vector<Float, 3> vOut = rOut.getDirection();

                bool reflect = dot(intersection.transformedNormal, vOut) > constants::GRAZING_COS;

                SampledSpectrum<Complex> n0Evaluated, n1Evaluated;

                for (int i = 0; i < (!collapsed ? constants::HERO_COUNT : 1); i++) {
                    Float lambda = rIn.getLambdas()[i];

                    n0Evaluated[i] = intersection.frontFacing ? (*n0)[lambda] : (*n1)[lambda];
                    n1Evaluated[i] = intersection.frontFacing ? (*n1)[lambda] : (*n0)[lambda];
                }

                if (n1Evaluated[0].imag() > constants::ABSORPTIVE_EXTINCTION && (dot(intersection.transformedNormal, vIn) <= constants::GRAZING_COS || dot(intersection.transformedNormal, vOut) <= constants::GRAZING_COS)) {
                    probabilityDensity = SampledSpectrum<Float>(1);

                    return SampledSpectrum<Float>();
                }

                Vector<Float, 3> bitangent = cross(intersection.transformedNormal, intersection.transformedTangent);

                Vector<Float, 3> vInLocal = Vector<Float, 3>(dot(vIn, intersection.transformedTangent), dot(vIn, bitangent), dot(vIn, intersection.transformedNormal));
                Vector<Float, 3> vOutLocal = Vector<Float, 3>(dot(vOut, intersection.transformedTangent), dot(vOut, bitangent), dot(vOut, intersection.transformedNormal));

                auto microfacetLambda = [evaluatedAlphaX, evaluatedAlphaY](const Vector<Float, 3> & vLocal) {
                    if (vLocal[2] <= constants::GRAZING_COS) return Float(0);

                    Float x2 = vLocal[0] * vLocal[0] * (evaluatedAlphaX * evaluatedAlphaX);
                    Float y2 = vLocal[1] * vLocal[1] * (evaluatedAlphaY * evaluatedAlphaY);
                    Float z2 = vLocal[2] * vLocal[2];

                    return Float(0.5) * (std::sqrt(1 + (x2 + y2) / z2) - 1);
                };

                Float G1 = 1 / (1 + microfacetLambda(vInLocal));

                SampledSpectrum<Float> attenuation;

                probabilityDensity = SampledSpectrum<Float>();

                for (int i = 0; i < (!collapsed ? constants::HERO_COUNT : 1); i++) {
                    if (!reflect && std::fabs(n0Evaluated[i].real() - n1Evaluated[i].real()) <= constants::DISPERSIVE_DELTA) {
                        probabilityDensity[i] = std::fabs(dot(intersection.transformedNormal, vOut));

                        continue;
                    }

                    bool absorptive = n1Evaluated[i].imag() > constants::ABSORPTIVE_EXTINCTION;

                    Float ratio = !reflect && !absorptive ? n0Evaluated[i].real() / n1Evaluated[i].real() : 1;

                    Vector<Float, 3> halfVLocal = reflect ? vInLocal + vOutLocal : -(vInLocal * ratio + vOutLocal);

                    Float lengthSquared = halfVLocal.lengthSquared();

                    if (lengthSquared <= constants::EPSILON_RELATIVE_SQUARED * (ratio * ratio + 1)) continue;

                    halfVLocal /= std::sqrt(lengthSquared);

                    if (halfVLocal[2] < 0) halfVLocal *= -1;

                    Float cosTheta = dot(halfVLocal, vInLocal);

                    if (cosTheta <= constants::GRAZING_COS || (!reflect && dot(halfVLocal, vOutLocal) >= 0)) continue;

                    Float reflectance = 0;
                    Float transmittance = 0;

                    interface->fresnel(intersection, n0Evaluated[i], n1Evaluated[i], cosTheta, rIn.getLambdas()[i], reflectance, transmittance);

                    Vector<Float, 3> vOutLocalShadow(vOutLocal[0], vOutLocal[1], std::fabs(vOutLocal[2]));

                    Float D = 0;

                    if (halfVLocal[2] > constants::GRAZING_COS) {
                        Float x2 = halfVLocal[0] * halfVLocal[0] / (evaluatedAlphaX * evaluatedAlphaX);
                        Float y2 = halfVLocal[1] * halfVLocal[1] / (evaluatedAlphaY * evaluatedAlphaY);
                        Float z2 = halfVLocal[2] * halfVLocal[2];

                        Float denominator = x2 + y2 + z2;

                        D = 1 / (constants::PI * evaluatedAlphaX * evaluatedAlphaY * denominator * denominator);
                    }

                    Float G2 = 1 / (1 + microfacetLambda(vInLocal) + microfacetLambda(vOutLocal));

                    if (reflect) {
                        probabilityDensity[i] = reflectance + transmittance > 0 ? reflectance / (reflectance + transmittance) * D * G1 / (4 * std::fabs(vInLocal[2])) : 0;
                        attenuation[i] = reflectance * (D * G2 / (4 * vInLocal[2] * vOutLocalShadow[2]));
                    }
                    else {
                        Float denominator = ratio * dot(vInLocal, halfVLocal) + dot(vOutLocal, halfVLocal);

                        probabilityDensity[i] = reflectance + transmittance > 0 ? transmittance / (reflectance + transmittance) * D * G1 * cosTheta * std::fabs(dot(vOutLocal, halfVLocal)) / (denominator * denominator * std::fabs(vInLocal[2])) : 0;
                        attenuation[i] = transmittance * D * G2 * cosTheta * std::fabs(dot(vOutLocal, halfVLocal)) / (denominator * denominator * std::fabs(vInLocal[2]) * std::fabs(vOutLocal[2])) * ratio * ratio;
                    }
                }

                return attenuation;
            }

            template <typename T>
            requires (std::is_same_v<T, FresnelMaterial> || std::is_same_v<T, CoatedMaterial>)
            LAMBDA_DEVICE SampledSpectrum<Float> sample(const T * interface, const Intersection & intersection, Ray & r, MediumPointer medium1, SampledSpectrum<Float> & probabilityDensity, Float & radianceScale, bool & collapsed, Random & state) const {
                Vector<Float, 3> normal = intersection.transformedNormal;

                Float evaluatedAlphaX = alphaX.evaluate(intersection);
                Float evaluatedAlphaY = alphaY.evaluate(intersection);

                if (evaluatedAlphaX > constants::SPECULAR_ALPHA && evaluatedAlphaY > constants::SPECULAR_ALPHA) {
                    Vector<Float, 3> bitangent = cross(normal, intersection.transformedTangent);

                    Vector<Float, 3> v = -r.getDirection();

                    Vector<Float, 3> vLocal = Vector<Float, 3>(dot(v, intersection.transformedTangent), dot(v, bitangent), dot(v, normal));

                    Vector<Float, 3> vh = normalize(Vector<Float, 3>(evaluatedAlphaX * vLocal[0], evaluatedAlphaY * vLocal[1], vLocal[2]));

                    Float lengthSquared = vh[0] * vh[0] + vh[1] * vh[1];

                    Vector<Float, 3> t1 = lengthSquared > 0 ? Vector<Float, 3>(-vh[1], vh[0], 0) / std::sqrt(lengthSquared) : Vector<Float, 3>(1, 0, 0);
                    Vector<Float, 3> t2 = cross(vh, t1);

                    Float radius = std::sqrt(utils::randomFloat(state));
                    Float phi = 2 * constants::PI * utils::randomFloat(state);

                    Float t1Disk = radius * std::cos(phi);
                    Float t2Disk = radius * std::sin(phi);

                    Float s = Float(0.5) * (1 + vh[2]);

                    t2Disk = (1 - s) * std::sqrt(std::fmax(1 - t1Disk * t1Disk, Float(0))) + s * t2Disk;

                    Vector<Float, 3> nh = t1Disk * t1 + t2Disk * t2 + std::sqrt(std::fmax(1 - t1Disk * t1Disk - t2Disk * t2Disk, Float(0))) * vh;

                    Vector<Float, 3> nLocal = normalize(Vector<Float, 3>(evaluatedAlphaX * nh[0], evaluatedAlphaY * nh[1], std::fmax(nh[2], Float(0))));

                    normal = nLocal[0] * intersection.transformedTangent + nLocal[1] * bitangent + nLocal[2] * normal;
                }

                Float cosTheta = dot(normal, -r.getDirection());

                bool collapse = false;

                SampledSpectrum<Complex> n0Evaluated, n1Evaluated;

                for (int i = 0; i < (!collapsed ? constants::HERO_COUNT : 1); i++) {
                    Float lambda = r.getLambdas()[i];

                    n0Evaluated[i] = intersection.frontFacing ? (*n0)[lambda] : (*n1)[lambda];
                    n1Evaluated[i] = intersection.frontFacing ? (*n1)[lambda] : (*n0)[lambda];

                    if (n1Evaluated[i].imag() <= constants::ABSORPTIVE_EXTINCTION && (std::fabs(n0Evaluated[i].real() - n0Evaluated[0].real()) > constants::DISPERSIVE_DELTA || std::fabs(n1Evaluated[i].real() - n1Evaluated[0].real()) > constants::DISPERSIVE_DELTA)) collapse = true;
                }

                Float reflectance = 0;
                Float transmittance = 0;

                interface->fresnel(intersection, n0Evaluated[0], n1Evaluated[0], cosTheta, r.getLambdas()[0], reflectance, transmittance);

                if (!(reflectance + transmittance > 0)) {
                    probabilityDensity = SampledSpectrum<Float>(1);
                    radianceScale = 1;

                    return SampledSpectrum<Float>();
                }

                bool reflect = utils::randomFloat(state) * (reflectance + transmittance) < reflectance;
                bool absorptive = n1Evaluated[0].imag() > constants::ABSORPTIVE_EXTINCTION;

                Float ratio = !reflect && !absorptive ? n0Evaluated[0].real() / n1Evaluated[0].real() : 1;

                Vector<Float, 3> direction = reflect ? utils::reflected(r.getDirection(), normal) : utils::refracted(r.getDirection(), normal, ratio);

                if ((evaluatedAlphaX > constants::SPECULAR_ALPHA && evaluatedAlphaY > constants::SPECULAR_ALPHA) && (reflect ? dot(intersection.transformedNormal, direction) <= constants::GRAZING_COS : dot(intersection.transformedNormal, direction) >= -constants::GRAZING_COS)) {
                    probabilityDensity = SampledSpectrum<Float>(1);
                    radianceScale = 1;

                    return SampledSpectrum<Float>();
                }

                Vector<Float, 3> offset = intersection.geometricNormal * intersection.pointError;

                if (!reflect) offset *= -1;

                Ray rOut(intersection.transformedPoint + offset, direction, r.getLambdas(), reflect ? r.getMedium() : medium1);

                if (!reflect && collapse) collapsed = true;

                radianceScale = reflect ? 1 : ratio * ratio;

                Float weight = (reflectance + transmittance) / (reflect ? reflectance : transmittance);

                probabilityDensity = SampledSpectrum<Float>();

                SampledSpectrum<Float> attenuation;

                if ((evaluatedAlphaX > constants::SPECULAR_ALPHA && evaluatedAlphaY > constants::SPECULAR_ALPHA) && (reflect || std::fabs(n0Evaluated[0].real() - n1Evaluated[0].real()) > constants::DISPERSIVE_DELTA)) {
                    attenuation = evaluate(interface, intersection, r, rOut, probabilityDensity, collapsed);

                    if (!(probabilityDensity[0] > 0)) attenuation = SampledSpectrum<Float>();
                    else attenuation *= std::fabs(dot(intersection.transformedNormal, rOut.getDirection())) / probabilityDensity[0];
                }
                else
                    for (int i = 0; i < (!collapsed ? constants::HERO_COUNT : 1); i++) {
                        if (i > 0) {
                            interface->fresnel(intersection, n0Evaluated[i], n1Evaluated[i], cosTheta, r.getLambdas()[i], reflectance, transmittance);

                            absorptive = n1Evaluated[i].imag() > constants::ABSORPTIVE_EXTINCTION;

                            ratio = !reflect && !absorptive ? n0Evaluated[i].real() / n1Evaluated[i].real() : 1;
                        }

                        if (reflect) {
                            probabilityDensity[i] = reflectance + transmittance > 0 ? reflectance / (reflectance + transmittance) : 0;
                            attenuation[i] = weight * reflectance;
                        }
                        else {
                            probabilityDensity[i] = reflectance + transmittance > 0 ? transmittance / (reflectance + transmittance) : 0;
                            attenuation[i] = weight * transmittance * ratio * ratio;
                        }
                    }

                r = rOut;

                return attenuation;
            }
    };

    class CoatedMaterial {
        public:
            CoatedMaterial() : numLayers(0), n(nullptr), d(nullptr), substrate(nullptr) {}

            CoatedMaterial(int _numLayers, LinearSpectrum<Complex> ** _n, ScalarTexturePointer * _d, FresnelMaterial * _substrate) : numLayers(_numLayers), n(_n), d(_d), substrate(_substrate) {}

            LAMBDA_DEVICE bool isSpecular(const Intersection & intersection) const { return substrate->isSpecular(intersection); }

            LAMBDA_DEVICE SampledSpectrum<Float> sampleLambdas(const Intersection &, const SampledSpectrum<Float> & lambdas, SampledSpectrum<Float> &, bool, Random &) const { return lambdas; }

            LAMBDA_DEVICE SampledSpectrum<Float> evaluate(const Intersection & intersection, const Ray & rIn, const Ray & rOut, SampledSpectrum<Float> & probabilityDensity, bool collapsed) const { return substrate->evaluate(this, intersection, rIn, rOut, probabilityDensity, collapsed); }

            LAMBDA_DEVICE SampledSpectrum<Float> sample(const Intersection & intersection, Ray & r, MediumPointer medium1, SampledSpectrum<Float> & probabilityDensity, Float & radianceScale, bool & collapsed, Random & state) const { return substrate->sample(this, intersection, r, medium1, probabilityDensity, radianceScale, collapsed, state); }

            LAMBDA_DEVICE void fresnel(const Intersection & intersection, const Complex & nI, const Complex & nT, Float cosThetaI, Float lambda, Float & reflectance, Float & transmittance) const {
                bool absorptive = nT.imag() > constants::ABSORPTIVE_EXTINCTION;

                Complex cosThetaT = Complex(0);

                int jOffset = intersection.frontFacing ? 0 : numLayers - 1;
                int jSign = intersection.frontFacing ? 1 : -1;

                Complex n0 = nI;
                Complex n1 = (*n[jOffset])[lambda];

                Complex nSinThetaSquared = nI * nI * (1 - cosThetaI * cosThetaI);

                Complex cosCurrent = cosThetaI;
                Complex sinNext = nSinThetaSquared / (n1 * n1);
                Complex cosNext = sqrt(1 - sinNext);

                auto interfaceS = [&]() {
                    Complex r = (n0 * cosCurrent - n1 * cosNext) / (n0 * cosCurrent + n1 * cosNext);

                    Matrix<Complex, 2> interface(Complex(1), r, r, Complex(1));

                    interface /= Complex(2) * n0 * cosCurrent / (n0 * cosCurrent + n1 * cosNext);

                    return interface;
                };

                auto interfaceP = [&]() {
                    Complex r = (n1 * cosCurrent - n0 * cosNext) / (n1 * cosCurrent + n0 * cosNext);

                    Matrix<Complex, 2> interface(Complex(1), r, r, Complex(1));

                    interface /= Complex(2) * n0 * cosCurrent / (n1 * cosCurrent + n0 * cosNext);

                    return interface;
                };

                Matrix<Complex, 2> matrices[2];

                matrices[0] = interfaceS();
                matrices[1] = interfaceP();

                for (int i = 0; i < numLayers; i++) {
                    n0 = (*n[jOffset + jSign * i])[lambda];
                    n1 = i == numLayers - 1 ? nT : (*n[jOffset + jSign * (i + 1)])[lambda];

                    cosCurrent = cosNext;
                    sinNext = nSinThetaSquared / (n1 * n1);
                    cosNext = sqrt(1 - sinNext);

                    Complex phi = n0 * 2 * constants::PI / lambda * d[jOffset + jSign * i].evaluate(intersection) * cosCurrent;

                    Matrix<Complex, 2> propagation = Matrix<Complex, 2>(exp(Complex(0, -1) * phi), Complex(0), Complex(0), exp(Complex(0, 1) * phi));

                    matrices[0] *= propagation * interfaceS();
                    matrices[1] *= propagation * interfaceP();
                }

                cosThetaT = cosNext;

                Float R_s = abs(matrices[0](1, 0) / matrices[0](0, 0));
                Float R_p = abs(matrices[1](1, 0) / matrices[1](0, 0));

                Float T_s = 0;
                Float T_p = 0;

                if (!absorptive) {
                    T_s = abs(1 / matrices[0](0, 0));
                    T_p = abs(1 / matrices[1](0, 0));
                }

                R_s *= R_s;
                R_p *= R_p;

                reflectance = Float(0.5) * (R_s + R_p);

                if (!absorptive) {
                    Float factor = (nT.real() * cosThetaT.real()) / (nI.real() * cosThetaI);

                    T_s *= T_s * factor;
                    T_p *= T_p * factor;

                    transmittance = Float(0.5) * (T_s + T_p);
                }
                else transmittance = 0;
            }

        private:
            int numLayers;
            LinearSpectrum<Complex> ** n;
            ScalarTexturePointer * d;
            FresnelMaterial * substrate;
    };

    class EmissiveMaterial {
        public:
            EmissiveMaterial() {}

            EmissiveMaterial(SpectrumTexturePointer _emission) : emission(_emission) {}

            LAMBDA_HOST_DEVICE Float getAverage() const { return emission.getAverage(); }

            LAMBDA_DEVICE bool isSpecular(const Intersection &) const { return false; }

            LAMBDA_DEVICE SampledSpectrum<Float> sampleLambdas(const Intersection &, const SampledSpectrum<Float> & lambdas, SampledSpectrum<Float> &, bool, Random &) const { return lambdas; }

            LAMBDA_DEVICE SampledSpectrum<Float> evaluate(const Intersection & intersection, const Ray & rIn, const Ray &, SampledSpectrum<Float> &, bool collapsed) const { return evaluate(intersection, rIn, collapsed); }

            LAMBDA_DEVICE SampledSpectrum<Float> evaluate(const Intersection & intersection, const Ray & r, bool collapsed) const {
                SampledSpectrum<Float> evaluatedEmission;

                for (int i = 0; i < (!collapsed ? constants::HERO_COUNT : 1); i++) evaluatedEmission[i] = emission.evaluate(intersection, r.getLambdas()[i]);

                return evaluatedEmission;
            }

            LAMBDA_DEVICE SampledSpectrum<Float> sample(const Intersection &, Ray &, MediumPointer, SampledSpectrum<Float> &, Float &, bool &, Random &) const { return SampledSpectrum<Float>(); }

        private:
            SpectrumTexturePointer emission;
    };

    LAMBDA_DEVICE inline bool MaterialPointer::isSpecular(const Intersection & intersection) const { return dispatchDevice([&](auto * material) { return material->isSpecular(intersection); }); }

    LAMBDA_DEVICE inline SampledSpectrum<Float> MaterialPointer::sampleLambdas(const Intersection & intersection, const SampledSpectrum<Float> & lambdas, SampledSpectrum<Float> & probabilityDensity, bool collapsed, Random & state) const { return dispatchDevice([&](auto * material) { return material->sampleLambdas(intersection, lambdas, probabilityDensity, collapsed, state); }); }

    LAMBDA_DEVICE inline SampledSpectrum<Float> MaterialPointer::evaluate(const Intersection & intersection, const Ray & rIn, const Ray & rOut, SampledSpectrum<Float> & probabilityDensity, bool collapsed) const { return dispatchDevice([&](auto * material) { return material->evaluate(intersection, rIn, rOut, probabilityDensity, collapsed); }); }

    LAMBDA_DEVICE inline SampledSpectrum<Float> MaterialPointer::sample(const Intersection & intersection, Ray & r, MediumPointer medium1, SampledSpectrum<Float> & probabilityDensity, Float & radianceScale, bool & collapsed, Random & state) const { return dispatchDevice([&](auto * material) { return material->sample(intersection, r, medium1, probabilityDensity, radianceScale, collapsed, state); }); }
}