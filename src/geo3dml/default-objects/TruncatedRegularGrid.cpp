// UTF-8编码
#include "TruncatedRegularGrid.h"

using namespace geo3dml::geometry;

TruncatedRegularGrid::TruncatedRegularGrid() {

}

TruncatedRegularGrid::~TruncatedRegularGrid() {

}

int TruncatedRegularGrid::AppendVertex(double x, double y, double z) {
    vertices_.emplace_back(Point3D(x, y, z));
    return vertices_.size() - 1;
}

int TruncatedRegularGrid::GetVertexCount() const {
    return vertices_.size();
}

bool TruncatedRegularGrid::GetVertexAt(int i, double& x, double& y, double& z) const {
    if (i < 0 || i >= static_cast<int>(vertices_.size())) {
        return false;
    }
    const Point3D& pt = vertices_[i];
    x = pt.x;
    y = pt.y;
    z = pt.z;
    return true;
}

int TruncatedRegularGrid::AppendFace(const std::list<int>& vertices) {
    if (vertices.size() < 3) {
        return -1;
    }
    int vertexCount = static_cast<int>(vertices_.size());
    for (int v : vertices) {
        if (v < 0 || v >= vertexCount) {
            return -1;
        }
    }
    Face face;
    face.vertices = vertices;
    faces_.emplace_back(face);
    return static_cast<int>(faces_.size()) - 1;
}

int TruncatedRegularGrid::GetFaceCount() const {
    return faces_.size();
}

bool TruncatedRegularGrid::GetFaceAt(int i, std::list<int>& vertices) const {
    if (i < 0 || i >= static_cast<int>(faces_.size())) {
        return false;
    }
    vertices = faces_[i].vertices;
    return true;
}

int TruncatedRegularGrid::AppendCell(const std::list<int>& faces, int i, int j, int k) {
    if (faces.size() < 4) {
        return -1;
    }
    int faceCount = static_cast<int>(faces_.size());
    int vertexCount = static_cast<int>(vertices_.size());
    for (int faceIndex : faces) {
        if (faceIndex < 0 || faceIndex >= faceCount) {
            return -1;
        }
        for (int v : faces_[faceIndex].vertices) {
            if (v < 0 || v >= vertexCount) {
                return -1;
            }
        }
    }
    Cell cell;
    cell.faces = faces;
    cell.i = i;
    cell.j = j;
    cell.k = k;
    cells_.emplace_back(cell);
    return static_cast<int>(cells_.size()) - 1;
}

int TruncatedRegularGrid::GetCellCount() const {
    return cells_.size();
}

bool TruncatedRegularGrid::GetCellAt(int n, std::list<int>& faces, int& i, int& j, int& k) const {
    if (n < 0 || n >= static_cast<int>(cells_.size())) {
        return false;
    }
    const Cell& cell = cells_[n];
    faces = cell.faces;
    i = cell.i;
    j = cell.j;
    k = cell.k;
    return true;
}

geo3dml::Box3D TruncatedRegularGrid::GetMinimumBoundingRectangle() const {
    geo3dml::Box3D box;
    for (auto citor = vertices_.cbegin(); citor != vertices_.cend(); ++citor) {
        box.ExtendWith(*citor);
    }
    return box;
}
