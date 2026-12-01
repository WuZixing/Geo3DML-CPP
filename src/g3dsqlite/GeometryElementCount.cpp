#include "GeometryElementCount.h"

#include <geo3dml/Annotation.h>
#include <geo3dml/CornerPointGrid.h>
#include <geo3dml/CuboidVolume.h>
#include <geo3dml/LineString.h>
#include <geo3dml/MultiLineString.h>
#include <geo3dml/MultiPoint.h>
#include <geo3dml/MultiTIN.h>
#include <geo3dml/Point.h>
#include <geo3dml/RectifiedGrid.h>
#include <geo3dml/TetrahedronVolume.h>
#include <geo3dml/TIN.h>
#include <geo3dml/TriangularPrismVolume.h>
#include <geo3dml/TruncatedRegularGrid.h>
#include <algorithm>
#include <list>
#include <set>
#include <utility>
#include <vector>

namespace g3dsqlite {

	namespace {

		void AddEdge(std::set<std::pair<int, int>>& edges, int a, int b) {
			edges.emplace(std::min(a, b), std::max(a, b));
		}

		void AddFace(std::set<std::vector<int>>& faces, std::vector<int> vertices) {
			std::sort(vertices.begin(), vertices.end());
			faces.insert(std::move(vertices));
		}

		void CountTIN(const geo3dml::TIN* tin, GeometryElementCount& count) {
			count.vertexCount += tin->GetVertexCount();
			count.faceCount += tin->GetTriangleCount();
			std::set<std::pair<int, int>> edges;
			int triangleCount = tin->GetTriangleCount();
			for (int i = 0; i < triangleCount; ++i) {
				int v1 = 0, v2 = 0, v3 = 0;
				tin->GetTriangleAt(i, v1, v2, v3);
				AddEdge(edges, v1, v2);
				AddEdge(edges, v2, v3);
				AddEdge(edges, v3, v1);
			}
			count.edgeCount += static_cast<int>(edges.size());
		}

	}

	int GeometryElementCount::OfTarget(geo3dml::ShapeProperty::SamplingTarget target) const {
		switch (target) {
		case geo3dml::ShapeProperty::Vertex:
			return vertexCount;
		case geo3dml::ShapeProperty::Edge:
			return edgeCount;
		case geo3dml::ShapeProperty::Face:
			return faceCount;
		case geo3dml::ShapeProperty::Voxel:
			return voxelCount;
		default:
			return -1;
		}
	}

	bool CountGeometryElements(const geo3dml::Geometry* geometry, GeometryElementCount& count) {
		count = GeometryElementCount();
		if (geometry == nullptr) {
			return false;
		}
		if (dynamic_cast<const geo3dml::Point*>(geometry) != nullptr) {
			count.vertexCount = 1;
			return true;
		}
		if (const geo3dml::MultiLineString* multiLine = dynamic_cast<const geo3dml::MultiLineString*>(geometry)) {
			int lineCount = multiLine->GetLineStringCount();
			for (int i = 0; i < lineCount; ++i) {
				int vertexCount = multiLine->GetVertexCountOfLineString(i);
				count.vertexCount += vertexCount;
				count.edgeCount += std::max(0, vertexCount - 1);
			}
			return true;
		}
		if (const geo3dml::LineString* line = dynamic_cast<const geo3dml::LineString*>(geometry)) {
			count.vertexCount = line->GetVertexCount();
			count.edgeCount = std::max(0, count.vertexCount - 1);
			return true;
		}
		if (const geo3dml::MultiPoint* multiPoint = dynamic_cast<const geo3dml::MultiPoint*>(geometry)) {
			count.vertexCount = multiPoint->GetPointCount();
			return true;
		}
		if (const geo3dml::TIN* tin = dynamic_cast<const geo3dml::TIN*>(geometry)) {
			CountTIN(tin, count);
			return true;
		}
		if (const geo3dml::MultiTIN* multiTin = dynamic_cast<const geo3dml::MultiTIN*>(geometry)) {
			int tinCount = multiTin->GetTINCount();
			for (int t = 0; t < tinCount; ++t) {
				count.vertexCount += multiTin->GetVertexCountOfTIN(t);
				int triangleCount = multiTin->GetTriangleCountOfTIN(t);
				count.faceCount += triangleCount;
				std::set<std::pair<int, int>> edges;
				for (int i = 0; i < triangleCount; ++i) {
					int v1 = 0, v2 = 0, v3 = 0;
					multiTin->GetTriangleOfTIN(t, i, v1, v2, v3);
					AddEdge(edges, v1, v2);
					AddEdge(edges, v2, v3);
					AddEdge(edges, v3, v1);
				}
				count.edgeCount += static_cast<int>(edges.size());
			}
			return true;
		}
		if (const geo3dml::TetrahedronVolume* volume = dynamic_cast<const geo3dml::TetrahedronVolume*>(geometry)) {
			count.vertexCount = volume->GetVertexCount();
			count.voxelCount = volume->GetTetrahedronCount();
			std::set<std::pair<int, int>> edges;
			std::set<std::vector<int>> faces;
			for (int i = 0; i < count.voxelCount; ++i) {
				int v[4] = { 0, 0, 0, 0 };
				volume->GetTetrahedronAt(i, v[0], v[1], v[2], v[3]);
				for (int a = 0; a < 4; ++a) {
					for (int b = a + 1; b < 4; ++b) {
						AddEdge(edges, v[a], v[b]);
					}
				}
				AddFace(faces, { v[0], v[1], v[2] });
				AddFace(faces, { v[0], v[1], v[3] });
				AddFace(faces, { v[0], v[2], v[3] });
				AddFace(faces, { v[1], v[2], v[3] });
			}
			count.edgeCount = static_cast<int>(edges.size());
			count.faceCount = static_cast<int>(faces.size());
			return true;
		}
		if (const geo3dml::CuboidVolume* volume = dynamic_cast<const geo3dml::CuboidVolume*>(geometry)) {
			count.vertexCount = volume->GetVertexCount();
			count.voxelCount = volume->GetCuboidCount();
			std::set<std::pair<int, int>> edges;
			std::set<std::vector<int>> faces;
			for (int i = 0; i < count.voxelCount; ++i) {
				int v[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
				volume->GetCuboidAt(i, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
				const int bottom[4] = { 0, 1, 2, 3 };
				const int top[4] = { 4, 5, 6, 7 };
				for (int n = 0; n < 4; ++n) {
					AddEdge(edges, v[bottom[n]], v[bottom[(n + 1) % 4]]);
					AddEdge(edges, v[top[n]], v[top[(n + 1) % 4]]);
					AddEdge(edges, v[bottom[n]], v[top[n]]);
					AddFace(faces, { v[bottom[n]], v[bottom[(n + 1) % 4]], v[top[(n + 1) % 4]], v[top[n]] });
				}
				AddFace(faces, { v[0], v[1], v[2], v[3] });
				AddFace(faces, { v[4], v[5], v[6], v[7] });
			}
			count.edgeCount = static_cast<int>(edges.size());
			count.faceCount = static_cast<int>(faces.size());
			return true;
		}
		if (const geo3dml::TriangularPrismVolume* volume = dynamic_cast<const geo3dml::TriangularPrismVolume*>(geometry)) {
			count.vertexCount = volume->GetVertexCount();
			count.voxelCount = volume->GetPrismCount();
			std::set<std::pair<int, int>> edges;
			std::set<std::vector<int>> faces;
			for (int i = 0; i < count.voxelCount; ++i) {
				int t[3] = { 0, 0, 0 }, b[3] = { 0, 0, 0 };
				volume->GetPrismAt(i, t[0], t[1], t[2], b[0], b[1], b[2]);
				for (int n = 0; n < 3; ++n) {
					AddEdge(edges, t[n], t[(n + 1) % 3]);
					AddEdge(edges, b[n], b[(n + 1) % 3]);
					AddEdge(edges, t[n], b[n]);
					AddFace(faces, { t[n], t[(n + 1) % 3], b[(n + 1) % 3], b[n] });
				}
				AddFace(faces, { t[0], t[1], t[2] });
				AddFace(faces, { b[0], b[1], b[2] });
			}
			count.edgeCount = static_cast<int>(edges.size());
			count.faceCount = static_cast<int>(faces.size());
			return true;
		}
		if (const geo3dml::TruncatedRegularGrid* grid = dynamic_cast<const geo3dml::TruncatedRegularGrid*>(geometry)) {
			count.vertexCount = grid->GetVertexCount();
			count.faceCount = grid->GetFaceCount();
			count.voxelCount = grid->GetCellCount();
			std::set<std::pair<int, int>> edges;
			for (int i = 0; i < count.faceCount; ++i) {
				std::list<int> vertices;
				grid->GetFaceAt(i, vertices);
				int previous = -1;
				int first = -1;
				for (int v : vertices) {
					if (first < 0) {
						first = v;
					}
					if (previous >= 0) {
						AddEdge(edges, previous, v);
					}
					previous = v;
				}
				if (previous >= 0 && first >= 0) {
					AddEdge(edges, previous, first);
				}
			}
			count.edgeCount = static_cast<int>(edges.size());
			return true;
		}
		if (const geo3dml::CornerPointGrid* grid = dynamic_cast<const geo3dml::CornerPointGrid*>(geometry)) {
			int dimI = 0, dimJ = 0, dimK = 0;
			grid->GetDimensions(dimI, dimJ, dimK);
			count.vertexCount = (dimI + 1) * (dimJ + 1) * (dimK + 1);
			count.voxelCount = dimI * dimJ * dimK;
			int pillarCount = (dimI + 1) * (dimJ + 1);
			int horizontalEdgesPerLevel = dimI * (dimJ + 1) + dimJ * (dimI + 1);
			count.edgeCount = pillarCount * dimK + (dimK + 1) * horizontalEdgesPerLevel;
			count.faceCount = dimK * horizontalEdgesPerLevel + (dimK + 1) * dimI * dimJ;
			return true;
		}
		if (const geo3dml::RectifiedGrid* grid = dynamic_cast<const geo3dml::RectifiedGrid*>(geometry)) {
			int lowI = 0, lowJ = 0, lowK = 0, highI = 0, highJ = 0, highK = 0;
			grid->GetCellRange(lowI, lowJ, lowK, highI, highJ, highK);
			int di = highI - lowI;
			int dj = highJ - lowJ;
			int dk = highK - lowK;
			count.vertexCount = (di + 1) * (dj + 1) * (dk + 1);
			count.voxelCount = di * dj * dk;
			count.edgeCount = di * (dj + 1) * (dk + 1) + (di + 1) * dj * (dk + 1) + (di + 1) * (dj + 1) * dk;
			count.faceCount = di * dj * (dk + 1) + di * (dj + 1) * dk + (di + 1) * dj * dk;
			return true;
		}
		return false;
	}
}
