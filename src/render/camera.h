#pragma once

#include "core/platform.h"
#include "core/pointer.h"
#include "core/utils.h"
#include "math/matrix.h"
#include "math/ray.h"
#include "math/spectrum.h"
#include "math/vector.h"
#include "pointer/camera.h"
#include "pointer/medium.h"

namespace lambda {
    class Camera {
        public:
            Camera() {}

            Camera(MediumPointer _medium, const Vector<Float, 3> & _position, const Vector<Float, 3> & _lookAt, const Vector<Float, 3> & _up) : medium(_medium), position(_position) {
                forward = normalize(_lookAt - _position);
                right = normalize(cross(forward, _up));
                up = cross(right, forward);
            }

            Matrix<Float, 4> getWorldToCamera() const { return Matrix<Float, 4>(right[0], right[1], right[2], -dot(right, position), up[0], up[1], up[2], -dot(up, position), forward[0], forward[1], forward[2], -dot(forward, position), 0, 0, 0, 1); }

        protected:
            LAMBDA_HOST_DEVICE const Vector<Float, 3> & getPosition() const { return position; }

            LAMBDA_HOST_DEVICE const Vector<Float, 3> & getForward() const { return forward; }

            LAMBDA_HOST_DEVICE const Vector<Float, 3> & getRight() const { return right; }

            LAMBDA_HOST_DEVICE const Vector<Float, 3> & getUp() const { return up; }

            LAMBDA_DEVICE MediumPointer getMedium() const { return medium; }

        private:
            MediumPointer medium;
            Vector<Float, 3> position, forward, right, up;
    };

    class PerspectiveCamera : public Camera {
        public:
            PerspectiveCamera() {}

            PerspectiveCamera(MediumPointer _medium, const Vector<Float, 3> & _position, const Vector<Float, 3> & _lookAt, const Vector<Float, 3> & _up, Float fov, Float aspect) : Camera(_medium, _position, _lookAt, _up) {
                Float halfHeight = std::tan(fov * Float(0.5));
                Float halfWidth = halfHeight * aspect;

                corner = getForward() - getRight() * halfWidth + getUp() * halfHeight;
                horizontal = getRight() * halfWidth * 2;
                vertical = getUp() * halfHeight * -2;
            }

            Matrix<Float, 4> getWorldToNDC() const {
                Matrix<Float, 3> m = inverse(Matrix<Float, 3>(horizontal[0], vertical[0], corner[0], horizontal[1], vertical[1], corner[1], horizontal[2], vertical[2], corner[2]));

                Vector<Float, 3> t = -(m * getPosition());

                return Matrix<Float, 4>(m(0, 0), m(0, 1), m(0, 2), t[0], m(1, 0), m(1, 1), m(1, 2), t[1], m(2, 0), m(2, 1), m(2, 2), t[2], m(2, 0), m(2, 1), m(2, 2), t[2]);
            }

            LAMBDA_DEVICE Ray getRay(Float u, Float v, const SampledSpectrum<Float> & lambdas) const {
                Vector<Float, 3> direction = normalize(corner + horizontal * u + vertical * v);

                return Ray(getPosition(), direction, lambdas, getMedium());
            }

        private:
            Vector<Float, 3> corner, horizontal, vertical;
    };

    class OrthographicCamera : public Camera {
        public:
            OrthographicCamera() {}

            OrthographicCamera(MediumPointer _medium, const Vector<Float, 3> & _position, const Vector<Float, 3> & _lookAt, const Vector<Float, 3> & _up, Float height, Float aspect) : Camera(_medium, _position, _lookAt, _up) {
                Float halfHeight = height * Float(0.5);
                Float halfWidth = halfHeight * aspect;

                corner = -getRight() * halfWidth + getUp() * halfHeight;
                horizontal = getRight() * halfWidth * 2;
                vertical = getUp() * halfHeight * -2;
            }

            Matrix<Float, 4> getWorldToNDC() const {
                Matrix<Float, 3> m = inverse(Matrix<Float, 3>(horizontal[0], vertical[0], getForward()[0], horizontal[1], vertical[1], getForward()[1], horizontal[2], vertical[2], getForward()[2]));

                Vector<Float, 3> t = -(m * (getPosition() + corner));

                return Matrix<Float, 4>(m(0, 0), m(0, 1), m(0, 2), t[0], m(1, 0), m(1, 1), m(1, 2), t[1], m(2, 0), m(2, 1), m(2, 2), t[2], 0, 0, 0, 1);
            }

            LAMBDA_DEVICE Ray getRay(Float u, Float v, const SampledSpectrum<Float> & lambdas) const {
                Vector<Float, 3> origin = getPosition() + corner + horizontal * u + vertical * v;

                return Ray(origin, getForward(), lambdas, getMedium());
            }

        private:
            Vector<Float, 3> corner, horizontal, vertical;
    };

    class SphericalCamera : public Camera {
        public:
            SphericalCamera() {}

            SphericalCamera(MediumPointer _medium, const Vector<Float, 3> & _position, const Vector<Float, 3> & _lookAt, const Vector<Float, 3> & _up) : Camera(_medium, _position, _lookAt, _up) {}

            Matrix<Float, 4> getWorldToNDC() const { return Matrix<Float, 4>(); }

            LAMBDA_DEVICE Ray getRay(Float u, Float v, const SampledSpectrum<Float> & lambdas) const {
                Float phi = u * 2 * constants::PI;
                Float theta = v * constants::PI;

                Vector<Float, 3> direction = normalize(-getForward() * std::sin(theta) * std::cos(phi) - getRight() * std::sin(theta) * std::sin(phi) + getUp() * std::cos(theta));

                return Ray(getPosition(), direction, lambdas, getMedium());
            }
    };

    inline Matrix<Float, 4> CameraPointer::getWorldToCamera() const { return dispatchHost([](auto * camera) { return camera->getWorldToCamera(); }); }

    inline Matrix<Float, 4> CameraPointer::getWorldToNDC() const { return dispatchHost([](auto * camera) { return camera->getWorldToNDC(); }); }

    LAMBDA_DEVICE inline Ray CameraPointer::getRay(Float u, Float v, const SampledSpectrum<Float> & lambdas) const { return dispatchDevice([&](auto * camera) { return camera->getRay(u, v, lambdas); }); }
}