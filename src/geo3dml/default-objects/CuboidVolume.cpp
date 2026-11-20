// UTF-8编码
#include "CuboidVolume.h"

using namespace geo3dml::geometry;

CuboidVolume::CuboidVolume() {

}

CuboidVolume::~CuboidVolume() {

}

int CuboidVolume::AppendVertex(double x, double y, double z) {
    vertices_.emplace_back(Point3D(x, y, z));
    return vertices_.size() - 1;
}

int CuboidVolume::GetVertexCount() const {
    return vertices_.size();
}

bool CuboidVolume::GetVertexAt(int i, double& x, double& y, double& z) const {
    if (i < 0 || i >= static_cast<int>(vertices_.size())) {
        return false;
    }
    const Point3D& pt = vertices_[i];
    x = pt.x;
    y = pt.y;
    z = pt.z;
    return true;
}

int CuboidVolume::AppendCuboid(int v1, int v2, int v3, int v4, int v5, int v6, int v7, int v8) {
    int vertexCount = static_cast<int>(vertices_.size());
    int indices[8] = { v1, v2, v3, v4, v5, v6, v7, v8 };
    for (int n = 0; n < 8; ++n) {
        if (indices[n] < 0 || indices[n] >= vertexCount) {
            return -1;
        }
    }
    Cuboid cuboid;
    for (int n = 0; n < 8; ++n) {
        cuboid.vertexIndices[n] = indices[n];
    }
    cuboids_.emplace_back(cuboid);
    return static_cast<int>(cuboids_.size()) - 1;
}

int CuboidVolume::GetCuboidCount() const {
    return cuboids_.size();
}

bool CuboidVolume::GetCuboidAt(int i, int& v1, int& v2, int& v3, int& v4, int& v5, int& v6, int& v7, int& v8) const {
    if (i < 0 || i >= static_cast<int>(cuboids_.size())) {
        return false;
    }
    const Cuboid& cuboid = cuboids_[i];
    v1 = cuboid.vertexIndices[0];
    v2 = cuboid.vertexIndices[1];
    v3 = cuboid.vertexIndices[2];
    v4 = cuboid.vertexIndices[3];
    v5 = cuboid.vertexIndices[4];
    v6 = cuboid.vertexIndices[5];
    v7 = cuboid.vertexIndices[6];
    v8 = cuboid.vertexIndices[7];
    return true;
}

geo3dml::Box3D CuboidVolume::GetMinimumBoundingRectangle() const {
    geo3dml::Box3D box;
    for (auto citor = vertices_.cbegin(); citor != vertices_.cend(); ++citor) {
        box.ExtendWith(*citor);
    }
    return box;
}
