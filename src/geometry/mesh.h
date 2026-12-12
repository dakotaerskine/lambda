#pragma once

#include "core/platform.h"
#include "math/vector.h"

namespace lambda {
    template <int N>
    requires (N >= 3)
    class Mesh {
        public:
            Mesh() : numFaces(0), vertices(nullptr), normals(nullptr), textureCoordinates(nullptr), faces(nullptr) {}

            Mesh(int _numFaces, Vector<Float, 3> * _vertices, Vector<Float, 3> * _normals, Vector<Float, 2> * _textureCoordinates, Vector<int, N> * _faces) : numFaces(_numFaces), vertices(_vertices), normals(_normals), textureCoordinates(_textureCoordinates), faces(_faces) {}

            int getNumFaces() const { return numFaces; }

            LAMBDA_HOST_DEVICE Vector<Float, 3> getVertex(int i, int j) const { return vertices ? j >= 0 && j < N ? vertices[faces[i][j]] : Vector<Float, 3>() : Vector<Float, 3>(); }

            LAMBDA_DEVICE bool hasNormals() const { return normals != nullptr; }

            LAMBDA_DEVICE bool hasTextureCoordinates() const { return textureCoordinates != nullptr; }

            LAMBDA_DEVICE Vector<Float, 3> getNormal(int i, int j) const { return normals ? j >= 0 && j < N ? normals[faces[i][j]] : Vector<Float, 3>() : Vector<Float, 3>(); }

            LAMBDA_DEVICE Vector<Float, 2> getTextureCoordinate(int i, int j) const { return textureCoordinates ? j >= 0 && j < N ? textureCoordinates[faces[i][j]] : Vector<Float, 2>() : Vector<Float, 2>(); }

        private:
            int numFaces;
            Vector<Float, 3> * vertices, * normals;
            Vector<Float, 2> * textureCoordinates;
            Vector<int, N> * faces;
    };
}