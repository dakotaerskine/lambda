#pragma once

#include <algorithm>
#include <map>
#include <numeric>
#include <type_traits>
#include <vector>

#include "core/constants.h"
#include "core/platform.h"
#include "geometry/intersection.h"
#include "math/ray.h"
#include "math/vector.h"
#include "pointer/object.h"

namespace lambda {
    class Instance;

    template <typename T>
    requires (std::is_same_v<T, ObjectPointer> || std::is_same_v<T, Instance *>)
    class BVHNode {
        public:
            BVHNode() : min(Vector<Float, 3>(constants::MAX, constants::MAX, constants::MAX)), max(Vector<Float, 3>(-constants::MAX, -constants::MAX, -constants::MAX)), elements(nullptr), count(0), power(0) {}

            BVHNode(const Vector<Float, 3> & _min, const Vector<Float, 3> & _max, int _count, Float _power) : min(_min), max(_max), elements(nullptr), count(_count), power(_power) {}

            BVHNode(const Vector<Float, 3> & _min, const Vector<Float, 3> & _max, T * _elements, int _count, Float _power) : min(_min), max(_max), elements(_elements), count(_count), power(_power) {}

            const Vector<Float, 3> & getMin() const { return min; }

            const Vector<Float, 3> & getMax() const { return max; }

            LAMBDA_HOST_DEVICE Float getPower() const { return power; }

            LAMBDA_DEVICE bool isLeaf() const { return elements != nullptr; }

            LAMBDA_DEVICE int getCount() const { return count; }

            LAMBDA_DEVICE std::conditional_t<std::is_pointer_v<T>, const std::remove_pointer_t<T> *, T> getElement(int i) const { return isLeaf() ? elements[i] : nullptr; }

            LAMBDA_DEVICE bool intersect(const Intersection & intersection, const Ray & r) const {
                Float t1 = 0, t2 = constants::MAX;

                for (int i = 0; i < 3; i++) {
                    Float inverseDirection = 1 / r.getDirection()[i];

                    Float tMin = (min[i] - r.getOrigin()[i]) * inverseDirection;
                    Float tMax = (max[i] - r.getOrigin()[i]) * inverseDirection;

                    if (inverseDirection < 0) {
                        Float temp = tMin;
                        tMin = tMax;
                        tMax = temp;
                    }

                    tMax *= 1 + 6 * constants::EPSILON_MACHINE;

                    t1 = std::fmax(tMin, t1);
                    t2 = std::fmin(tMax, t2);
                }

                if (t1 <= t2 && t2 >= 0 && t1 < intersection.t) return true;

                return false;
            }

        private:
            Vector<Float, 3> min, max;
            T * elements;
            int count;
            Float power;
    };
}