#include <cmath>
#include <vector>

#include <gtest/gtest.h>

#include "core/constants.h"
#include "core/utils.h"
#include "geometry/background.h"
#include "geometry/bvh.h"
#include "geometry/instance.h"
#include "geometry/intersection.h"
#include "geometry/mesh.h"
#include "geometry/object.h"
#include "geometry/scene.h"
#include "test/test.h"
#include "test/tolerances.h"

namespace lambda {
    namespace {
        class MeshTest : public RandomizedTest {};

        TEST_F(MeshTest, TriangleVertices) {
            Vector<Float, 3> vertices[4] = {Vector<Float, 3>(), Vector<Float, 3>(1, 0, 0), Vector<Float, 3>(0, 1, 0), Vector<Float, 3>(1, 1, 0)};
            Vector<int, 3> faces[2] = {Vector<int, 3>(0, 1, 2), Vector<int, 3>(1, 3, 2)};

            Mesh<3> mesh(2, vertices, nullptr, nullptr, faces);

            expectEqual(mesh.getVertex(0, 1), vertices[1]);
            expectEqual(mesh.getVertex(1, 0), vertices[1]);
            expectEqual(mesh.getVertex(1, 1), vertices[3]);
            expectEqual(mesh.getVertex(1, 2), vertices[2]);
        }

        TEST_F(MeshTest, TriangleCornerOutOfRangeIsZero) {
            Vector<Float, 3> vertices[3] = {Vector<Float, 3>(1, 0, 0), Vector<Float, 3>(1, 1, 0), Vector<Float, 3>(1, 0, 1)};
            Vector<int, 3> faces[1] = {Vector<int, 3>(0, 1, 2)};

            Mesh<3> mesh(1, vertices, nullptr, nullptr, faces);

            expectEqual(mesh.getVertex(0, 3), Vector<Float, 3>());
            expectEqual(mesh.getVertex(0, -1), Vector<Float, 3>());
        }

        TEST_F(MeshTest, QuadVertices) {
            Vector<Float, 3> vertices[4] = {Vector<Float, 3>(), Vector<Float, 3>(1, 0, 0), Vector<Float, 3>(1, 1, 0), Vector<Float, 3>(0, 1, 0)};
            Vector<int, 4> faces[1] = {Vector<int, 4>(3, 2, 1, 0)};

            Mesh<4> mesh(1, vertices, nullptr, nullptr, faces);

            for (int j = 0; j < 4; j++) expectEqual(mesh.getVertex(0, j), vertices[3 - j]);

            expectEqual(mesh.getVertex(0, 4), Vector<Float, 3>());
        }

        TEST_F(MeshTest, MissingAttributesAreReportedAndZero) {
            Vector<Float, 3> vertices[3] = {Vector<Float, 3>(), Vector<Float, 3>(1, 0, 0), Vector<Float, 3>(0, 1, 0)};
            Vector<int, 3> faces[1] = {Vector<int, 3>(0, 1, 2)};

            Mesh<3> mesh(1, vertices, nullptr, nullptr, faces);

            EXPECT_FALSE(mesh.hasNormals());
            EXPECT_FALSE(mesh.hasTextureCoordinates());

            expectEqual(mesh.getNormal(0, 0), Vector<Float, 3>());
            expectEqual(mesh.getTextureCoordinate(0, 0), Vector<Float, 2>());
        }

        TEST_F(MeshTest, TriangleAttributesFollowFaceIndices) {
            Vector<Float, 3> vertices[4] = {Vector<Float, 3>(), Vector<Float, 3>(1, 0, 0), Vector<Float, 3>(0, 1, 0), Vector<Float, 3>(1, 1, 0)};
            Vector<Float, 3> normals[4] = {Vector<Float, 3>(0, 0, 1), Vector<Float, 3>(0, 1, 0), Vector<Float, 3>(1, 0, 0), Vector<Float, 3>(0, 0, -1)};
            Vector<Float, 2> coordinates[4] = {Vector<Float, 2>(), Vector<Float, 2>(1, 0), Vector<Float, 2>(0, 1), Vector<Float, 2>(1, 1)};
            Vector<int, 3> faces[2] = {Vector<int, 3>(0, 1, 2), Vector<int, 3>(1, 3, 2)};

            Mesh<3> mesh(2, vertices, normals, coordinates, faces);

            EXPECT_TRUE(mesh.hasNormals());
            EXPECT_TRUE(mesh.hasTextureCoordinates());

            expectEqual(mesh.getNormal(1, 1), normals[3]);
            expectEqual(mesh.getTextureCoordinate(1, 1), coordinates[3]);
            expectEqual(mesh.getNormal(1, 3), Vector<Float, 3>());
            expectEqual(mesh.getTextureCoordinate(1, 3), Vector<Float, 2>());
        }

        TEST_F(MeshTest, QuadAttributesFollowFaceIndices) {
            Vector<Float, 3> vertices[4] = {Vector<Float, 3>(), Vector<Float, 3>(1, 0, 0), Vector<Float, 3>(1, 1, 0), Vector<Float, 3>(0, 1, 0)};
            Vector<Float, 3> normals[4] = {Vector<Float, 3>(0, 0, 1), Vector<Float, 3>(0, 1, 0), Vector<Float, 3>(1, 0, 0), Vector<Float, 3>(0, 0, -1)};
            Vector<Float, 2> coordinates[4] = {Vector<Float, 2>(), Vector<Float, 2>(1, 0), Vector<Float, 2>(1, 1), Vector<Float, 2>(0, 1)};
            Vector<int, 4> faces[1] = {Vector<int, 4>(0, 1, 2, 3)};

            Mesh<4> mesh(1, vertices, normals, coordinates, faces);

            EXPECT_TRUE(mesh.hasNormals());
            EXPECT_TRUE(mesh.hasTextureCoordinates());

            expectEqual(mesh.getNormal(0, 2), normals[2]);
            expectEqual(mesh.getTextureCoordinate(0, 3), coordinates[3]);
        }

        class ObjectTest : public RandomizedTest {
            protected:
                Mesh<3> triangle;
                Mesh<4> quad;

                void SetUp() override {
                    Vector<Float, 3> triangleVertices[3] = {Vector<Float, 3>(), Vector<Float, 3>(1, 0, 0), Vector<Float, 3>(0, 1, 0)};
                    Vector<int, 3> triangleFaces[1] = {Vector<int, 3>(0, 1, 2)};

                    triangle = Mesh<3>(1, allocator.allocate(triangleVertices, 3), nullptr, nullptr, allocator.allocate(triangleFaces, 1));

                    Vector<Float, 3> quadVertices[4] = {Vector<Float, 3>(), Vector<Float, 3>(1, 0, 0), Vector<Float, 3>(1, 1, 0), Vector<Float, 3>(0, 1, 0)};
                    Vector<int, 4> quadFaces[1] = {Vector<int, 4>(0, 1, 2, 3)};

                    quad = Mesh<4>(1, allocator.allocate(quadVertices, 4), nullptr, nullptr, allocator.allocate(quadFaces, 1));
                }

                Ray makeRay(const Vector<Float, 3> & origin, const Vector<Float, 3> & direction) { return Ray(origin, direction, SampledSpectrum<Float>(550), nullptr); }

                void expectSamplingConsistency(ObjectPointer object, const Vector<Float, 3> & point) {
                    Float sum = 0;
                    Float sumSquared = 0;

                    for (int i = 0; i < 50000; i++) {
                        Float value = object.getProbabilityDensity(point, utils::randomUnitVector(state)) * 4 * constants::PI;

                        sum += value;
                        sumSquared += value * value;
                    }

                    Float mean = sum / 50000;
                    Float variance = std::fmax(sumSquared / 50000 - mean * mean, Float(0));

                    EXPECT_NEAR(mean, 1, 5 * std::sqrt(variance / 50000) + tolerances::COARSE);

                    int hits = 0;
                    int consistent = 0;
                    int samples = 0;

                    for (int i = 0; i < 2000; i++) {
                        Float probabilityDensity = 0;

                        Vector<Float, 3> direction = object.sample(point, probabilityDensity, state);

                        if (!(probabilityDensity > 0)) continue;

                        samples++;

                        EXPECT_NEAR(direction.length(), 1, tolerances::ACCUMULATED);

                        if (std::fabs(object.getProbabilityDensity(point, direction) / probabilityDensity - 1) <= Float(0.02)) consistent++;

                        Intersection hit;

                        if (object.intersect(hit, makeRay(point, direction))) hits++;
                    }

                    EXPECT_GT(samples, 1000);
                    EXPECT_GE(hits, samples * 99 / 100);
                    EXPECT_GE(consistent, samples * 98 / 100);
                }

                void expectBoundsContainSurface(ObjectPointer object, const Vector<Float, 3> & target) {
                    Vector<Float, 3> padding(Float(1e-3));

                    for (int i = 0; i < 2000; i++) {
                        Vector<Float, 3> origin = target + 10 * utils::randomUnitVector(state);

                        Intersection hit;

                        if (!object.intersect(hit, makeRay(origin, target + utils::randomUnitVector(state) - origin))) continue;

                        for (int j = 0; j < 3; j++) {
                            EXPECT_GE(hit.point[j], object.getMin()[j] - padding[j]);
                            EXPECT_LE(hit.point[j], object.getMax()[j] + padding[j]);
                        }
                    }
                }

                template <typename T>
                void expectMatchesDirect(ObjectPointer pointer, const T & object) {
                    Vector<Float, 3> point(Float(0.25), Float(2.25), 4);
                    Vector<Float, 3> direction = normalize(Vector<Float, 3>(0, -2, -4));

                    expectEqual(pointer.getMin(), object.getMin());
                    expectEqual(pointer.getMax(), object.getMax());
                    expectEqual(pointer.getCenter(), object.getCenter());

                    EXPECT_EQ(pointer.getRadius(), object.getRadius());
                    EXPECT_EQ(pointer.getMaterial(), object.getMaterial());
                    EXPECT_EQ(pointer.getIndex(), object.getIndex());
                    EXPECT_EQ(pointer.getMedium0(), object.getMedium0());
                    EXPECT_EQ(pointer.getMedium1(), object.getMedium1());
                    EXPECT_EQ(pointer.getArea(), object.getArea());

                    Float density = object.getProbabilityDensity(point, direction);

                    EXPECT_GT(density, 0);
                    EXPECT_EQ(pointer.getProbabilityDensity(point, direction), density);

                    Random pointerState = state;
                    Random directState = state;

                    Float pointerDensity = 0;
                    Float directDensity = 0;

                    expectEqual(pointer.sample(point, pointerDensity, pointerState), object.sample(point, directDensity, directState));

                    EXPECT_EQ(pointerDensity, directDensity);

                    Intersection pointerHit;
                    Intersection directHit;

                    Ray r = makeRay(point, direction);

                    bool pointerIntersected = pointer.intersect(pointerHit, r);
                    bool directIntersected = object.intersect(directHit, r);

                    EXPECT_TRUE(directIntersected);
                    EXPECT_EQ(pointerIntersected, directIntersected);
                    EXPECT_EQ(pointerHit.t, directHit.t);
                    EXPECT_EQ(pointerHit.index, directHit.index);
                }
        };

        TEST_F(ObjectTest, ObjectPointerDispatchesToTheWrappedType) {
            MaterialPointer materials[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
            MediumPointer media[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};

            for (int i = 0; i < 5; i++) {
                materials[i] = allocator.make(DiffuseMaterial(makeSpectrumTexture(Float(0.1) * Float(i + 1)), nullptr));
                media[i] = allocator.make(HomogeneousMedium(makeSpectrum(Float(i)), makeSpectrum(Float(i + 1)), 0, nullptr));
            }

            Sphere * sphere = allocator.make(Sphere(0, materials[0], media[0], media[1], Float(1.5)));
            Disk * disk = allocator.make(Disk(1, materials[1], media[1], media[2], 2));
            Cylinder * cylinder = allocator.make(Cylinder(2, materials[2], media[2], media[3], 1, 3));
            Triangle * flat = allocator.make(Triangle(3, materials[3], media[3], media[4], &triangle, 0));
            Patch * patch = allocator.make(Patch(4, materials[4], media[4], media[0], &quad, 0));

            expectMatchesDirect(sphere, *sphere);
            expectMatchesDirect(disk, *disk);
            expectMatchesDirect(cylinder, *cylinder);
            expectMatchesDirect(flat, *flat);
            expectMatchesDirect(patch, *patch);
        }

        TEST_F(ObjectTest, SphereGeometry) {
            Sphere sphere(0, nullptr, nullptr, nullptr, 2);

            expectEqual(sphere.getMin(), Vector<Float, 3>(-2, -2, -2));
            expectEqual(sphere.getMax(), Vector<Float, 3>(2, 2, 2));
            expectNear(sphere.getCenter(), Vector<Float, 3>());

            EXPECT_NEAR(sphere.getRadius(), 2, tolerances::STANDARD);
            EXPECT_NEAR(sphere.getArea(), 16 * constants::PI, tolerances::COARSE);
        }

        TEST_F(ObjectTest, StoresMaterialAndMedia) {
            MaterialPointer material = allocator.make(DiffuseMaterial(makeSpectrumTexture(Float(0.5)), nullptr));
            MediumPointer inside = allocator.make(HomogeneousMedium(makeSpectrum(0), makeSpectrum(1), 0, nullptr));
            MediumPointer outside = allocator.make(HomogeneousMedium(makeSpectrum(1), makeSpectrum(0), 0, nullptr));

            Sphere object(0, material, inside, outside, 1);

            EXPECT_EQ(object.getMaterial(), material);
            EXPECT_EQ(object.getMedium0(), inside);
            EXPECT_EQ(object.getMedium1(), outside);

            Sphere bare(0, nullptr, nullptr, nullptr, 1);

            EXPECT_EQ(bare.getMaterial(), nullptr);
            EXPECT_EQ(bare.getMedium0(), nullptr);
            EXPECT_EQ(bare.getMedium1(), nullptr);
        }

        TEST_F(ObjectTest, SphereIntersectionFromOutside) {
            Sphere sphere(0, nullptr, nullptr, nullptr, 2);

            Intersection hit;

            ASSERT_TRUE(sphere.intersect(hit, makeRay(Vector<Float, 3>(0, 0, -5), Vector<Float, 3>(0, 0, 1))));

            EXPECT_NEAR(hit.t, 3, tolerances::ACCUMULATED);
            EXPECT_EQ(hit.index, 0);
            EXPECT_TRUE(hit.isSurface);

            expectNear(hit.point, Vector<Float, 3>(0, 0, -2), tolerances::ACCUMULATED);
            expectNear(hit.normal, Vector<Float, 3>(0, 0, -1), tolerances::ACCUMULATED);
            expectNear(hit.geometricNormal, Vector<Float, 3>(0, 0, -1), tolerances::ACCUMULATED);

            EXPECT_NEAR(hit.textureCoordinate[0], Float(0.25), tolerances::ACCUMULATED);
            EXPECT_NEAR(hit.textureCoordinate[1], Float(0.5), tolerances::ACCUMULATED);
        }

        TEST_F(ObjectTest, SphereIntersectionFromInside) {
            Sphere sphere(0, nullptr, nullptr, nullptr, 2);

            Intersection hit;

            ASSERT_TRUE(sphere.intersect(hit, makeRay(Vector<Float, 3>(), Vector<Float, 3>(0, 0, 1))));

            EXPECT_NEAR(hit.t, 2, tolerances::ACCUMULATED);

            expectNear(hit.normal, Vector<Float, 3>(0, 0, 1), tolerances::ACCUMULATED);
        }

        TEST_F(ObjectTest, SphereIntersectionScalesWithDirectionLength) {
            Sphere sphere(0, nullptr, nullptr, nullptr, 2);

            Intersection hit;

            ASSERT_TRUE(sphere.intersect(hit, makeRay(Vector<Float, 3>(0, 0, -5), Vector<Float, 3>(0, 0, 2))));

            EXPECT_NEAR(hit.t, Float(1.5), tolerances::ACCUMULATED);

            expectNear(hit.point, Vector<Float, 3>(0, 0, -2), tolerances::ACCUMULATED);
        }

        TEST_F(ObjectTest, SphereMissesRaysThatPassAwayFromIt) {
            Sphere sphere(0, nullptr, nullptr, nullptr, 2);

            Intersection hit;

            EXPECT_FALSE(sphere.intersect(hit, makeRay(Vector<Float, 3>(3, 0, -5), Vector<Float, 3>(0, 0, 1))));
            EXPECT_FALSE(sphere.intersect(hit, makeRay(Vector<Float, 3>(0, 0, -5), Vector<Float, 3>(0, 0, -1))));
            EXPECT_FALSE(sphere.intersect(hit, makeRay(Vector<Float, 3>(0, 0, 5), Vector<Float, 3>(0, 0, 1))));

            EXPECT_EQ(hit.index, -1);
            EXPECT_EQ(hit.t, constants::MAX);
        }

        TEST_F(ObjectTest, SphereRejectsHitsBeyondCurrentClosest) {
            Sphere sphere(0, nullptr, nullptr, nullptr, 2);

            Intersection hit;

            hit.t = 2;

            EXPECT_FALSE(sphere.intersect(hit, makeRay(Vector<Float, 3>(0, 0, -5), Vector<Float, 3>(0, 0, 1))));
            EXPECT_EQ(hit.t, 2);
            EXPECT_EQ(hit.index, -1);

            hit.t = 4;

            EXPECT_TRUE(sphere.intersect(hit, makeRay(Vector<Float, 3>(0, 0, -5), Vector<Float, 3>(0, 0, 1))));
            EXPECT_NEAR(hit.t, 3, tolerances::ACCUMULATED);
        }

        TEST_F(ObjectTest, SphereTangentIsUnitAndPerpendicularToNormal) {
            Sphere sphere(0, nullptr, nullptr, nullptr, 2);

            for (int i = 0; i < 100; i++) {
                Vector<Float, 3> origin = 5 * utils::randomUnitVector(state);

                Intersection hit;

                ASSERT_TRUE(sphere.intersect(hit, makeRay(origin, -origin)));

                EXPECT_NEAR(hit.tangent.length(), 1, tolerances::ACCUMULATED);
                EXPECT_NEAR(dot(hit.tangent, hit.normal), 0, tolerances::ACCUMULATED);
            }
        }

        TEST_F(ObjectTest, SphereTangentAtPoleIsDefined) {
            Sphere sphere(0, nullptr, nullptr, nullptr, 2);

            Intersection hit;

            ASSERT_TRUE(sphere.intersect(hit, makeRay(Vector<Float, 3>(0, 5, 0), Vector<Float, 3>(0, -1, 0))));

            expectNear(hit.tangent, Vector<Float, 3>(1, 0, 0));
        }

        TEST_F(ObjectTest, SphereBoundsContainSurface) {
            ObjectPointer sphere = allocator.make(Sphere(0, nullptr, nullptr, nullptr, 2));

            expectBoundsContainSurface(sphere, Vector<Float, 3>());
        }

        TEST_F(ObjectTest, SphereSamplingFromOutsideIsConsistent) {
            expectSamplingConsistency(allocator.make(Sphere(0, nullptr, nullptr, nullptr, 1)), Vector<Float, 3>(0, 0, 3));
        }

        TEST_F(ObjectTest, SphereSamplingFromInsideIsConsistent) {
            expectSamplingConsistency(allocator.make(Sphere(0, nullptr, nullptr, nullptr, 1)), Vector<Float, 3>(Float(0.2), 0, 0));
        }

        TEST_F(ObjectTest, SphereDensityIsZeroOutsideSubtendedCone) {
            Sphere sphere(0, nullptr, nullptr, nullptr, 1);

            EXPECT_EQ(sphere.getProbabilityDensity(Vector<Float, 3>(0, 0, 3), Vector<Float, 3>(0, 1, 0)), 0);
            EXPECT_GT(sphere.getProbabilityDensity(Vector<Float, 3>(0, 0, 3), Vector<Float, 3>(0, 0, -1)), 0);
        }

        TEST_F(ObjectTest, DiskGeometry) {
            Disk disk(0, nullptr, nullptr, nullptr, 2);

            EXPECT_NEAR(disk.getArea(), 4 * constants::PI, tolerances::COARSE);
            EXPECT_NEAR(disk.getRadius(), 2, tolerances::ACCUMULATED);

            expectNear(disk.getCenter(), Vector<Float, 3>());
        }

        TEST_F(ObjectTest, DiskIntersectionIsTwoSided) {
            Disk disk(0, nullptr, nullptr, nullptr, 2);

            Intersection above;
            Intersection below;

            ASSERT_TRUE(disk.intersect(above, makeRay(Vector<Float, 3>(Float(0.5), 5, 0), Vector<Float, 3>(0, -1, 0))));
            ASSERT_TRUE(disk.intersect(below, makeRay(Vector<Float, 3>(Float(0.5), -5, 0), Vector<Float, 3>(0, 1, 0))));

            EXPECT_NEAR(above.t, 5, tolerances::ACCUMULATED);
            EXPECT_NEAR(below.t, 5, tolerances::ACCUMULATED);

            expectNear(above.point, Vector<Float, 3>(Float(0.5), 0, 0), tolerances::ACCUMULATED);
            expectNear(above.normal, Vector<Float, 3>(0, 1, 0));
            expectNear(below.normal, Vector<Float, 3>(0, 1, 0));
            expectNear(above.geometricNormal, Vector<Float, 3>(0, 1, 0));
        }

        TEST_F(ObjectTest, DiskTextureCoordinatesAreRadialAndAngular) {
            Disk disk(0, nullptr, nullptr, nullptr, 2);

            Intersection hit;

            ASSERT_TRUE(disk.intersect(hit, makeRay(Vector<Float, 3>(1, 5, 0), Vector<Float, 3>(0, -1, 0))));

            EXPECT_NEAR(hit.textureCoordinate[0], Float(0.5), tolerances::ACCUMULATED);
            EXPECT_NEAR(hit.textureCoordinate[1], Float(0.5), tolerances::ACCUMULATED);
        }

        TEST_F(ObjectTest, DiskMissesOutsideRadiusAndParallelRays) {
            Disk disk(0, nullptr, nullptr, nullptr, 2);

            Intersection hit;

            EXPECT_FALSE(disk.intersect(hit, makeRay(Vector<Float, 3>(3, 5, 0), Vector<Float, 3>(0, -1, 0))));
            EXPECT_FALSE(disk.intersect(hit, makeRay(Vector<Float, 3>(-5, 0, 0), Vector<Float, 3>(1, 0, 0))));
            EXPECT_FALSE(disk.intersect(hit, makeRay(Vector<Float, 3>(0, 5, 0), Vector<Float, 3>(0, 1, 0))));
        }

        TEST_F(ObjectTest, DiskRejectsHitsBeyondCurrentClosest) {
            Disk disk(0, nullptr, nullptr, nullptr, 2);

            Intersection hit;

            hit.t = 4;

            EXPECT_FALSE(disk.intersect(hit, makeRay(Vector<Float, 3>(0, 5, 0), Vector<Float, 3>(0, -1, 0))));
        }

        TEST_F(ObjectTest, DiskBoundsContainSurface) {
            ObjectPointer disk = allocator.make(Disk(0, nullptr, nullptr, nullptr, 2));

            expectBoundsContainSurface(disk, Vector<Float, 3>());
        }

        TEST_F(ObjectTest, DiskSamplingIsConsistent) {
            expectSamplingConsistency(allocator.make(Disk(0, nullptr, nullptr, nullptr, 1)), Vector<Float, 3>(Float(0.2), Float(0.5), Float(0.1)));
        }

        TEST_F(ObjectTest, CylinderGeometry) {
            Cylinder cylinder(0, nullptr, nullptr, nullptr, 1, 2);

            EXPECT_NEAR(cylinder.getArea(), 4 * constants::PI, tolerances::COARSE);

            expectNear(cylinder.getCenter(), Vector<Float, 3>());
        }

        TEST_F(ObjectTest, CylinderIntersectionOnSideWall) {
            Cylinder cylinder(0, nullptr, nullptr, nullptr, 1, 2);

            Intersection hit;

            ASSERT_TRUE(cylinder.intersect(hit, makeRay(Vector<Float, 3>(-5, 0, 0), Vector<Float, 3>(1, 0, 0))));

            EXPECT_NEAR(hit.t, 4, tolerances::ACCUMULATED);

            expectNear(hit.point, Vector<Float, 3>(-1, 0, 0), tolerances::ACCUMULATED);
            expectNear(hit.normal, Vector<Float, 3>(-1, 0, 0), tolerances::ACCUMULATED);
            expectNear(hit.tangent, Vector<Float, 3>(0, 0, -1), tolerances::ACCUMULATED);

            EXPECT_NEAR(hit.textureCoordinate[0], 1, tolerances::ACCUMULATED);
            EXPECT_NEAR(hit.textureCoordinate[1], Float(0.5), tolerances::ACCUMULATED);
        }

        TEST_F(ObjectTest, CylinderHeightMapsToTextureCoordinate) {
            Cylinder cylinder(0, nullptr, nullptr, nullptr, 1, 2);

            Intersection hit;

            ASSERT_TRUE(cylinder.intersect(hit, makeRay(Vector<Float, 3>(-5, Float(0.5), 0), Vector<Float, 3>(1, 0, 0))));

            EXPECT_NEAR(hit.textureCoordinate[1], Float(0.75), tolerances::ACCUMULATED);
        }

        TEST_F(ObjectTest, CylinderIsOpenAndFinite) {
            Cylinder cylinder(0, nullptr, nullptr, nullptr, 1, 2);

            Intersection hit;

            EXPECT_FALSE(cylinder.intersect(hit, makeRay(Vector<Float, 3>(-5, 2, 0), Vector<Float, 3>(1, 0, 0))));
            EXPECT_FALSE(cylinder.intersect(hit, makeRay(Vector<Float, 3>(0, 5, 0), Vector<Float, 3>(0, -1, 0))));
            EXPECT_FALSE(cylinder.intersect(hit, makeRay(Vector<Float, 3>(-5, 0, 3), Vector<Float, 3>(1, 0, 0))));
        }

        TEST_F(ObjectTest, CylinderIntersectionFromInside) {
            Cylinder cylinder(0, nullptr, nullptr, nullptr, 1, 2);

            Intersection hit;

            ASSERT_TRUE(cylinder.intersect(hit, makeRay(Vector<Float, 3>(), Vector<Float, 3>(1, 0, 0))));

            EXPECT_NEAR(hit.t, 1, tolerances::ACCUMULATED);
        }

        TEST_F(ObjectTest, CylinderBoundsContainSurface) {
            ObjectPointer cylinder = allocator.make(Cylinder(0, nullptr, nullptr, nullptr, 1, 2));

            expectBoundsContainSurface(cylinder, Vector<Float, 3>());
        }

        TEST_F(ObjectTest, CylinderSamplingIsConsistent) {
            expectSamplingConsistency(allocator.make(Cylinder(0, nullptr, nullptr, nullptr, 1, 2)), Vector<Float, 3>(3, Float(0.3), 0));
        }

        TEST_F(ObjectTest, TriangleGeometry) {
            Triangle tri(0, nullptr, nullptr, nullptr, &triangle, 0);

            EXPECT_NEAR(tri.getArea(), Float(0.5), tolerances::STANDARD);
            EXPECT_NEAR(tri.getRadius(), std::sqrt(Float(5)) / 3, tolerances::ACCUMULATED);

            expectNear(tri.getCenter(), Vector<Float, 3>(Float(1) / 3, Float(1) / 3, 0), tolerances::ACCUMULATED);

            for (int i = 0; i < 3; i++) {
                EXPECT_LE(tri.getMin()[i], 0);
                EXPECT_GE(tri.getMax()[i], i == 2 ? 0 : 1);
            }
        }

        TEST_F(ObjectTest, TriangleIntersectionIsTwoSidedWithFlatNormal) {
            Triangle tri(0, nullptr, nullptr, nullptr, &triangle, 0);

            Intersection front;
            Intersection back;

            ASSERT_TRUE(tri.intersect(front, makeRay(Vector<Float, 3>(Float(0.25), Float(0.25), 5), Vector<Float, 3>(0, 0, -1))));
            ASSERT_TRUE(tri.intersect(back, makeRay(Vector<Float, 3>(Float(0.25), Float(0.25), -5), Vector<Float, 3>(0, 0, 1))));

            EXPECT_NEAR(front.t, 5, tolerances::ACCUMULATED);
            EXPECT_NEAR(back.t, 5, tolerances::ACCUMULATED);

            expectNear(front.point, Vector<Float, 3>(Float(0.25), Float(0.25), 0), tolerances::ACCUMULATED);
            expectNear(front.normal, Vector<Float, 3>(0, 0, 1), tolerances::ACCUMULATED);
            expectNear(back.normal, Vector<Float, 3>(0, 0, 1), tolerances::ACCUMULATED);
            expectNear(front.geometricNormal, Vector<Float, 3>(0, 0, 1), tolerances::ACCUMULATED);
        }

        TEST_F(ObjectTest, TriangleDefaultsToBarycentricTextureCoordinates) {
            Triangle tri(0, nullptr, nullptr, nullptr, &triangle, 0);

            Intersection hit;

            ASSERT_TRUE(tri.intersect(hit, makeRay(Vector<Float, 3>(Float(0.25), Float(0.5), 5), Vector<Float, 3>(0, 0, -1))));

            expectNear(hit.textureCoordinate, Vector<Float, 2>(Float(0.25), Float(0.5)), tolerances::ACCUMULATED);
            expectNear(hit.tangent, Vector<Float, 3>(1, 0, 0), tolerances::ACCUMULATED);
        }

        TEST_F(ObjectTest, TriangleMissesOutsideEdges) {
            Triangle tri(0, nullptr, nullptr, nullptr, &triangle, 0);

            Intersection hit;

            EXPECT_FALSE(tri.intersect(hit, makeRay(Vector<Float, 3>(Float(0.8), Float(0.8), 5), Vector<Float, 3>(0, 0, -1))));
            EXPECT_FALSE(tri.intersect(hit, makeRay(Vector<Float, 3>(Float(-0.1), Float(0.2), 5), Vector<Float, 3>(0, 0, -1))));
            EXPECT_FALSE(tri.intersect(hit, makeRay(Vector<Float, 3>(Float(0.2), Float(0.2), 5), Vector<Float, 3>(1, 0, 0))));
            EXPECT_FALSE(tri.intersect(hit, makeRay(Vector<Float, 3>(Float(0.2), Float(0.2), 5), Vector<Float, 3>(0, 0, 1))));
        }

        TEST_F(ObjectTest, TriangleRejectsHitsBeyondCurrentClosest) {
            Triangle tri(0, nullptr, nullptr, nullptr, &triangle, 0);

            Intersection hit;

            hit.t = 4;

            EXPECT_FALSE(tri.intersect(hit, makeRay(Vector<Float, 3>(Float(0.25), Float(0.25), 5), Vector<Float, 3>(0, 0, -1))));
        }

        TEST_F(ObjectTest, TriangleInterpolatesVertexNormals) {
            Vector<Float, 3> vertices[3] = {Vector<Float, 3>(), Vector<Float, 3>(1, 0, 0), Vector<Float, 3>(0, 1, 0)};
            Vector<Float, 3> normals[3] = {Vector<Float, 3>(0, 0, 1), Vector<Float, 3>(0, 0, 1), Vector<Float, 3>(0, 1, 0)};
            Vector<int, 3> faces[1] = {Vector<int, 3>(0, 1, 2)};

            Mesh<3> mesh(1, vertices, normals, nullptr, faces);

            Triangle tri(0, nullptr, nullptr, nullptr, &mesh, 0);

            Intersection hit;

            ASSERT_TRUE(tri.intersect(hit, makeRay(Vector<Float, 3>(0, Float(0.5), 5), Vector<Float, 3>(0, 0, -1))));

            expectNear(hit.normal, normalize(Vector<Float, 3>(0, Float(0.5), Float(0.5))), tolerances::ACCUMULATED);
            expectNear(hit.geometricNormal, Vector<Float, 3>(0, 0, 1), tolerances::ACCUMULATED);

            EXPECT_NEAR(hit.normal.length(), 1, tolerances::ACCUMULATED);
            EXPECT_NEAR(dot(hit.tangent, hit.normal), 0, tolerances::ACCUMULATED);
        }

        TEST_F(ObjectTest, TriangleUsesProvidedTextureCoordinates) {
            Vector<Float, 3> vertices[3] = {Vector<Float, 3>(), Vector<Float, 3>(1, 0, 0), Vector<Float, 3>(0, 1, 0)};
            Vector<Float, 2> coordinates[3] = {Vector<Float, 2>(), Vector<Float, 2>(0, 1), Vector<Float, 2>(1, 0)};
            Vector<int, 3> faces[1] = {Vector<int, 3>(0, 1, 2)};

            Mesh<3> mesh(1, vertices, nullptr, coordinates, faces);

            Triangle tri(0, nullptr, nullptr, nullptr, &mesh, 0);

            Intersection hit;

            ASSERT_TRUE(tri.intersect(hit, makeRay(Vector<Float, 3>(Float(0.25), Float(0.5), 5), Vector<Float, 3>(0, 0, -1))));

            expectNear(hit.textureCoordinate, Vector<Float, 2>(Float(0.5), Float(0.25)), tolerances::ACCUMULATED);
            expectNear(hit.tangent, Vector<Float, 3>(0, 1, 0), tolerances::ACCUMULATED);
        }

        TEST_F(ObjectTest, TriangleBoundsContainSurface) {
            ObjectPointer tri = allocator.make(Triangle(0, nullptr, nullptr, nullptr, &triangle, 0));

            expectBoundsContainSurface(tri, Vector<Float, 3>(Float(0.3), Float(0.3), 0));
        }

        TEST_F(ObjectTest, TriangleSamplingIsConsistent) {
            expectSamplingConsistency(allocator.make(Triangle(0, nullptr, nullptr, nullptr, &triangle, 0)), Vector<Float, 3>(Float(0.3), Float(0.3), Float(0.5)));
        }

        TEST_F(ObjectTest, PatchGeometry) {
            Patch patch(0, nullptr, nullptr, nullptr, &quad, 0);

            EXPECT_NEAR(patch.getArea(), 1, tolerances::STANDARD);

            expectNear(patch.getCenter(), Vector<Float, 3>(Float(0.5), Float(0.5), 0), tolerances::ACCUMULATED);
            EXPECT_NEAR(patch.getRadius(), std::sqrt(Float(0.5)), tolerances::ACCUMULATED);
        }

        TEST_F(ObjectTest, PatchAreaOfNonParallelogramIsSubdivided) {
            Vector<Float, 3> vertices[4] = {Vector<Float, 3>(), Vector<Float, 3>(2, 0, 0), Vector<Float, 3>(1, 1, 0), Vector<Float, 3>(0, 1, 0)};
            Vector<int, 4> faces[1] = {Vector<int, 4>(0, 1, 2, 3)};

            Mesh<4> mesh(1, vertices, nullptr, nullptr, faces);

            Patch patch(0, nullptr, nullptr, nullptr, &mesh, 0);

            EXPECT_NEAR(patch.getArea(), Float(1.5), tolerances::STATISTICAL);
        }

        TEST_F(ObjectTest, PatchNormalFollowsWindingLikeTriangle) {
            Patch patch(0, nullptr, nullptr, nullptr, &quad, 0);
            Triangle tri(0, nullptr, nullptr, nullptr, &triangle, 0);

            Ray r = makeRay(Vector<Float, 3>(Float(0.25), Float(0.25), 5), Vector<Float, 3>(0, 0, -1));

            Intersection patchHit;
            Intersection triangleHit;

            ASSERT_TRUE(patch.intersect(patchHit, r));
            ASSERT_TRUE(tri.intersect(triangleHit, r));

            expectNear(patchHit.geometricNormal, triangleHit.geometricNormal, tolerances::ACCUMULATED);
        }

        TEST_F(ObjectTest, PatchIntersectionIsTwoSided) {
            Patch patch(0, nullptr, nullptr, nullptr, &quad, 0);

            Intersection front;
            Intersection back;

            ASSERT_TRUE(patch.intersect(front, makeRay(Vector<Float, 3>(Float(0.75), Float(0.25), 5), Vector<Float, 3>(0, 0, -1))));
            ASSERT_TRUE(patch.intersect(back, makeRay(Vector<Float, 3>(Float(0.75), Float(0.25), -5), Vector<Float, 3>(0, 0, 1))));

            EXPECT_NEAR(front.t, 5, tolerances::ACCUMULATED);

            expectNear(front.point, Vector<Float, 3>(Float(0.75), Float(0.25), 0), tolerances::ACCUMULATED);
            expectNear(front.normal, Vector<Float, 3>(0, 0, 1), tolerances::ACCUMULATED);
            expectNear(back.normal, Vector<Float, 3>(0, 0, 1), tolerances::ACCUMULATED);
            expectNear(front.geometricNormal, Vector<Float, 3>(0, 0, 1), tolerances::ACCUMULATED);
        }

        TEST_F(ObjectTest, PatchMissesOutsideCorners) {
            Patch patch(0, nullptr, nullptr, nullptr, &quad, 0);

            Intersection hit;

            EXPECT_FALSE(patch.intersect(hit, makeRay(Vector<Float, 3>(Float(1.5), Float(0.5), 5), Vector<Float, 3>(0, 0, -1))));
            EXPECT_FALSE(patch.intersect(hit, makeRay(Vector<Float, 3>(Float(0.5), Float(-0.5), 5), Vector<Float, 3>(0, 0, -1))));
        }

        TEST_F(ObjectTest, PatchBoundsContainSurface) {
            ObjectPointer patch = allocator.make(Patch(0, nullptr, nullptr, nullptr, &quad, 0));

            expectBoundsContainSurface(patch, Vector<Float, 3>(Float(0.5), Float(0.5), 0));
        }

        TEST_F(ObjectTest, PatchSamplingIsConsistent) {
            expectSamplingConsistency(allocator.make(Patch(0, nullptr, nullptr, nullptr, &quad, 0)), Vector<Float, 3>(Float(0.4), Float(0.6), Float(0.5)));
        }

        TEST_F(ObjectTest, TwistedPatchAreaIsSubdivided) {
            Vector<Float, 3> vertices[4] = {Vector<Float, 3>(), Vector<Float, 3>(1, 0, 0), Vector<Float, 3>(1, 1, 1), Vector<Float, 3>(0, 1, 0)};
            Vector<int, 4> faces[1] = {Vector<int, 4>(0, 1, 2, 3)};

            Mesh<4> mesh(1, vertices, nullptr, nullptr, faces);

            Patch patch(0, nullptr, nullptr, nullptr, &mesh, 0);

            Float expected = 0;

            for (int i = 0; i < 200; i++)
                for (int j = 0; j < 200; j++) {
                    Float x = (Float(i) + Float(0.5)) / 200;
                    Float y = (Float(j) + Float(0.5)) / 200;

                    expected += std::sqrt(1 + x * x + y * y) / 40000;
                }

            EXPECT_NEAR(patch.getArea(), expected, tolerances::STATISTICAL);
        }

        TEST_F(ObjectTest, IntersectionsLieOnBilinearSurface) {
            Vector<Float, 3> vertices[4] = {Vector<Float, 3>(), Vector<Float, 3>(1, 0, 0), Vector<Float, 3>(1, 1, 1), Vector<Float, 3>(0, 1, 0)};
            Vector<int, 4> faces[1] = {Vector<int, 4>(0, 1, 2, 3)};

            Mesh<4> mesh = Mesh<4>(1, vertices, nullptr, nullptr, faces);

            Patch patch(0, nullptr, nullptr, nullptr, &mesh, 0);

            int hits = 0;

            for (int i = 0; i < 2000; i++) {
                Vector<Float, 3> origin = Vector<Float, 3>(Float(0.5), Float(0.5), Float(0.25)) + 3 * utils::randomUnitVector(state);
                Vector<Float, 3> target(state.next(), state.next(), state.next());

                Intersection hit;

                if (!patch.intersect(hit, makeRay(origin, target - origin))) continue;

                hits++;

                EXPECT_NEAR(hit.point[2], hit.point[0] * hit.point[1], tolerances::ACCUMULATED);
                EXPECT_GE(hit.point[0], -tolerances::ACCUMULATED);
                EXPECT_LE(hit.point[0], 1 + tolerances::ACCUMULATED);
                EXPECT_GE(hit.point[1], -tolerances::ACCUMULATED);
                EXPECT_LE(hit.point[1], 1 + tolerances::ACCUMULATED);
            }

            EXPECT_GT(hits, 100);
        }

        TEST_F(ObjectTest, SamplingIsConsistent) {
            Vector<Float, 3> vertices[4] = {Vector<Float, 3>(), Vector<Float, 3>(1, 0, 0), Vector<Float, 3>(1, 1, 1), Vector<Float, 3>(0, 1, 0)};
            Vector<int, 4> faces[1] = {Vector<int, 4>(0, 1, 2, 3)};

            Mesh<4> mesh = Mesh<4>(1, vertices, nullptr, nullptr, faces);

            expectSamplingConsistency(allocator.make(Patch(0, nullptr, nullptr, nullptr, &mesh, 0)), Vector<Float, 3>(Float(0.3), Float(0.4), 2));
        }

        TEST_F(ObjectTest, BoundsContainSurface) {
            Vector<Float, 3> vertices[4] = {Vector<Float, 3>(), Vector<Float, 3>(1, 0, 0), Vector<Float, 3>(1, 1, 1), Vector<Float, 3>(0, 1, 0)};
            Vector<int, 4> faces[1] = {Vector<int, 4>(0, 1, 2, 3)};

            Mesh<4> mesh = Mesh<4>(1, vertices, nullptr, nullptr, faces);

            ObjectPointer patch = allocator.make(Patch(0, nullptr, nullptr, nullptr, &mesh, 0));

            expectBoundsContainSurface(patch, Vector<Float, 3>(Float(0.5), Float(0.5), Float(0.25)));
        }

        class InstanceTest : public WorldTest {
            protected:
                Mesh<3> mesh;
                MaterialPointer diffuse;
                MaterialPointer emissive;

                void SetUp() override {
                    Vector<Float, 3> vertices[6] = {Vector<Float, 3>(), Vector<Float, 3>(1, 0, 0), Vector<Float, 3>(0, 1, 0), Vector<Float, 3>(0, 0, 1), Vector<Float, 3>(1, 0, 1), Vector<Float, 3>(0, 1, 1)};
                    Vector<int, 3> faces[2] = {Vector<int, 3>(0, 1, 2), Vector<int, 3>(3, 4, 5)};

                    mesh = Mesh<3>(2, allocator.allocate(vertices, 6), nullptr, nullptr, allocator.allocate(faces, 2));

                    diffuse = allocator.make(DiffuseMaterial(makeSpectrumTexture(Float(0.5)), nullptr));
                    emissive = allocator.make(EmissiveMaterial(makeSpectrumTexture(3)));
                }

                ObjectPointer * makeSpheres(int count, MaterialPointer material, Float radius = 1) {
                    ObjectPointer * objects = allocator.allocate<ObjectPointer>(count);

                    for (int i = 0; i < count; i++) objects[i] = allocator.make(Sphere(i, material, nullptr, nullptr, radius));

                    return objects;
                }

                ObjectPointer * makeTriangles(MaterialPointer material) {
                    ObjectPointer * objects = allocator.allocate<ObjectPointer>(2);

                    for (int i = 0; i < 2; i++) objects[i] = allocator.make(Triangle(i, material, nullptr, nullptr, &mesh, i));

                    return objects;
                }
        };

        TEST_F(InstanceTest, BoundsFollowTransform) {
            Instance * instance = makeInstance(makeSpheres(1, diffuse), 1, nullptr, Vector<Float, 3>(5, 0, 0), Vector<Float, 3>(), Vector<Float, 3>(2, 2, 2));

            expectNear(instance->getMin(), Vector<Float, 3>(3, -2, -2), tolerances::COARSE);
            expectNear(instance->getMax(), Vector<Float, 3>(7, 2, 2), tolerances::COARSE);
            expectNear(instance->getCenter(), Vector<Float, 3>(5, 0, 0), tolerances::COARSE);
        }

        TEST_F(InstanceTest, ObjectCenterAndRadiusFollowTransform) {
            Instance * instance = makeInstance(makeSpheres(2, diffuse), 2, nullptr, Vector<Float, 3>(5, 1, 0), Vector<Float, 3>(), Vector<Float, 3>(2, 2, 2));

            EXPECT_EQ(instance->getCount(), 2);

            for (int i = 0; i < 2; i++) {
                expectNear(instance->getCenter(i), Vector<Float, 3>(5, 1, 0), tolerances::ACCUMULATED);

                EXPECT_NEAR(instance->getRadius(i), 2, tolerances::ACCUMULATED);
            }
        }

        TEST_F(InstanceTest, RadiusUsesLargestScale) {
            Instance * instance = makeInstance(makeSpheres(1, diffuse), 1, nullptr, Vector<Float, 3>(), Vector<Float, 3>(), Vector<Float, 3>(1, 3, 2));

            EXPECT_NEAR(instance->getRadius(0), 3, tolerances::ACCUMULATED);
        }

        TEST_F(InstanceTest, MaterialOverridesObjectMaterial) {
            ObjectPointer * objects = makeSpheres(1, diffuse);

            Instance * inherited = makeInstance(objects, 1);
            Instance * overridden = makeInstance(objects, 1, emissive);

            EXPECT_EQ(inherited->getMaterial(0), diffuse);
            EXPECT_EQ(overridden->getMaterial(0), emissive);
        }

        TEST_F(InstanceTest, MediaOverrideObjectMedia) {
            MediumPointer inside = allocator.make(HomogeneousMedium(makeSpectrum(0), makeSpectrum(1), 0, nullptr));
            MediumPointer outside = allocator.make(HomogeneousMedium(makeSpectrum(1), makeSpectrum(0), 0, nullptr));
            MediumPointer replacement = allocator.make(HomogeneousMedium(makeSpectrum(1), makeSpectrum(1), 0, nullptr));

            ObjectPointer * objects = allocator.allocate<ObjectPointer>(1);

            objects[0] = allocator.make(Sphere(0, diffuse, inside, outside, 1));

            Instance inherited(objects, 1, nullptr, nullptr, nullptr, nullptr, nullptr, Vector<Float, 3>(), Vector<Float, 3>(), Vector<Float, 3>(1, 1, 1));
            Instance overridden(objects, 1, nullptr, nullptr, nullptr, replacement, replacement, Vector<Float, 3>(), Vector<Float, 3>(), Vector<Float, 3>(1, 1, 1));

            EXPECT_EQ(inherited.getMedium0(0), inside);
            EXPECT_EQ(inherited.getMedium1(0), outside);
            EXPECT_EQ(overridden.getMedium0(0), replacement);
            EXPECT_EQ(overridden.getMedium1(0), replacement);
        }

        TEST_F(InstanceTest, ObjectPowerScalesWithAreaEmissionAndTransform) {
            Instance * instance = makeInstance(makeSpheres(1, emissive), 1, nullptr, Vector<Float, 3>(), Vector<Float, 3>(), Vector<Float, 3>(2, 2, 2));

            EXPECT_NEAR(instance->getPower(0), 4 * constants::PI * 4 * 3, tolerances::COARSE);
            EXPECT_NEAR(instance->getPower(), 4 * constants::PI * 4 * 3, tolerances::COARSE);
        }

        TEST_F(InstanceTest, OverridingMaterialDefinesPower) {
            Instance * instance = makeInstance(makeSpheres(1, nullptr), 1, emissive, Vector<Float, 3>(), Vector<Float, 3>(), Vector<Float, 3>(2, 2, 2));

            EXPECT_NEAR(instance->getPower(0), 4 * constants::PI * 4 * 3, tolerances::COARSE);
            EXPECT_NEAR(instance->getPower(), 4 * constants::PI * 4 * 3, tolerances::COARSE);
        }

        TEST_F(InstanceTest, ObjectWithoutMaterialHasNoPower) {
            Instance * instance = makeInstance(makeSpheres(1, nullptr), 1);

            EXPECT_EQ(instance->getPower(0), 0);
        }

        TEST_F(InstanceTest, NonEmissiveOverridingMaterialRemovesPower) {
            Instance * instance = makeInstance(makeSpheres(1, emissive), 1, diffuse);

            EXPECT_EQ(instance->getPower(0), 0);
            EXPECT_EQ(instance->getPower(), 0);
        }

        TEST_F(InstanceTest, ObjectWithNonEmissiveMaterialHasNoPower) {
            Instance * instance = makeInstance(makeSpheres(1, diffuse), 1);

            EXPECT_EQ(instance->getPower(0), 0);
        }

        TEST_F(InstanceTest, IntersectionFromOutsideFacesRay) {
            Instance * instance = makeInstance(makeSpheres(1, diffuse), 1, nullptr, Vector<Float, 3>(), Vector<Float, 3>(), Vector<Float, 3>(2, 2, 2));

            Ray r = makeRay(Vector<Float, 3>(0, 0, -10), Vector<Float, 3>(0, 0, 1));

            Intersection hit;

            ASSERT_TRUE(instance->intersect(0, hit, r));

            EXPECT_NEAR(hit.t, 8, tolerances::ACCUMULATED);
            EXPECT_EQ(hit.instance, instance);
            EXPECT_EQ(hit.index, 0);
            EXPECT_TRUE(hit.frontFacing);
            EXPECT_FALSE(hit.useTransformed);

            expectNear(hit.transformedPoint, Vector<Float, 3>(0, 0, -2), tolerances::ACCUMULATED);
            expectNear(hit.transformedNormal, Vector<Float, 3>(0, 0, -1), tolerances::ACCUMULATED);
            expectNear(hit.geometricNormal, Vector<Float, 3>(0, 0, -1), tolerances::ACCUMULATED);

            EXPECT_NEAR(hit.transformedTangent.length(), 1, tolerances::ACCUMULATED);
        }

        TEST_F(InstanceTest, IntersectionFromInsideFlipsNormalsTowardRay) {
            Instance * instance = makeInstance(makeSpheres(1, diffuse), 1);

            Ray r = makeRay(Vector<Float, 3>(), Vector<Float, 3>(0, 0, 1));

            Intersection hit;

            ASSERT_TRUE(instance->intersect(0, hit, r));

            EXPECT_FALSE(hit.frontFacing);

            expectNear(hit.transformedNormal, Vector<Float, 3>(0, 0, -1), tolerances::ACCUMULATED);
            expectNear(hit.geometricNormal, Vector<Float, 3>(0, 0, -1), tolerances::ACCUMULATED);
        }

        TEST_F(InstanceTest, IntersectionUsesTransformedPointWhenMaterialIsOverridden) {
            Instance * instance = makeInstance(makeSpheres(1, nullptr), 1, diffuse);

            Intersection hit;

            ASSERT_TRUE(instance->intersect(0, hit, makeRay(Vector<Float, 3>(0, 0, -5), Vector<Float, 3>(0, 0, 1))));

            EXPECT_TRUE(hit.useTransformed);
        }

        TEST_F(InstanceTest, IntersectionMissesAndLeavesStateUntouched) {
            Instance * instance = makeInstance(makeSpheres(1, diffuse), 1);

            Intersection hit;

            EXPECT_FALSE(instance->intersect(0, hit, makeRay(Vector<Float, 3>(5, 0, -5), Vector<Float, 3>(0, 0, 1))));

            EXPECT_EQ(hit.instance, nullptr);
            EXPECT_EQ(hit.t, constants::MAX);
        }

        TEST_F(InstanceTest, HitFindsNearestObject) {
            Instance * instance = makeInstance(makeTriangles(diffuse), 2);

            Intersection hit;

            ASSERT_TRUE(instance->hit(hit, makeRay(Vector<Float, 3>(Float(0.25), Float(0.25), 5), Vector<Float, 3>(0, 0, -1))));

            EXPECT_NEAR(hit.t, 4, tolerances::ACCUMULATED);
            EXPECT_EQ(hit.instance, instance);
            EXPECT_EQ(hit.index, 1);

            ASSERT_TRUE(instance->hit(hit = Intersection(), makeRay(Vector<Float, 3>(Float(0.25), Float(0.25), -5), Vector<Float, 3>(0, 0, 1))));

            EXPECT_NEAR(hit.t, 5, tolerances::ACCUMULATED);
            EXPECT_EQ(hit.index, 0);
        }

        TEST_F(InstanceTest, HitMissesAndRespectsCurrentClosest) {
            Instance * instance = makeInstance(makeTriangles(diffuse), 2);

            Ray r = makeRay(Vector<Float, 3>(Float(0.25), Float(0.25), 5), Vector<Float, 3>(0, 0, -1));

            Intersection miss;

            EXPECT_FALSE(instance->hit(miss, makeRay(Vector<Float, 3>(Float(0.9), Float(0.9), 5), Vector<Float, 3>(0, 0, -1))));
            EXPECT_EQ(miss.instance, nullptr);

            Intersection closer;

            closer.t = 3;

            EXPECT_FALSE(instance->hit(closer, r));
            EXPECT_EQ(closer.t, 3);
        }

        TEST_F(InstanceTest, HitAppliesTransform) {
            Instance * instance = makeInstance(makeTriangles(diffuse), 2, nullptr, Vector<Float, 3>(0, 0, 10));

            Intersection hit;

            ASSERT_TRUE(instance->hit(hit, makeRay(Vector<Float, 3>(Float(0.25), Float(0.25), 15), Vector<Float, 3>(0, 0, -1))));

            EXPECT_NEAR(hit.t, 4, tolerances::ACCUMULATED);

            expectNear(hit.transformedPoint, Vector<Float, 3>(Float(0.25), Float(0.25), 11), tolerances::ACCUMULATED);
        }

        TEST_F(InstanceTest, OccludedHitReportsAnyOccluder) {
            Instance * instance = makeInstance(makeTriangles(diffuse), 2);

            Intersection blocked;
            Intersection open;

            EXPECT_TRUE(instance->hit(blocked, makeRay(Vector<Float, 3>(Float(0.25), Float(0.25), 5), Vector<Float, 3>(0, 0, -1)), nullptr, -1));
            EXPECT_FALSE(instance->hit(open, makeRay(Vector<Float, 3>(Float(0.9), Float(0.9), 5), Vector<Float, 3>(0, 0, -1)), nullptr, -1));
        }

        TEST_F(InstanceTest, OccludedHitSkipsExcludedObject) {
            ObjectPointer * objects = makeTriangles(diffuse);

            Instance * instance = makeInstance(objects, 2);

            Ray r = makeRay(Vector<Float, 3>(Float(0.25), Float(0.25), 5), Vector<Float, 3>(0, 0, -1));

            Intersection skipFirst;
            Intersection skipSecond;

            EXPECT_TRUE(instance->hit(skipFirst, r, instance, 0));
            EXPECT_TRUE(instance->hit(skipSecond, r, instance, 1));

            Instance * single = makeInstance(objects, 1);

            Ray up = makeRay(Vector<Float, 3>(Float(0.25), Float(0.25), -5), Vector<Float, 3>(0, 0, 1));

            Intersection skipped;
            Intersection counted;

            EXPECT_FALSE(single->hit(skipped, up, single, 0));
            EXPECT_TRUE(single->hit(counted, up, nullptr, -1));
        }

        TEST_F(InstanceTest, OccludedHitIgnoresObjectsWithoutMaterial) {
            Instance * invisible = makeInstance(makeTriangles(nullptr), 2);
            Instance * overridden = makeInstance(makeTriangles(nullptr), 2, diffuse);

            Ray r = makeRay(Vector<Float, 3>(Float(0.25), Float(0.25), 5), Vector<Float, 3>(0, 0, -1));

            Intersection ignored;
            Intersection counted;

            EXPECT_FALSE(invisible->hit(ignored, r, nullptr, -1));
            EXPECT_TRUE(overridden->hit(counted, r, nullptr, -1));
        }

        TEST_F(InstanceTest, LightSamplingTargetsObjectsInProportionToPower) {
            MaterialPointer dim = allocator.make(EmissiveMaterial(makeSpectrumTexture(1)));

            ObjectPointer * objects = allocator.allocate<ObjectPointer>(2);

            objects[0] = allocator.make(Sphere(0, dim, nullptr, nullptr, 1));
            objects[1] = allocator.make(Sphere(1, emissive, nullptr, nullptr, 1));

            Instance * instance = makeInstance(objects, 2);

            int counts[2] = {0, 0};

            for (int i = 0; i < 5000; i++) {
                Float probabilityDensity = 0;
                int objectIndex = -1;

                instance->sampleLight(Vector<Float, 3>(0, 0, 5), probabilityDensity, objectIndex, state);

                ASSERT_GE(objectIndex, 0);
                ASSERT_LT(objectIndex, 2);

                counts[objectIndex]++;
            }

            EXPECT_NEAR(Float(counts[1]) / 5000, Float(0.75), 5 * std::sqrt(Float(0.75) * Float(0.25) / 5000));
        }

        TEST_F(InstanceTest, LightSamplingPointsTowardTransformedObject) {
            Instance * instance = makeInstance(makeSpheres(1, emissive), 1, nullptr, Vector<Float, 3>(), Vector<Float, 3>(), Vector<Float, 3>(2, 2, 2));

            Vector<Float, 3> point(0, 0, 10);

            Float cosThetaMax = std::sqrt(1 - Float(4) / 100);

            for (int i = 0; i < 200; i++) {
                Float probabilityDensity = 0;
                int objectIndex = -1;

                Vector<Float, 3> direction = instance->sampleLight(point, probabilityDensity, objectIndex, state);

                EXPECT_NEAR(direction.length(), 1, tolerances::ACCUMULATED);
                EXPECT_GE(dot(direction, Vector<Float, 3>(0, 0, -1)), cosThetaMax - tolerances::ACCUMULATED);
                EXPECT_EQ(objectIndex, 0);
                EXPECT_NEAR(instance->getProbabilityDensity(objectIndex, point, direction) / probabilityDensity, 1, tolerances::COARSE);
            }
        }

        TEST_F(InstanceTest, LightSamplingDescendsLightBVHInProportionToPower) {
            MaterialPointer dim = allocator.make(EmissiveMaterial(makeSpectrumTexture(1)));
            MaterialPointer bright = allocator.make(EmissiveMaterial(makeSpectrumTexture(3)));

            ObjectPointer * objects = allocator.allocate<ObjectPointer>(2);

            objects[0] = allocator.make(Triangle(0, dim, nullptr, nullptr, &mesh, 0));
            objects[1] = allocator.make(Triangle(1, bright, nullptr, nullptr, &mesh, 1));

            Instance * instance = makeInstance(objects, 2);

            int counts[2] = {0, 0};

            for (int i = 0; i < 5000; i++) {
                Float probabilityDensity = 0;
                int objectIndex = -1;

                instance->sampleLight(Vector<Float, 3>(Float(0.3), Float(0.3), 4), probabilityDensity, objectIndex, state);

                ASSERT_GE(objectIndex, 0);
                ASSERT_LT(objectIndex, 2);

                counts[objectIndex]++;
            }

            EXPECT_NEAR(Float(counts[1]) / 5000, Float(0.75), 5 * std::sqrt(Float(0.75) * Float(0.25) / 5000));
        }

        class BVHNodeTest : public WorldTest {};

        TEST_F(BVHNodeTest, BVHNodeDefaultsToEmptyInvertedBox) {
            BVHNode<ObjectPointer> node;

            expectEqual(node.getMin(), Vector<Float, 3>(constants::MAX, constants::MAX, constants::MAX));
            expectEqual(node.getMax(), Vector<Float, 3>(-constants::MAX, -constants::MAX, -constants::MAX));

            EXPECT_FALSE(node.isLeaf());
            EXPECT_EQ(node.getCount(), 0);
            EXPECT_EQ(node.getPower(), 0);
        }

        TEST_F(BVHNodeTest, BVHNodeInteriorStoresBoundsCountAndPower) {
            BVHNode<ObjectPointer> node(Vector<Float, 3>(0, 1, 2), Vector<Float, 3>(3, 4, 5), 7, Float(2.5));

            expectEqual(node.getMin(), Vector<Float, 3>(0, 1, 2));
            expectEqual(node.getMax(), Vector<Float, 3>(3, 4, 5));

            EXPECT_FALSE(node.isLeaf());
            EXPECT_EQ(node.getCount(), 7);
            EXPECT_EQ(node.getPower(), Float(2.5));
            EXPECT_EQ(node.getElement(0), nullptr);
        }

        TEST_F(BVHNodeTest, BVHNodeLeafExposesElements) {
            ObjectPointer * objects = allocator.allocate<ObjectPointer>(2);

            objects[0] = allocator.make(Sphere());
            objects[1] = allocator.make(Sphere());

            ObjectPointer elements[2] = {objects[0], objects[1]};

            BVHNode<ObjectPointer> node(Vector<Float, 3>(), Vector<Float, 3>(1, 1, 1), elements, 2, 1);

            EXPECT_TRUE(node.isLeaf());
            EXPECT_EQ(node.getCount(), 2);
            EXPECT_EQ(node.getElement(0), objects[0]);
            EXPECT_EQ(node.getElement(1), objects[1]);
        }

        TEST_F(BVHNodeTest, BVHNodeIntersectsRayCrossingBox) {
            BVHNode<ObjectPointer> node(Vector<Float, 3>(), Vector<Float, 3>(1, 1, 1), 0, 0);

            Intersection intersection;

            EXPECT_TRUE(node.intersect(intersection, makeRay(Vector<Float, 3>(-5, Float(0.5), Float(0.5)), Vector<Float, 3>(1, 0, 0))));
            EXPECT_TRUE(node.intersect(intersection, makeRay(Vector<Float, 3>(5, Float(0.5), Float(0.5)), Vector<Float, 3>(-1, 0, 0))));
            EXPECT_TRUE(node.intersect(intersection, makeRay(Vector<Float, 3>(-1, -1, -1), Vector<Float, 3>(1, 1, 1))));
        }

        TEST_F(BVHNodeTest, BVHNodeIntersectsRayStartingInside) {
            BVHNode<ObjectPointer> node(Vector<Float, 3>(), Vector<Float, 3>(1, 1, 1), 0, 0);

            Intersection intersection;

            EXPECT_TRUE(node.intersect(intersection, makeRay(Vector<Float, 3>(Float(0.5), Float(0.5), Float(0.5)), Vector<Float, 3>(0, 1, 0))));
        }

        TEST_F(BVHNodeTest, BVHNodeMissesRayPassingBesideBox) {
            BVHNode<ObjectPointer> node(Vector<Float, 3>(), Vector<Float, 3>(1, 1, 1), 0, 0);

            Intersection intersection;

            EXPECT_FALSE(node.intersect(intersection, makeRay(Vector<Float, 3>(-5, Float(1.5), Float(0.5)), Vector<Float, 3>(1, 0, 0))));
            EXPECT_FALSE(node.intersect(intersection, makeRay(Vector<Float, 3>(-5, Float(0.5), Float(-0.5)), Vector<Float, 3>(1, 0, 0))));
        }

        TEST_F(BVHNodeTest, BVHNodeMissesBoxBehindRay) {
            BVHNode<ObjectPointer> node(Vector<Float, 3>(), Vector<Float, 3>(1, 1, 1), 0, 0);

            Intersection intersection;

            EXPECT_FALSE(node.intersect(intersection, makeRay(Vector<Float, 3>(-5, Float(0.5), Float(0.5)), Vector<Float, 3>(-1, 0, 0))));
        }

        TEST_F(BVHNodeTest, BVHNodeMissesParallelRayOutsideSlab) {
            BVHNode<ObjectPointer> node(Vector<Float, 3>(), Vector<Float, 3>(1, 1, 1), 0, 0);

            Intersection intersection;

            EXPECT_FALSE(node.intersect(intersection, makeRay(Vector<Float, 3>(Float(0.5), 2, -5), Vector<Float, 3>(0, 0, 1))));
            EXPECT_FALSE(node.intersect(intersection, makeRay(Vector<Float, 3>(Float(0.5), -2, -5), Vector<Float, 3>(0, 0, 1))));
            EXPECT_TRUE(node.intersect(intersection, makeRay(Vector<Float, 3>(Float(0.5), Float(0.5), -5), Vector<Float, 3>(0, 0, 1))));
        }

        TEST_F(BVHNodeTest, BVHNodeIgnoresBoxBeyondClosestIntersection) {
            BVHNode<ObjectPointer> node(Vector<Float, 3>(), Vector<Float, 3>(1, 1, 1), 0, 0);

            Ray r = makeRay(Vector<Float, 3>(-5, Float(0.5), Float(0.5)), Vector<Float, 3>(1, 0, 0));

            Intersection closer;
            Intersection farther;

            closer.t = 2;
            farther.t = 10;

            EXPECT_FALSE(node.intersect(closer, r));
            EXPECT_TRUE(node.intersect(farther, r));
        }

        class BackgroundTest : public WorldTest {
            protected:
                template <typename T>
                void expectMatchesDirect(BackgroundPointer pointer, const T & background) {
                    Vector<Float, 3> direction = normalize(Vector<Float, 3>(Float(0.3), Float(0.5), Float(-0.8)));

                    Ray r = makeRay(Vector<Float, 3>(), direction);

                    EXPECT_EQ(pointer.getJacobian(Float(0.3)), background.getJacobian(Float(0.3)));
                    EXPECT_EQ(pointer.getPower(), background.getPower());
                    EXPECT_EQ(pointer.getProbabilityDensity(direction), background.getProbabilityDensity(direction));
                    EXPECT_EQ(pointer.evaluate(r), background.evaluate(r));
                    EXPECT_EQ(pointer.getEmission(), background.getEmission());

                    Random pointerState = state;
                    Random directState = state;

                    expectEqual(pointer.sample(pointerState), background.sample(directState));
                }
        };

        TEST_F(BackgroundTest, BackgroundPointerDispatchesToTheWrappedType) {
            Vector<Float, 1> pixels[4] = {Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3), Vector<Float, 1>(4)};
            Vector<Float, 3> rotation(Float(0.3), Float(0.2), Float(0.1));

            BackgroundPointer equirectangular = makeBackground(false, 2, 2, pixels, rotation);
            BackgroundPointer octahedral = makeBackground(true, 2, 2, pixels, rotation);

            expectMatchesDirect(equirectangular, *cast<EquirectangularBackground>(equirectangular));
            expectMatchesDirect(octahedral, *cast<OctahedralBackground>(octahedral));

            Vector<Float, 3> direction = normalize(Vector<Float, 3>(Float(0.3), Float(0.5), Float(-0.8)));

            EXPECT_NE(equirectangular.getJacobian(Float(0.3)), octahedral.getJacobian(Float(0.3)));
            EXPECT_NE(equirectangular.getProbabilityDensity(direction), octahedral.getProbabilityDensity(direction));
            EXPECT_FALSE(equirectangular.evaluate(makeRay(Vector<Float, 3>(), direction)) == octahedral.evaluate(makeRay(Vector<Float, 3>(), direction)));
        }

        TEST_F(BackgroundTest, BackgroundPointerForwardsAreaToTheWrappedType) {
            Vector<Float, 1> pixels[4] = {Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3), Vector<Float, 1>(4)};

            BackgroundPointer equirectangular = makeBackground(false, 2, 2, pixels);
            BackgroundPointer octahedral = makeBackground(true, 2, 2, pixels);

            equirectangular.setArea(2);
            octahedral.setArea(2);

            EXPECT_NEAR(equirectangular.getPower(), 40 * constants::PI, tolerances::COARSE);
            EXPECT_NEAR(octahedral.getPower(), 40 * constants::PI, tolerances::COARSE);
        }

        TEST_F(BackgroundTest, ProceduralEmissionIsTreatedAsASingleTexel) {
            SpectrumTexturePointer emission = allocator.make(CheckerTexture<SpectrumTexturePointer>(makeSpectrumTexture(1), makeSpectrumTexture(3), 2, 2, 0, 0));

            BackgroundPointer equirectangular = allocator.make(EquirectangularBackground(emission, Vector<Float, 3>()));
            BackgroundPointer octahedral = allocator.make(OctahedralBackground(emission, Vector<Float, 3>()));

            std::vector<Float> conditionalCDF, marginalCDF;

            Builder::buildCDF(octahedral, conditionalCDF, marginalCDF);

            ASSERT_EQ(int(conditionalCDF.size()), 1);
            ASSERT_EQ(int(marginalCDF.size()), 1);

            EXPECT_EQ(conditionalCDF[0], 1);
            EXPECT_EQ(marginalCDF[0], 1);

            octahedral.setCDF(allocator.allocate(conditionalCDF.data(), 1), allocator.allocate(marginalCDF.data(), 1));

            Builder::buildCDF(equirectangular, conditionalCDF, marginalCDF);

            equirectangular.setCDF(allocator.allocate(conditionalCDF.data(), 1), allocator.allocate(marginalCDF.data(), 1));

            Vector<Float, 3> direction = normalize(Vector<Float, 3>(Float(0.3), Float(0.5), Float(-0.8)));

            Float sinTheta = std::sqrt(1 - direction[1] * direction[1]);

            EXPECT_NEAR(octahedral.getProbabilityDensity(direction), 1 / (4 * constants::PI), tolerances::ACCUMULATED);
            EXPECT_NEAR(equirectangular.getProbabilityDensity(direction), 1 / (2 * constants::PI * constants::PI * sinTheta), tolerances::ACCUMULATED);

            EXPECT_NEAR(octahedral.sample(state).length(), 1, tolerances::ACCUMULATED);
            EXPECT_NEAR(equirectangular.sample(state).length(), 1, tolerances::ACCUMULATED);
        }

        TEST_F(BackgroundTest, JacobianOfEquirectangularFollowsSineOfPolarAngle) {
            BackgroundPointer background = makeConstantBackground(1);
            Vector<Float, 1> pixels[1] = {Vector<Float, 1>(1)};
            BackgroundPointer equirectangular = makeBackground(false, 1, 1, pixels);

            EXPECT_NEAR(equirectangular.getJacobian(Float(0.5)), 2 * constants::PI * constants::PI, tolerances::ACCUMULATED);
            EXPECT_NEAR(equirectangular.getJacobian(0), 0, tolerances::ACCUMULATED);
            EXPECT_NEAR(equirectangular.getJacobian(Float(0.25)), equirectangular.getJacobian(Float(0.75)), tolerances::ACCUMULATED);
            EXPECT_NEAR(background.getJacobian(Float(0.3)), 4 * constants::PI, tolerances::ACCUMULATED);
        }

        TEST_F(BackgroundTest, JacobianOfOctahedralIsConstant) {
            BackgroundPointer background = makeConstantBackground(1);

            for (Float y = 0; y <= 1; y += Float(0.25)) EXPECT_NEAR(background.getJacobian(y), 4 * constants::PI, tolerances::ACCUMULATED);
        }

        TEST_F(BackgroundTest, PowerScalesWithRadiusSquaredAndEmission) {
            BackgroundPointer background = makeConstantBackground(3);

            EXPECT_NEAR(background.getPower(), 12 * constants::PI, tolerances::COARSE);

            background.setArea(2);

            EXPECT_NEAR(background.getPower(), 48 * constants::PI, tolerances::COARSE);
        }

        TEST_F(BackgroundTest, EvaluateConstantEmission) {
            BackgroundPointer background = makeConstantBackground(Float(2.5));

            SampledSpectrum<Float> radiance = background.evaluate(makeRay(Vector<Float, 3>(), Vector<Float, 3>(0, 0, 1)));

            for (int i = 0; i < constants::HERO_COUNT; i++) EXPECT_EQ(radiance[i], Float(2.5));
        }

        TEST_F(BackgroundTest, EquirectangularEvaluateMapsPolesToRows) {
            Vector<Float, 1> pixels[2] = {Vector<Float, 1>(1), Vector<Float, 1>(3)};

            BackgroundPointer background = makeBackground(false, 1, 2, pixels);

            EXPECT_NEAR(background.evaluate(makeRay(Vector<Float, 3>(), Vector<Float, 3>(0, 1, 0)))[0], 1, tolerances::ACCUMULATED);
            EXPECT_NEAR(background.evaluate(makeRay(Vector<Float, 3>(), Vector<Float, 3>(0, -1, 0)))[0], 3, tolerances::ACCUMULATED);
        }

        TEST_F(BackgroundTest, EquirectangularEvaluateMapsAzimuthToColumns) {
            Vector<Float, 1> pixels[4] = {Vector<Float, 1>(), Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3)};

            BackgroundPointer background = makeBackground(false, 4, 1, pixels);

            Float angle = constants::PI / 4;

            EXPECT_NEAR(background.evaluate(makeRay(Vector<Float, 3>(), Vector<Float, 3>(std::cos(angle), 0, std::sin(angle))))[0], 2, tolerances::ACCUMULATED);
            EXPECT_NEAR(background.evaluate(makeRay(Vector<Float, 3>(), Vector<Float, 3>(1, 0, 0)))[0], Float(1.5), tolerances::ACCUMULATED);
        }

        TEST_F(BackgroundTest, EvaluateAppliesRotation) {
            Vector<Float, 1> pixels[4] = {Vector<Float, 1>(), Vector<Float, 1>(1), Vector<Float, 1>(2), Vector<Float, 1>(3)};

            BackgroundPointer background = makeBackground(false, 4, 1, pixels, Vector<Float, 3>(0, constants::PI / 2, 0));

            EXPECT_NEAR(background.evaluate(makeRay(Vector<Float, 3>(), Vector<Float, 3>(1, 0, 0)))[0], Float(0.5), tolerances::ACCUMULATED);
        }

        TEST_F(BackgroundTest, ConstantBackgroundDensityIsUniform) {
            BackgroundPointer background = makeConstantBackground(2);

            for (int i = 0; i < 100; i++) EXPECT_NEAR(background.getProbabilityDensity(utils::randomUnitVector(state)), 1 / (4 * constants::PI), tolerances::ACCUMULATED);
        }

        TEST_F(BackgroundTest, ConstantBackgroundSamplesUniformDirections) {
            BackgroundPointer background = makeConstantBackground(2);

            Vector<Float, 3> sum;

            for (int i = 0; i < 5000; i++) {
                Vector<Float, 3> direction = background.sample(state);

                EXPECT_NEAR(direction.length(), 1, tolerances::ACCUMULATED);

                sum += direction;
            }

            expectNear(sum / 5000, Vector<Float, 3>(), tolerances::STATISTICAL);
        }

        TEST_F(BackgroundTest, OctahedralSamplingConcentratesOnBrightTexel) {
            Vector<Float, 1> pixels[4] = {Vector<Float, 1>(), Vector<Float, 1>(), Vector<Float, 1>(), Vector<Float, 1>(1)};

            Vector<Float, 3> rotations[2] = {Vector<Float, 3>(), Vector<Float, 3>(Float(0.7), Float(-0.4), Float(1.1))};

            for (const Vector<Float, 3> & rotation : rotations) {
                BackgroundPointer background = makeBackground(true, 2, 2, pixels, rotation);

                for (int i = 0; i < 1000; i++) EXPECT_GT(background.getProbabilityDensity(background.sample(state)), 0);

                int bright = 0;
                Float sum = 0;

                for (int i = 0; i < 5000; i++) {
                    Float density = background.getProbabilityDensity(utils::randomUnitVector(state));

                    if (density > 0) bright++;

                    sum += density * 4 * constants::PI;
                }

                EXPECT_NEAR(Float(bright) / 5000, Float(0.25), 5 * std::sqrt(Float(0.25) * Float(0.75) / 5000));
                EXPECT_NEAR(sum / 5000, 1, tolerances::STATISTICAL);
            }
        }

        TEST_F(BackgroundTest, OctahedralDensityIsConstantWithinTexel) {
            Vector<Float, 1> pixels[4] = {Vector<Float, 1>(), Vector<Float, 1>(), Vector<Float, 1>(), Vector<Float, 1>(1)};

            BackgroundPointer background = makeBackground(true, 2, 2, pixels);

            int bright = 0;

            for (int i = 0; i < 1000; i++) {
                Float density = background.getProbabilityDensity(utils::randomUnitVector(state));

                if (density > 0) {
                    EXPECT_NEAR(density, 1 / constants::PI, tolerances::ACCUMULATED);

                    bright++;
                }
            }

            EXPECT_GT(bright, 0);
        }

        TEST_F(BackgroundTest, EquirectangularSamplingStaysInBrightRegion) {
            Vector<Float, 1> pixels[16] = {};

            pixels[1] = Vector<Float, 1>(1);

            BackgroundPointer background = makeBackground(false, 4, 4, pixels);

            for (int i = 0; i < 1000; i++) {
                Vector<Float, 3> direction = background.sample(state);

                EXPECT_NEAR(direction.length(), 1, tolerances::ACCUMULATED);

                EXPECT_GE(direction[1], std::cos(constants::PI / 4) - tolerances::ACCUMULATED);
                EXPECT_GE(direction[0], -tolerances::ACCUMULATED);
                EXPECT_LE(direction[2], tolerances::ACCUMULATED);

                EXPECT_GT(background.getProbabilityDensity(direction), 0);
            }
        }

        TEST_F(BackgroundTest, EquirectangularDensityVanishesInDarkRegion) {
            Vector<Float, 1> pixels[16] = {};

            pixels[1] = Vector<Float, 1>(1);

            BackgroundPointer background = makeBackground(false, 4, 4, pixels);

            EXPECT_EQ(background.getProbabilityDensity(Vector<Float, 3>(0, -1, 0)), 0);
            EXPECT_EQ(background.getProbabilityDensity(Vector<Float, 3>(-1, 0, 0)), 0);
        }

        TEST_F(BackgroundTest, DensityMatchesTexelMassAndJacobian) {
            Vector<Float, 1> pixels[8] = {Vector<Float, 1>(1), Vector<Float, 1>(1), Vector<Float, 1>(1), Vector<Float, 1>(1), Vector<Float, 1>(1), Vector<Float, 1>(1), Vector<Float, 1>(1), Vector<Float, 1>(1)};

            BackgroundPointer background = makeBackground(false, 2, 4, pixels);

            Vector<Float, 3> direction = normalize(Vector<Float, 3>(1, Float(0.3), Float(0.4)));

            Float v = std::acos(direction[1]) / constants::PI;

            Float weights[4];
            Float total = 0;

            for (int y = 0; y < 4; y++) {
                weights[y] = background.getJacobian((Float(y) + Float(0.5)) / 4);
                total += weights[y];
            }

            int row = int(v * 4);

            EXPECT_NEAR(background.getProbabilityDensity(direction), weights[row] / total / 2 * 8 / background.getJacobian(v), tolerances::ACCUMULATED);
        }

        class SceneTest : public InstanceTest {};

        TEST_F(SceneTest, EmptySceneHasNothing) {
            Scene scene;

            EXPECT_EQ(scene.getNumBackgrounds(), 0);
            EXPECT_EQ(scene.getTotalPower(), 0);

            Intersection hit;

            EXPECT_FALSE(scene.hit(hit, makeRay(Vector<Float, 3>(), Vector<Float, 3>(0, 0, 1))));
            EXPECT_EQ(scene.lightProbabilityDensity(nullptr, -1, Vector<Float, 3>(), Vector<Float, 3>(0, 1, 0)), 0);

            const Instance * instance = nullptr;
            int objectIndex = 0;
            Float probabilityDensity = 1;

            Vector<Float, 3> direction = scene.sampleLight(Vector<Float, 3>(), probabilityDensity, instance, objectIndex, state);

            EXPECT_EQ(probabilityDensity, 0);
            EXPECT_EQ(instance, nullptr);
            EXPECT_EQ(objectIndex, -1);

            expectEqual(direction, Vector<Float, 3>(0, 1, 0));
        }

        TEST_F(SceneTest, HitFindsNearestInstance) {
            ObjectPointer * spheres = makeSpheres(1, diffuse);

            Instance * near = makeInstance(spheres, 1, nullptr, Vector<Float, 3>());
            Instance * far = makeInstance(spheres, 1, nullptr, Vector<Float, 3>(0, 0, 5));

            Scene scene = makeScene({far, near});

            Intersection hit;

            ASSERT_TRUE(scene.hit(hit, makeRay(Vector<Float, 3>(0, 0, -5), Vector<Float, 3>(0, 0, 1))));

            EXPECT_EQ(hit.instance, near);
            EXPECT_NEAR(hit.t, 4, tolerances::ACCUMULATED);

            hit = Intersection();

            ASSERT_TRUE(scene.hit(hit, makeRay(Vector<Float, 3>(0, 0, 10), Vector<Float, 3>(0, 0, -1))));

            EXPECT_EQ(hit.instance, far);
            EXPECT_NEAR(hit.t, 4, tolerances::ACCUMULATED);
        }

        TEST_F(SceneTest, HitMisses) {
            Scene scene = makeScene({makeInstance(makeSpheres(1, diffuse), 1)});

            Intersection hit;

            EXPECT_FALSE(scene.hit(hit, makeRay(Vector<Float, 3>(5, 0, -5), Vector<Float, 3>(0, 0, 1))));
            EXPECT_FALSE(scene.hit(hit, makeRay(Vector<Float, 3>(0, 0, -5), Vector<Float, 3>(0, 0, -1))));
        }

        TEST_F(SceneTest, OccludedHitDetectsBlockers) {
            Instance * light = makeInstance(makeSpheres(1, emissive), 1, nullptr, Vector<Float, 3>(0, 0, 10));
            Instance * blocker = makeInstance(makeSpheres(1, diffuse), 1, nullptr, Vector<Float, 3>(0, 0, 5));

            Scene blocked = makeScene({light, blocker}, {light});
            Scene open = makeScene({light}, {light});

            Ray r = makeRay(Vector<Float, 3>(), Vector<Float, 3>(0, 0, 1));

            Intersection blockedHit;
            Intersection openHit;
            Intersection unrestrictedHit;

            EXPECT_TRUE(blocked.hit(blockedHit, r, light, 0));
            EXPECT_FALSE(open.hit(openHit, r, light, 0));
            EXPECT_TRUE(open.hit(unrestrictedHit, r, nullptr, -1));
        }

        TEST_F(SceneTest, TotalPowerSumsBackgroundsAndLights) {
            BackgroundPointer backgrounds[2] = {makeConstantBackground(2), makeConstantBackground(1)};

            backgrounds[1].setArea(3);

            Instance * light = makeInstance(makeSpheres(1, emissive), 1);

            Scene scene = makeScene({light}, {light}, backgrounds, 2);

            EXPECT_EQ(scene.getNumBackgrounds(), 2);

            Float expected = 4 * constants::PI * 2 + 4 * constants::PI * 9 + light->getPower();

            EXPECT_NEAR(scene.getTotalPower(), expected, tolerances::COARSE * expected);
        }

        TEST_F(SceneTest, TotalPowerWithoutLightsIsBackgroundPower) {
            BackgroundPointer backgrounds[1] = {makeConstantBackground(2)};

            Scene scene = makeScene({makeInstance(makeSpheres(1, diffuse), 1)}, std::vector<Instance *>(), backgrounds, 1);

            EXPECT_NEAR(scene.getTotalPower(), 8 * constants::PI, tolerances::COARSE);
        }

        TEST_F(SceneTest, LightProbabilityDensityWeighsByPower) {
            BackgroundPointer backgrounds[1] = {makeConstantBackground(2)};

            Instance * light = makeInstance(makeSpheres(1, emissive), 1, nullptr, Vector<Float, 3>(0, 0, 5));

            Scene scene = makeScene({light}, {light}, backgrounds, 1);

            Float total = scene.getTotalPower();

            Vector<Float, 3> point;
            Vector<Float, 3> direction(0, 0, 1);

            EXPECT_NEAR(scene.lightProbabilityDensity(nullptr, -1, point, direction), scene.getBackground(0)->getProbabilityDensity(direction) * scene.getBackground(0)->getPower() / total, tolerances::ACCUMULATED);
            EXPECT_NEAR(scene.lightProbabilityDensity(light, 0, point, direction), light->getProbabilityDensity(0, point, direction) * light->getPower(0) / total, tolerances::ACCUMULATED);
        }

        TEST_F(SceneTest, SampledLightsMatchTheirDensityAndPowerShare) {
            BackgroundPointer backgrounds[1] = {makeConstantBackground(2)};

            Instance * light = makeInstance(makeSpheres(1, emissive), 1, nullptr, Vector<Float, 3>(0, 0, 5));

            Scene scene = makeScene({light}, {light}, backgrounds, 1);

            Float backgroundShare = scene.getBackground(0)->getPower() / scene.getTotalPower();

            Vector<Float, 3> point;

            int fromBackground = 0;

            for (int i = 0; i < 5000; i++) {
                const Instance * instance = nullptr;
                int objectIndex = 0;
                Float probabilityDensity = 0;

                Vector<Float, 3> direction = scene.sampleLight(point, probabilityDensity, instance, objectIndex, state);

                EXPECT_NEAR(direction.length(), 1, tolerances::ACCUMULATED);
                EXPECT_NEAR(scene.lightProbabilityDensity(instance, objectIndex, point, direction) / probabilityDensity, 1, tolerances::COARSE);

                if (!instance) fromBackground++;
                else EXPECT_EQ(instance, light);
            }

            EXPECT_NEAR(Float(fromBackground) / 5000, backgroundShare, 5 * std::sqrt(backgroundShare * (1 - backgroundShare) / 5000));
        }

        TEST_F(SceneTest, SamplingWithOnlyBackgroundsUsesBackground) {
            BackgroundPointer backgrounds[2] = {makeConstantBackground(1), makeConstantBackground(1)};

            Instance * occluder = makeInstance(makeSpheres(1, diffuse), 1);

            Scene scene = makeScene({occluder}, std::vector<Instance *>(), backgrounds, 2);

            for (int i = 0; i < 100; i++) {
                const Instance * instance = occluder;
                int objectIndex = 0;
                Float probabilityDensity = 0;

                scene.sampleLight(Vector<Float, 3>(), probabilityDensity, instance, objectIndex, state);

                EXPECT_EQ(instance, nullptr);
                EXPECT_EQ(objectIndex, -1);
                EXPECT_GT(probabilityDensity, 0);
            }
        }

        TEST_F(SceneTest, LightSamplingScansLeafWithSeveralInstances) {
            MaterialPointer dim = allocator.make(EmissiveMaterial(makeSpectrumTexture(1)));
            MaterialPointer bright = allocator.make(EmissiveMaterial(makeSpectrumTexture(3)));

            ObjectPointer * dimSphere = allocator.allocate<ObjectPointer>(1);
            ObjectPointer * brightSphere = allocator.allocate<ObjectPointer>(1);

            dimSphere[0] = allocator.make(Sphere(0, dim, nullptr, nullptr, 1));
            brightSphere[0] = allocator.make(Sphere(0, bright, nullptr, nullptr, 1));

            Instance * first = makeInstance(dimSphere, 1);
            Instance * second = makeInstance(brightSphere, 1);

            Scene scene = makeScene({first, second}, {first, second});

            int brightCount = 0;

            for (int i = 0; i < 5000; i++) {
                const Instance * instance = nullptr;
                int objectIndex = -1;
                Float probabilityDensity = 0;

                scene.sampleLight(Vector<Float, 3>(0, 0, 8), probabilityDensity, instance, objectIndex, state);

                ASSERT_NE(instance, nullptr);

                if (instance == second) brightCount++;
            }

            EXPECT_NEAR(Float(brightCount) / 5000, Float(0.75), 5 * std::sqrt(Float(0.75) * Float(0.25) / 5000));
        }

        TEST_F(SceneTest, LightSamplingDescendsSceneLightBVHInProportionToPower) {
            Instance * dim = makeInstance(makeSpheres(1, emissive), 1, nullptr, Vector<Float, 3>(-5, 0, 0));
            Instance * bright = makeInstance(makeSpheres(1, emissive), 1, nullptr, Vector<Float, 3>(5, 0, 0), Vector<Float, 3>(), Vector<Float, 3>(2, 2, 2));

            Scene scene = makeScene({dim, bright}, {dim, bright});

            int dimCount = 0;
            int brightCount = 0;

            for (int i = 0; i < 5000; i++) {
                const Instance * instance = nullptr;
                int objectIndex = -1;
                Float probabilityDensity = 0;

                scene.sampleLight(Vector<Float, 3>(0, 0, 20), probabilityDensity, instance, objectIndex, state);

                if (instance == dim) dimCount++;
                else if (instance == bright) brightCount++;
            }

            EXPECT_EQ(dimCount + brightCount, 5000);
            EXPECT_NEAR(Float(brightCount) / 5000, Float(0.8), 5 * std::sqrt(Float(0.8) * Float(0.2) / 5000));
        }
    }
}