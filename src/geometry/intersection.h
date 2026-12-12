#pragma once

#include "core/constants.h"
#include "core/platform.h"
#include "math/vector.h"

namespace lambda {
    class Instance;

    class Intersection {
        public:
            LAMBDA_DEVICE Intersection() : instance(nullptr), index(-1), t(constants::MAX), pointError(0), frontFacing(true), useTransformed(false), isSurface(true) {}

            const Instance * instance;
            int index;
            Float t;
            Vector<Float, 3> point, normal, tangent, transformedPoint, transformedNormal, transformedTangent, geometricNormal;
            Vector<Float, 2> textureCoordinate;
            Float pointError;
            bool frontFacing, useTransformed, isSurface;
    };
}