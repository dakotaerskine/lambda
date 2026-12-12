#pragma once

#include "core/constants.h"
#include "core/platform.h"
#include "core/utils.h"
#include "geometry/intersection.h"
#include "math/ray.h"
#include "math/spectrum.h"
#include "pointer/medium.h"
#include "shading/fluorophore.h"

namespace lambda {
    class HomogeneousMedium {
        public:
            HomogeneousMedium() : sigmaA(nullptr), sigmaS(nullptr), g(0), fluorophore(nullptr) {}

            HomogeneousMedium(LinearSpectrum<Float> * _sigmaA, LinearSpectrum<Float> * _sigmaS, Float _g, Fluorophore * _fluorophore) : sigmaA(_sigmaA), sigmaS(_sigmaS), g(_g), fluorophore(_fluorophore) {}

            LAMBDA_DEVICE SampledSpectrum<Float> sampleLambdas(const SampledSpectrum<Float> & lambdas, SampledSpectrum<Float> & probabilityDensity, bool collapsed, Random & state) const {
                if (!fluorophore) return lambdas;

                SampledSpectrum<Float> lambdasExcitation = lambdas;

                for (int i = 0; i < (!collapsed ? constants::HERO_COUNT : 1); i++) {
                    Float lambdaEmission = lambdas[i];

                    lambdasExcitation[i] = fluorophore->sample(lambdaEmission, (*sigmaS)[lambdaEmission], probabilityDensity[i], state);
                }

                return lambdasExcitation;
            }

            LAMBDA_DEVICE SampledSpectrum<Float> transmittance(const Intersection & intersection, const Ray & r, bool collapsed) const {
                SampledSpectrum<Float> attenuation;

                for (int i = 0; i < (!collapsed ? constants::HERO_COUNT : 1); i++) {
                    Float lambda = r.getLambdas()[i];

                    Float sigmaT = (*sigmaA)[lambda] + (*sigmaS)[lambda];

                    if (fluorophore) sigmaT += fluorophore->outShift(lambda);

                    if (intersection.t >= constants::MAX) attenuation[i] = sigmaT > 0 ? 0 : 1;
                    else attenuation[i] = std::exp(-intersection.t * sigmaT);
                }

                return attenuation;
            }

            LAMBDA_DEVICE SampledSpectrum<Float> sampleDistance(Intersection & intersection, const Ray & r, SampledSpectrum<Float> & probabilityDensity, bool collapsed, Random & state) const {
                SampledSpectrum<Float> evaluatedSigmaS, evaluatedSigmaT;

                for (int i = 0; i < (!collapsed ? constants::HERO_COUNT : 1); i++) {
                    Float lambda = r.getLambdas()[i];

                    evaluatedSigmaS[i] = (*sigmaS)[lambda];
                    evaluatedSigmaT[i] = (*sigmaA)[lambda] + evaluatedSigmaS[i];

                    if (fluorophore) {
                        evaluatedSigmaS[i] += fluorophore->inShift(lambda);
                        evaluatedSigmaT[i] += fluorophore->outShift(lambda);
                    }
                }

                Float d = intersection.t;
                Float u = utils::randomFloat(state);
                Float t = constants::MAX;

                if (d >= constants::MAX) {
                    if (evaluatedSigmaT[0] > 0) t = -std::log(1 - u) / evaluatedSigmaT[0];
                }
                else if (!(evaluatedSigmaS[0] > 0)) t = d;
                else if (evaluatedSigmaT[0] > 0) {
                    Float factor = 1 - u * (1 + (evaluatedSigmaT[0] / evaluatedSigmaS[0] - 1) * std::exp(-d * evaluatedSigmaT[0]));

                    t = factor > 0 ? -std::log(factor) / evaluatedSigmaT[0] : d;
                }
                else t = u * (d * evaluatedSigmaS[0] + 1) / evaluatedSigmaS[0];

                bool isSurface = t >= d;

                if (isSurface) t = d;
                else {
                    intersection = Intersection();

                    intersection.t = t;
                    intersection.transformedPoint = r.at(t);
                    intersection.isSurface = false;
                }

                for (int i = 0; i < (!collapsed ? constants::HERO_COUNT : 1); i++)
                    if (d >= constants::MAX) probabilityDensity[i] = !isSurface ? evaluatedSigmaT[i] * std::exp(-t * evaluatedSigmaT[i]) : 1;
                    else {
                        Float weight = evaluatedSigmaT[i] > 0 ? (evaluatedSigmaS[i] + (evaluatedSigmaT[i] - evaluatedSigmaS[i]) * std::exp(-d * evaluatedSigmaT[i])) / evaluatedSigmaT[i] : d * evaluatedSigmaS[i] + 1;

                        probabilityDensity[i] = weight > 0 ? (!isSurface ? evaluatedSigmaS[i] * std::exp(-t * evaluatedSigmaT[i]) : std::exp(-d * evaluatedSigmaT[i])) / weight : 0;
                    }

                if (!(probabilityDensity[0] > 0)) return SampledSpectrum<Float>();

                return transmittance(intersection, r, collapsed) / probabilityDensity[0];
            }

            LAMBDA_DEVICE SampledSpectrum<Float> evaluate(const Ray & rIn, const Ray & rOut, SampledSpectrum<Float> & probabilityDensity, bool collapsed) const {
                if (std::fabs(g) <= constants::ISOTROPIC_G) probabilityDensity = SampledSpectrum<Float>(1 / (4 * constants::PI));
                else {
                    Float c = dot(-rIn.getDirection(), rOut.getDirection());

                    Float d = g >= 0 ? (1 - g) * (1 - g) + 2 * g * (1 + c) : (1 + g) * (1 + g) - 2 * g * (1 - c);

                    probabilityDensity = SampledSpectrum<Float>((1 - g * g) / (4 * constants::PI * d * std::sqrt(d)));
                }

                SampledSpectrum<Float> attenuation;

                for (int i = 0; i < (!collapsed ? constants::HERO_COUNT : 1); i++) {
                    Float lambdaExcitation = rOut.getLambdas()[i];
                    Float lambdaEmission = rIn.getLambdas()[i];

                    Float evaluatedSigmaS = (*sigmaS)[lambdaEmission];

                    attenuation[i] = fluorophore ? fluorophore->evaluate(lambdaExcitation, lambdaEmission, evaluatedSigmaS) : evaluatedSigmaS;
                }

                return attenuation * probabilityDensity;
            }

            LAMBDA_DEVICE SampledSpectrum<Float> sample(const Intersection & intersection, Ray & r, SampledSpectrum<Float> & probabilityDensity, bool collapsed, Random & state) const {
                Float cosTheta = 0;

                if (std::fabs(g) <= constants::ISOTROPIC_G) cosTheta = 1 - 2 * utils::randomFloat(state);
                else {
                    Float g2 = g * g;

                    Float term = (1 - g2) / (1 - g + 2 * g * utils::randomFloat(state));

                    cosTheta = -(1 + g2 - term * term) / (2 * g);
                }

                Float sinTheta = std::sqrt(std::fmax(Float(0), 1 - cosTheta * cosTheta));

                Float phi = 2 * constants::PI * utils::randomFloat(state);

                Vector<Float, 3> vIn = -r.getDirection();

                Vector<Float, 3> tangent = (std::fabs(vIn[0]) > std::fabs(vIn[1])) ? normalize(Vector<Float, 3>(-vIn[2], 0, vIn[0])) : normalize(Vector<Float, 3>(0, vIn[2], -vIn[1]));
                Vector<Float, 3> bitangent = cross(vIn, tangent);

                Vector<Float, 3> direction = tangent * (sinTheta * std::cos(phi)) + bitangent * (sinTheta * std::sin(phi)) - r.getDirection() * (cosTheta);

                SampledSpectrum<Float> lambdas = r.getLambdas();
                SampledSpectrum<Float> shiftProbabilityDensity(1);

                lambdas = sampleLambdas(lambdas, shiftProbabilityDensity, collapsed, state);

                Ray rOut(intersection.transformedPoint, direction, lambdas, r.getMedium());

                SampledSpectrum<Float> attenuation = evaluate(r, rOut, probabilityDensity, collapsed);

                r = rOut;

                if (!(probabilityDensity[0] > 0)) return SampledSpectrum<Float>();

                for (int i = 0; i < (!collapsed ? constants::HERO_COUNT : 1); i++)
                    if (!(shiftProbabilityDensity[i] > 0)) return SampledSpectrum<Float>();

                return attenuation / (probabilityDensity[0] * shiftProbabilityDensity);
            }

        private:
            LinearSpectrum<Float> * sigmaA, * sigmaS;
            Float g;
            Fluorophore * fluorophore;
    };

    LAMBDA_DEVICE inline SampledSpectrum<Float> MediumPointer::sampleLambdas(const SampledSpectrum<Float> & lambdas, SampledSpectrum<Float> & probabilityDensity, bool collapsed, Random & state) const { return dispatchDevice([&](auto * medium) { return medium->sampleLambdas(lambdas, probabilityDensity, collapsed, state); }); }

    LAMBDA_DEVICE inline SampledSpectrum<Float> MediumPointer::transmittance(const Intersection & intersection, const Ray & r, bool collapsed) const { return dispatchDevice([&](auto * medium) { return medium->transmittance(intersection, r, collapsed); }); }

    LAMBDA_DEVICE inline SampledSpectrum<Float> MediumPointer::sampleDistance(Intersection & intersection, const Ray & r, SampledSpectrum<Float> & probabilityDensity, bool collapsed, Random & state) const { return dispatchDevice([&](auto * medium) { return medium->sampleDistance(intersection, r, probabilityDensity, collapsed, state); }); }

    LAMBDA_DEVICE inline SampledSpectrum<Float> MediumPointer::evaluate(const Ray & rIn, const Ray & rOut, SampledSpectrum<Float> & probabilityDensity, bool collapsed) const { return dispatchDevice([&](auto * medium) { return medium->evaluate(rIn, rOut, probabilityDensity, collapsed); }); }

    LAMBDA_DEVICE inline SampledSpectrum<Float> MediumPointer::sample(const Intersection & intersection, Ray & r, SampledSpectrum<Float> & probabilityDensity, bool collapsed, Random & state) const { return dispatchDevice([&](auto * medium) { return medium->sample(intersection, r, probabilityDensity, collapsed, state); }); }
}