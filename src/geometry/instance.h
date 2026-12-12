#pragma once

#include "core/platform.h"
#include "core/utils.h"
#include "geometry/bvh.h"
#include "geometry/object.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/ray.h"
#include "math/transform.h"
#include "math/vector.h"
#include "pointer/medium.h"
#include "shading/material.h"

namespace lambda {
    class Instance {
        public:
            Instance() : objects(nullptr), count(0), node(nullptr), lightNode(nullptr) {}

            Instance(ObjectPointer * _objects, int _count, BVHNode<ObjectPointer> * _node, BVHNode<ObjectPointer> * _lightNode, MaterialPointer _material, MediumPointer _medium0, MediumPointer _medium1, const Vector<Float, 3> & translation, const Vector<Float, 3> & rotation, const Vector<Float, 3> & scale) : objects(_objects), count(_count), node(_node), lightNode(_lightNode), material(_material), medium0(_medium0), medium1(_medium1), transform(translation, rotation, scale) {}

            int getCount() const { return count; }

            Vector<Float, 3> getMin() const {
                Vector<Float, 3> bounds(constants::MAX, constants::MAX, constants::MAX);

                Vector<Float, 3> corner1 = node->getMin();
                Vector<Float, 3> corner2 = node->getMax();

                bounds = min(bounds, transform.pointToWorld(corner1));
                bounds = min(bounds, transform.pointToWorld(corner2));
                bounds = min(bounds, transform.pointToWorld(Vector<Float, 3>(corner1[0], corner1[1], corner2[2])));
                bounds = min(bounds, transform.pointToWorld(Vector<Float, 3>(corner1[0], corner2[1], corner1[2])));
                bounds = min(bounds, transform.pointToWorld(Vector<Float, 3>(corner1[0], corner2[1], corner2[2])));
                bounds = min(bounds, transform.pointToWorld(Vector<Float, 3>(corner2[0], corner1[1], corner1[2])));
                bounds = min(bounds, transform.pointToWorld(Vector<Float, 3>(corner2[0], corner1[1], corner2[2])));
                bounds = min(bounds, transform.pointToWorld(Vector<Float, 3>(corner2[0], corner2[1], corner1[2])));

                return bounds;
            }

            Vector<Float, 3> getMax() const {
                Vector<Float, 3> bounds(-constants::MAX, -constants::MAX, -constants::MAX);

                Vector<Float, 3> corner1 = node->getMin();
                Vector<Float, 3> corner2 = node->getMax();

                bounds = max(bounds, transform.pointToWorld(corner1));
                bounds = max(bounds, transform.pointToWorld(corner2));
                bounds = max(bounds, transform.pointToWorld(Vector<Float, 3>(corner1[0], corner1[1], corner2[2])));
                bounds = max(bounds, transform.pointToWorld(Vector<Float, 3>(corner1[0], corner2[1], corner1[2])));
                bounds = max(bounds, transform.pointToWorld(Vector<Float, 3>(corner1[0], corner2[1], corner2[2])));
                bounds = max(bounds, transform.pointToWorld(Vector<Float, 3>(corner2[0], corner1[1], corner1[2])));
                bounds = max(bounds, transform.pointToWorld(Vector<Float, 3>(corner2[0], corner1[1], corner2[2])));
                bounds = max(bounds, transform.pointToWorld(Vector<Float, 3>(corner2[0], corner2[1], corner1[2])));

                return bounds;
            }

            Vector<Float, 3> getCenter() const { return transform.pointToWorld(Float(0.5) * (node->getMin() + node->getMax())); }

            Vector<Float, 3> getCenter(int i) const { return transform.pointToWorld(objects[i].getCenter()); }

            Float getRadius(int i) const { return objects[i].getRadius() * std::fmax(transform.scale(0), std::fmax(transform.scale(1), transform.scale(2))); }

            LAMBDA_HOST_DEVICE MaterialPointer getMaterial(int i) const { return material ? material : objects[i].getMaterial(); }

            LAMBDA_HOST_DEVICE Float getPower() const {
                const EmissiveMaterial * emissiveMaterial = cast<EmissiveMaterial>(material);

                if (material && !emissiveMaterial) return 0;

                return lightNode->getPower() * transform.scaleSquared(0) * (material ? emissiveMaterial->getAverage() : 1);
            }

            LAMBDA_DEVICE MediumPointer getMedium0(int i) const { return medium0 ? medium0 : objects[i].getMedium0(); }

            LAMBDA_DEVICE MediumPointer getMedium1(int i) const { return medium1 ? medium1 : objects[i].getMedium1(); }

            LAMBDA_DEVICE Float getPower(int i) const {
                const EmissiveMaterial * emissiveMaterial = cast<EmissiveMaterial>(getMaterial(i));

                if (!emissiveMaterial) return 0;

                return objects[i].getArea() * transform.scaleSquared(0) * emissiveMaterial->getAverage();
            }

            LAMBDA_DEVICE Float getProbabilityDensity(int i, const Vector<Float, 3> & point, const Vector<Float, 3> & direction) const { return objects[i].getProbabilityDensity(transform.pointToLocal(point), normalize(transform.vectorToLocal(direction))); }

            LAMBDA_DEVICE bool intersect(int i, Intersection & intersection, const Ray & r) const {
                if (objects[i].intersect(intersection, transform.rayToLocal(r))) {
                    toWorld(intersection, r);

                    return true;
                }

                return false;
            }

            LAMBDA_DEVICE bool hit(Intersection & intersection, const Ray & r) const { return hit<false>(intersection, r, nullptr, -1); }

            LAMBDA_DEVICE bool hit(Intersection & intersection, const Ray & r, const Instance * occludedInstance, int occludedObjectIndex) const { return hit<true>(intersection, r, occludedInstance, occludedObjectIndex); }

            LAMBDA_DEVICE Vector<Float, 3> sampleLight(const Vector<Float, 3> & point, Float & probabilityDensity, int & objectIndex, Random & state) const {
                const BVHNode<ObjectPointer> * current = lightNode;

                Float totalPower = current->getPower();

                Float targetPower = totalPower * utils::randomFloat(state);

                while (!current->isLeaf()) {
                    const BVHNode<ObjectPointer> * left = current + 1;
                    const BVHNode<ObjectPointer> * right = current + current->getCount();

                    Float leftPower = left->getPower();

                    if (targetPower < leftPower) current = left;
                    else {
                        targetPower -= leftPower;

                        current = right;
                    }
                }

                for (int i = 0; i < current->getCount(); i++) {
                    objectIndex = current->getElement(i).getIndex();

                    Float objectPower = objects[objectIndex].getArea() * (material ? 1 : cast<EmissiveMaterial>(objects[objectIndex].getMaterial())->getAverage());

                    if (targetPower < objectPower || i == current->getCount() - 1) break;

                    targetPower -= objectPower;
                }

                return normalize(transform.vectorToWorld(objects[objectIndex].sample(transform.pointToLocal(point), probabilityDensity, state)));
            }

        private:
            ObjectPointer * objects;
            int count;
            BVHNode<ObjectPointer> * node, * lightNode;
            MaterialPointer material;
            MediumPointer medium0, medium1;
            Transform transform;

            LAMBDA_DEVICE void toWorld(Intersection & intersection, const Ray & r) const {
                intersection.instance = this;
                intersection.transformedPoint = transform.pointToWorld(intersection.point);
                intersection.transformedNormal = transform.normalToWorld(intersection.normal);
                intersection.transformedTangent = normalize(transform.vectorToWorld(intersection.tangent));
                intersection.geometricNormal = transform.normalToWorld(intersection.geometricNormal);
                intersection.pointError = pointError(r.getOrigin(), intersection.point, intersection.transformedPoint, transform.scaleSquared());
                intersection.useTransformed = material != nullptr;
                intersection.frontFacing = dot(r.getDirection(), intersection.transformedNormal) < 0;
                if (!intersection.frontFacing) intersection.transformedNormal *= -1;
                if (dot(r.getDirection(), intersection.geometricNormal) >= 0) intersection.geometricNormal *= -1;
            }

            template <bool occluded>
            LAMBDA_DEVICE bool hit(Intersection & intersection, const Ray & r, const Instance * occludedInstance, int occludedObjectIndex) const {
                const BVHNode<ObjectPointer> * stack[constants::BVH_MAX_DEPTH + 1];
                int stackSize = 0;

                stack[stackSize++] = node;

                Ray transformedRay = transform.rayToLocal(r);

                bool hitObject = false;

                while (stackSize > 0) {
                    const BVHNode<ObjectPointer> * current = stack[--stackSize];

                    if (!current->intersect(intersection, transformedRay)) continue;

                    if (current->isLeaf())
                        for (int i = 0; i < current->getCount(); i++) {
                            ObjectPointer object = current->getElement(i);

                            if constexpr (occluded) {
                                if ((this == occludedInstance && object.getIndex() == occludedObjectIndex) || (!material && !object.getMaterial())) continue;

                                if (object.intersect(intersection, transformedRay)) return true;
                            }
                            else if (object.intersect(intersection, transformedRay)) hitObject = true;
                        }
                    else {
                        stack[stackSize++] = current + 1;
                        stack[stackSize++] = current + current->getCount();
                    }
                }

                if (hitObject) toWorld(intersection, r);

                return hitObject;
            }

            LAMBDA_DEVICE static Float pointError(const Vector<Float, 3> & origin, const Vector<Float, 3> & point, const Vector<Float, 3> & transformedPoint, const Vector<Float, 3> & scaleSquared) {
                Float maxScale = std::sqrt(std::fmax(std::fabs(scaleSquared[0]), std::fmax(std::fabs(scaleSquared[1]), std::fabs(scaleSquared[2]))));

                Float magnitude = 0;

                for (int i = 0; i < 3; i++) {
                    magnitude = std::fmax(magnitude, std::fabs(origin[i]));
                    magnitude = std::fmax(magnitude, std::fabs(transformedPoint[i]));
                    magnitude = std::fmax(magnitude, std::fabs(point[i]) * maxScale);
                }

                return constants::POINT_ERROR_SCALE * constants::EPSILON_MACHINE * magnitude;
            }
    };
}