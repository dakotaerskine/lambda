#pragma once

#include "core/platform.h"
#include "core/pointer.h"

namespace lambda {
    class Cylinder;
    class Disk;
    class Patch;
    class Sphere;
    class Triangle;

    class MaterialPointer;
    class MediumPointer;
    class Random;
    class Ray;

    template <typename T, int N>
    requires ((std::is_arithmetic_v<T> || std::is_same_v<T, Complex>) && N > 0)
    class Vector;

    class ObjectPointer : public Pointer<Sphere, Disk, Cylinder, Triangle, Patch> {
        public:
            using Pointer::Pointer;

            Vector<Float, 3> getMin() const;

            Vector<Float, 3> getMax() const;

            Vector<Float, 3> getCenter() const;

            Float getRadius() const;

            LAMBDA_HOST_DEVICE MaterialPointer getMaterial() const;

            LAMBDA_DEVICE int getIndex() const;

            LAMBDA_DEVICE MediumPointer getMedium0() const;

            LAMBDA_DEVICE MediumPointer getMedium1() const;

            LAMBDA_DEVICE Float getArea() const;

            LAMBDA_DEVICE Float getProbabilityDensity(const Vector<Float, 3> & point, const Vector<Float, 3> & direction) const;

            LAMBDA_DEVICE Vector<Float, 3> sample(const Vector<Float, 3> & point, Float & sampledProbabilityDensity, Random & state) const;

            LAMBDA_DEVICE bool intersect(Intersection & intersection, const Ray & r) const;
    };
}