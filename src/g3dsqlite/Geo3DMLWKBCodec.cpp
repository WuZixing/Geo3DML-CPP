#include "Geo3DMLWKBCodec.h"

#include <geo3dml/CornerPointGrid.h>
#include <geo3dml/CuboidVolume.h>
#include <geo3dml/MultiTIN.h>
#include <geo3dml/RectifiedGrid.h>
#include <geo3dml/TetrahedronVolume.h>
#include <geo3dml/TIN.h>
#include <geo3dml/TriangularPrismVolume.h>
#include <geo3dml/TruncatedRegularGrid.h>
#include <geo3dml/Utils.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <list>
#include <map>
#include <vector>

namespace g3dsqlite {

	namespace {

		constexpr unsigned int WKBGeometryCollection = 7;
		constexpr unsigned int WKBPointZ = 1001;
		constexpr unsigned int WKBVertex = 9101;
		constexpr unsigned int WKBGeoTin = 9111;
		constexpr unsigned int WKBTriangle = 9112;
		constexpr unsigned int WKBGeoTetrahedronVolume = 9113;
		constexpr unsigned int WKBTetrahedron = 9114;
		constexpr unsigned int WKBGeoCuboidVolume = 9115;
		constexpr unsigned int WKBCuboid = 9116;
		constexpr unsigned int WKBGeoCornerPointGrid = 9117;
		constexpr unsigned int WKBGeoCornerPointGridPillar = 9118;
		constexpr unsigned int WKBGeoCornerPointGridCell = 9119;
		constexpr unsigned int WKBGeoTruncatedRegularGrid = 9120;
		constexpr unsigned int WKBGeoTruncatedRegularGridPlaneGrid = 9121;
		constexpr unsigned int WKBGeoTruncatedRegularGridFace = 9122;
		constexpr unsigned int WKBGeoTruncatedRegularGridCell = 9123;
		constexpr unsigned int WKBGeoTriangularPrismVolume = 9124;
		constexpr unsigned int WKBTriangularPrism = 9125;
		constexpr unsigned int NoNeighbor = 0xFFFFFFFF;

		void AppendByte(std::string& buffer, unsigned char value) {
			buffer.push_back(static_cast<char>(value));
		}

		void AppendUInt32(std::string& buffer, unsigned int value) {
			for (int i = 0; i < 4; ++i) {
				buffer.push_back(static_cast<char>((value >> (8 * i)) & 0xFF));
			}
		}

		void AppendDouble(std::string& buffer, double value) {
			std::uint64_t bits = 0;
			std::memcpy(&bits, &value, sizeof(bits));
			for (int i = 0; i < 8; ++i) {
				buffer.push_back(static_cast<char>((bits >> (8 * i)) & 0xFF));
			}
		}

		void AppendRecordHeader(std::string& buffer, unsigned int wkbType) {
			AppendByte(buffer, 1);
			AppendUInt32(buffer, wkbType);
		}

		void AppendPointZ(std::string& buffer, double x, double y, double z) {
			AppendRecordHeader(buffer, WKBPointZ);
			AppendDouble(buffer, x);
			AppendDouble(buffer, y);
			AppendDouble(buffer, z);
		}

		void AppendVertex(std::string& buffer, unsigned int indexNo, double x, double y, double z) {
			AppendRecordHeader(buffer, WKBVertex);
			AppendUInt32(buffer, indexNo);
			AppendPointZ(buffer, x, y, z);
		}

		void AppendTriangle(std::string& buffer, unsigned int indexNo, unsigned int v1, unsigned int v2, unsigned int v3) {
			AppendRecordHeader(buffer, WKBTriangle);
			AppendUInt32(buffer, indexNo);
			AppendUInt32(buffer, v1);
			AppendUInt32(buffer, v2);
			AppendUInt32(buffer, v3);
			for (int i = 0; i < 3; ++i) {
				AppendUInt32(buffer, NoNeighbor);
			}
		}

		class WKBReader {
		public:
			WKBReader(const unsigned char* data, int size) : data_(data), size_(size), pos_(0) {
			}

			int Remaining() const {
				return size_ - pos_;
			}

			bool ReadByte(unsigned char& value) {
				if (Remaining() < 1) {
					return false;
				}
				value = data_[pos_++];
				return true;
			}

			bool ReadUInt32(unsigned int& value, bool littleEndian) {
				if (Remaining() < 4) {
					return false;
				}
				value = 0;
				for (int i = 0; i < 4; ++i) {
					unsigned int byte = data_[pos_++];
					value |= byte << (8 * (littleEndian ? i : 3 - i));
				}
				return true;
			}

			bool ReadDouble(double& value, bool littleEndian) {
				if (Remaining() < 8) {
					return false;
				}
				std::uint64_t bits = 0;
				for (int i = 0; i < 8; ++i) {
					std::uint64_t byte = data_[pos_++];
					bits |= byte << (8 * (littleEndian ? i : 7 - i));
				}
				std::memcpy(&value, &bits, sizeof(value));
				return true;
			}

			bool ReadRecordHeader(unsigned int expectedType, unsigned int& wkbType, bool& littleEndian) {
				unsigned char byteOrder = 0;
				if (!ReadByte(byteOrder) || (byteOrder != 0 && byteOrder != 1)) {
					return false;
				}
				littleEndian = (byteOrder == 1);
				if (!ReadUInt32(wkbType, littleEndian)) {
					return false;
				}
				return expectedType == 0 || wkbType == expectedType;
			}

			bool ReadPointZ(double& x, double& y, double& z) {
				unsigned int type = 0;
				bool littleEndian = true;
				return ReadRecordHeader(WKBPointZ, type, littleEndian)
					&& ReadDouble(x, littleEndian) && ReadDouble(y, littleEndian) && ReadDouble(z, littleEndian);
			}

			bool ReadIndices(unsigned int* indices, int count, bool littleEndian) {
				for (int i = 0; i < count; ++i) {
					if (!ReadUInt32(indices[i], littleEndian)) {
						return false;
					}
				}
				return true;
			}

		private:
			const unsigned char* data_;
			int size_;
			int pos_;
		};

		struct VertexRecord {
			double x = 0;
			double y = 0;
			double z = 0;
		};

		bool MapIndex(const std::map<unsigned int, int>& indexMap, unsigned int indexNo, int& position) {
			auto it = indexMap.find(indexNo);
			if (it == indexMap.end()) {
				return false;
			}
			position = it->second;
			return true;
		}

		void CornerPositionOnPillar(const double head[3], const double tail[3], double value, bool isElevation, double pos[3]) {
			double t = 0;
			if (isElevation) {
				double deltaZ = tail[2] - head[2];
				if (!geo3dml::IsZero(deltaZ)) {
					t = (value - head[2]) / deltaZ;
				}
				pos[2] = value;
				pos[0] = head[0] + t * (tail[0] - head[0]);
				pos[1] = head[1] + t * (tail[1] - head[1]);
			} else {
				double dx = tail[0] - head[0];
				double dy = tail[1] - head[1];
				double dz = tail[2] - head[2];
				double length = std::sqrt(dx * dx + dy * dy + dz * dz);
				if (!geo3dml::IsZero(length)) {
					t = value / length;
				}
				pos[0] = head[0] + t * dx;
				pos[1] = head[1] + t * dy;
				pos[2] = head[2] + t * dz;
			}
		}

		geo3dml::TIN* DecodeTINBody(WKBReader& reader, bool littleEndian, geo3dml::ObjectFactory* factory, std::string& error) {
			geo3dml::TIN* tin = factory->NewTIN();
			unsigned int numVertices = 0;
			if (!reader.ReadUInt32(numVertices, littleEndian)
				|| static_cast<std::int64_t>(numVertices) * 38 > reader.Remaining()) {
				delete tin;
				error = "WKBGeoTin顶点数非法";
				return nullptr;
			}
			std::map<unsigned int, int> vertexMap;
			for (unsigned int i = 0; i < numVertices; ++i) {
				unsigned int type = 0, indexNo = 0;
				bool vertexLE = true;
				double x = 0, y = 0, z = 0;
				if (!reader.ReadRecordHeader(WKBVertex, type, vertexLE) || !reader.ReadUInt32(indexNo, vertexLE) || !reader.ReadPointZ(x, y, z)) {
					delete tin;
					error = "WKBVertex解析失败";
					return nullptr;
				}
				vertexMap[indexNo] = static_cast<int>(i);
				tin->AppendVertex(x, y, z);
			}
			unsigned int numTriangles = 0;
			if (!reader.ReadUInt32(numTriangles, littleEndian)
				|| static_cast<std::int64_t>(numTriangles) * 33 > reader.Remaining()) {
				delete tin;
				error = "WKBGeoTin三角形数非法";
				return nullptr;
			}
			for (unsigned int i = 0; i < numTriangles; ++i) {
				unsigned int type = 0, indexNo = 0, vertexIndices[3] = { 0, 0, 0 }, neighborIndices[3] = { 0, 0, 0 };
				bool triangleLE = true;
				if (!reader.ReadRecordHeader(WKBTriangle, type, triangleLE) || !reader.ReadUInt32(indexNo, triangleLE)
					|| !reader.ReadIndices(vertexIndices, 3, triangleLE) || !reader.ReadIndices(neighborIndices, 3, triangleLE)) {
					delete tin;
					error = "WKBTriangle解析失败";
					return nullptr;
				}
				int v1 = 0, v2 = 0, v3 = 0;
				if (!MapIndex(vertexMap, vertexIndices[0], v1) || !MapIndex(vertexMap, vertexIndices[1], v2) || !MapIndex(vertexMap, vertexIndices[2], v3)) {
					delete tin;
					error = "WKBTriangle引用了不存在的顶点IndexNo";
					return nullptr;
				}
				tin->AppendTriangle(v1, v2, v3);
			}
			return tin;
		}

	}

	bool Geo3DMLWKBCodec::IsWKBExtendedGeometry(const geo3dml::Geometry* geometry) {
		return dynamic_cast<const geo3dml::TIN*>(geometry) != nullptr
			|| dynamic_cast<const geo3dml::MultiTIN*>(geometry) != nullptr
			|| dynamic_cast<const geo3dml::CornerPointGrid*>(geometry) != nullptr
			|| dynamic_cast<const geo3dml::CuboidVolume*>(geometry) != nullptr
			|| dynamic_cast<const geo3dml::TetrahedronVolume*>(geometry) != nullptr
			|| dynamic_cast<const geo3dml::TriangularPrismVolume*>(geometry) != nullptr
			|| dynamic_cast<const geo3dml::TruncatedRegularGrid*>(geometry) != nullptr;
	}

	bool Geo3DMLWKBCodec::Encode(const geo3dml::Geometry* geometry, std::string& blob) {
		SetStatus(true);
		blob.clear();
		if (geometry == nullptr) {
			SetStatus(false, "几何对象为空");
			return false;
		}
		if (const geo3dml::TIN* tin = dynamic_cast<const geo3dml::TIN*>(geometry)) {
			AppendRecordHeader(blob, WKBGeoTin);
			int vertexCount = tin->GetVertexCount();
			AppendUInt32(blob, static_cast<unsigned int>(vertexCount));
			for (int i = 0; i < vertexCount; ++i) {
				double x = 0, y = 0, z = 0;
				tin->GetVertexAt(i, x, y, z);
				AppendVertex(blob, static_cast<unsigned int>(i), x, y, z);
			}
			int triangleCount = tin->GetTriangleCount();
			AppendUInt32(blob, static_cast<unsigned int>(triangleCount));
			for (int i = 0; i < triangleCount; ++i) {
				int v1 = 0, v2 = 0, v3 = 0;
				tin->GetTriangleAt(i, v1, v2, v3);
				AppendTriangle(blob, static_cast<unsigned int>(i), static_cast<unsigned int>(v1), static_cast<unsigned int>(v2), static_cast<unsigned int>(v3));
			}
			return true;
		}
		if (const geo3dml::MultiTIN* multiTin = dynamic_cast<const geo3dml::MultiTIN*>(geometry)) {
			AppendRecordHeader(blob, WKBGeometryCollection);
			int tinCount = multiTin->GetTINCount();
			AppendUInt32(blob, static_cast<unsigned int>(tinCount));
			for (int t = 0; t < tinCount; ++t) {
				AppendRecordHeader(blob, WKBGeoTin);
				int vertexCount = multiTin->GetVertexCountOfTIN(t);
				AppendUInt32(blob, static_cast<unsigned int>(vertexCount));
				for (int i = 0; i < vertexCount; ++i) {
					double x = 0, y = 0, z = 0;
					multiTin->GetVertexOfTIN(t, i, x, y, z);
					AppendVertex(blob, static_cast<unsigned int>(i), x, y, z);
				}
				int triangleCount = multiTin->GetTriangleCountOfTIN(t);
				AppendUInt32(blob, static_cast<unsigned int>(triangleCount));
				for (int i = 0; i < triangleCount; ++i) {
					int v1 = 0, v2 = 0, v3 = 0;
					multiTin->GetTriangleOfTIN(t, i, v1, v2, v3);
					AppendTriangle(blob, static_cast<unsigned int>(i), static_cast<unsigned int>(v1), static_cast<unsigned int>(v2), static_cast<unsigned int>(v3));
				}
			}
			return true;
		}
		if (const geo3dml::TetrahedronVolume* volume = dynamic_cast<const geo3dml::TetrahedronVolume*>(geometry)) {
			AppendRecordHeader(blob, WKBGeoTetrahedronVolume);
			int vertexCount = volume->GetVertexCount();
			AppendUInt32(blob, static_cast<unsigned int>(vertexCount));
			for (int i = 0; i < vertexCount; ++i) {
				double x = 0, y = 0, z = 0;
				volume->GetVertexAt(i, x, y, z);
				AppendVertex(blob, static_cast<unsigned int>(i), x, y, z);
			}
			int cellCount = volume->GetTetrahedronCount();
			AppendUInt32(blob, static_cast<unsigned int>(cellCount));
			for (int i = 0; i < cellCount; ++i) {
				int v1 = 0, v2 = 0, v3 = 0, v4 = 0;
				volume->GetTetrahedronAt(i, v1, v2, v3, v4);
				AppendRecordHeader(blob, WKBTetrahedron);
				AppendUInt32(blob, static_cast<unsigned int>(i));
				AppendUInt32(blob, static_cast<unsigned int>(v1));
				AppendUInt32(blob, static_cast<unsigned int>(v2));
				AppendUInt32(blob, static_cast<unsigned int>(v3));
				AppendUInt32(blob, static_cast<unsigned int>(v4));
				for (int n = 0; n < 4; ++n) {
					AppendUInt32(blob, NoNeighbor);
				}
			}
			return true;
		}
		if (const geo3dml::CuboidVolume* volume = dynamic_cast<const geo3dml::CuboidVolume*>(geometry)) {
			AppendRecordHeader(blob, WKBGeoCuboidVolume);
			int vertexCount = volume->GetVertexCount();
			AppendUInt32(blob, static_cast<unsigned int>(vertexCount));
			for (int i = 0; i < vertexCount; ++i) {
				double x = 0, y = 0, z = 0;
				volume->GetVertexAt(i, x, y, z);
				AppendVertex(blob, static_cast<unsigned int>(i), x, y, z);
			}
			int cellCount = volume->GetCuboidCount();
			AppendUInt32(blob, static_cast<unsigned int>(cellCount));
			for (int i = 0; i < cellCount; ++i) {
				int v[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
				volume->GetCuboidAt(i, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
				AppendRecordHeader(blob, WKBCuboid);
				AppendUInt32(blob, static_cast<unsigned int>(i));
				for (int n = 0; n < 8; ++n) {
					AppendUInt32(blob, static_cast<unsigned int>(v[n]));
				}
			}
			return true;
		}
		if (const geo3dml::CornerPointGrid* grid = dynamic_cast<const geo3dml::CornerPointGrid*>(geometry)) {
			int dimI = 0, dimJ = 0, dimK = 0;
			grid->GetDimensions(dimI, dimJ, dimK);
			AppendRecordHeader(blob, WKBGeoCornerPointGrid);
			AppendUInt32(blob, static_cast<unsigned int>(dimI));
			AppendUInt32(blob, static_cast<unsigned int>(dimJ));
			AppendUInt32(blob, static_cast<unsigned int>(dimK));
			for (int j = 0; j <= dimJ; ++j) {
				for (int i = 0; i <= dimI; ++i) {
					double head[3] = { 0, 0, 0 }, tail[3] = { 0, 0, 0 };
					grid->GetPillarAt(i, j, head, tail);
					AppendRecordHeader(blob, WKBGeoCornerPointGridPillar);
					AppendPointZ(blob, head[0], head[1], head[2]);
					AppendPointZ(blob, tail[0], tail[1], tail[2]);
				}
			}
			for (int k = 0; k < dimK; ++k) {
				for (int j = 0; j < dimJ; ++j) {
					for (int i = 0; i < dimI; ++i) {
						double corners[8][3];
						bool isValid = true;
						grid->GetCellAt(i, j, k, corners[0], corners[1], corners[2], corners[3], corners[4], corners[5], corners[6], corners[7], isValid);
						AppendRecordHeader(blob, WKBGeoCornerPointGridCell);
						AppendByte(blob, isValid ? 1 : 0);
						AppendByte(blob, 0);
						for (int c = 0; c < 8; ++c) {
							AppendDouble(blob, corners[c][2]);
						}
					}
				}
			}
			return true;
		}
		if (const geo3dml::TriangularPrismVolume* volume = dynamic_cast<const geo3dml::TriangularPrismVolume*>(geometry)) {
			AppendRecordHeader(blob, WKBGeoTriangularPrismVolume);
			int vertexCount = volume->GetVertexCount();
			AppendUInt32(blob, static_cast<unsigned int>(vertexCount));
			for (int i = 0; i < vertexCount; ++i) {
				double x = 0, y = 0, z = 0;
				volume->GetVertexAt(i, x, y, z);
				AppendVertex(blob, static_cast<unsigned int>(i), x, y, z);
			}
			int prismCount = volume->GetPrismCount();
			AppendUInt32(blob, static_cast<unsigned int>(prismCount));
			for (int i = 0; i < prismCount; ++i) {
				int top1 = 0, top2 = 0, top3 = 0, bottom1 = 0, bottom2 = 0, bottom3 = 0;
				volume->GetPrismAt(i, top1, top2, top3, bottom1, bottom2, bottom3);
				AppendRecordHeader(blob, WKBTriangularPrism);
				AppendUInt32(blob, static_cast<unsigned int>(i));
				AppendTriangle(blob, 0, static_cast<unsigned int>(top1), static_cast<unsigned int>(top2), static_cast<unsigned int>(top3));
				AppendTriangle(blob, 0, static_cast<unsigned int>(bottom1), static_cast<unsigned int>(bottom2), static_cast<unsigned int>(bottom3));
				for (int n = 0; n < 3; ++n) {
					AppendUInt32(blob, NoNeighbor);
				}
			}
			return true;
		}
		if (const geo3dml::TruncatedRegularGrid* grid = dynamic_cast<const geo3dml::TruncatedRegularGrid*>(geometry)) {
			AppendRecordHeader(blob, WKBGeoTruncatedRegularGrid);
			AppendRecordHeader(blob, WKBGeoTruncatedRegularGridPlaneGrid);
			const geo3dml::Point3D& origin = grid->GetPlaneGridOrigin();
			AppendPointZ(blob, origin.x, origin.y, origin.z);
			AppendDouble(blob, grid->GetPlaneGridAzimuth());
			double xSize = 0, ySize = 0;
			grid->GetPlaneGridCellSize(xSize, ySize);
			AppendDouble(blob, xSize);
			AppendDouble(blob, ySize);
			int xNumber = 0, yNumber = 0;
			grid->GetPlaneGridCellNumber(xNumber, yNumber);
			AppendUInt32(blob, static_cast<unsigned int>(xNumber));
			AppendUInt32(blob, static_cast<unsigned int>(yNumber));
			int vertexCount = grid->GetVertexCount();
			AppendUInt32(blob, static_cast<unsigned int>(vertexCount));
			for (int i = 0; i < vertexCount; ++i) {
				double x = 0, y = 0, z = 0;
				grid->GetVertexAt(i, x, y, z);
				AppendVertex(blob, static_cast<unsigned int>(i), x, y, z);
			}
			int faceCount = grid->GetFaceCount();
			AppendUInt32(blob, static_cast<unsigned int>(faceCount));
			for (int i = 0; i < faceCount; ++i) {
				std::list<int> vertices;
				grid->GetFaceAt(i, vertices);
				AppendRecordHeader(blob, WKBGeoTruncatedRegularGridFace);
				AppendUInt32(blob, static_cast<unsigned int>(i));
				AppendUInt32(blob, static_cast<unsigned int>(vertices.size()));
				for (int v : vertices) {
					AppendUInt32(blob, static_cast<unsigned int>(v));
				}
			}
			int cellCount = grid->GetCellCount();
			AppendUInt32(blob, static_cast<unsigned int>(cellCount));
			for (int i = 0; i < cellCount; ++i) {
				std::list<int> faces;
				int ci = 0, cj = 0, ck = 0;
				grid->GetCellAt(i, faces, ci, cj, ck);
				AppendRecordHeader(blob, WKBGeoTruncatedRegularGridCell);
				AppendUInt32(blob, static_cast<unsigned int>(i));
				AppendUInt32(blob, static_cast<unsigned int>(faces.size()));
				for (int f : faces) {
					AppendUInt32(blob, static_cast<unsigned int>(f));
				}
				AppendUInt32(blob, static_cast<unsigned int>(ci));
				AppendUInt32(blob, static_cast<unsigned int>(cj));
				AppendUInt32(blob, static_cast<unsigned int>(ck));
			}
			return true;
		}
		if (dynamic_cast<const geo3dml::RectifiedGrid*>(geometry) != nullptr) {
			SetStatus(false, "RectifiedGrid无WKB载荷，仅以params存储参数");
			return false;
		}
		SetStatus(false, "非WKB扩展类型几何");
		return false;
	}

	geo3dml::Geometry* Geo3DMLWKBCodec::Decode(const void* data, int size, geo3dml::ObjectFactory* factory) {
		SetStatus(true);
		if (factory == nullptr) {
			SetStatus(false, "几何对象工厂为空");
			return nullptr;
		}
		if (data == nullptr || size < 5) {
			SetStatus(false, "WKB字节流过短");
			return nullptr;
		}
		WKBReader reader(static_cast<const unsigned char*>(data), size);
		unsigned int wkbType = 0;
		bool littleEndian = true;
		if (!reader.ReadRecordHeader(0, wkbType, littleEndian)) {
			SetStatus(false, "WKB记录头解析失败");
			return nullptr;
		}
		if (wkbType == WKBGeoTin) {
			std::string error;
			geo3dml::TIN* tin = DecodeTINBody(reader, littleEndian, factory, error);
			if (tin == nullptr) {
				SetStatus(false, error);
			}
			return tin;
		}
		if (wkbType == WKBGeometryCollection) {
			unsigned int numGeometries = 0;
			if (!reader.ReadUInt32(numGeometries, littleEndian)) {
				SetStatus(false, "WKB GeometryCollection成员数解析失败");
				return nullptr;
			}
			geo3dml::MultiTIN* multiTin = factory->NewMultiTIN();
			for (unsigned int g = 0; g < numGeometries; ++g) {
				unsigned int memberType = 0;
				bool memberLE = true;
				if (!reader.ReadRecordHeader(WKBGeoTin, memberType, memberLE)) {
					delete multiTin;
					SetStatus(false, "MultiTIN集合成员须为WKBGeoTin");
					return nullptr;
				}
				std::string error;
				geo3dml::TIN* member = DecodeTINBody(reader, memberLE, factory, error);
				if (member == nullptr) {
					delete multiTin;
					SetStatus(false, "MultiTIN成员解码失败：" + error);
					return nullptr;
				}
				multiTin->AddTIN(member);
				delete member;
			}
			return multiTin;
		}
		if (wkbType == WKBGeoTetrahedronVolume || wkbType == WKBGeoCuboidVolume || wkbType == WKBGeoTriangularPrismVolume) {
			unsigned int numVertices = 0;
			if (!reader.ReadUInt32(numVertices, littleEndian)
				|| static_cast<std::int64_t>(numVertices) * 38 > reader.Remaining()) {
				SetStatus(false, "体几何顶点数非法");
				return nullptr;
			}
			std::map<unsigned int, int> vertexMap;
			std::vector<VertexRecord> vertices;
			for (unsigned int i = 0; i < numVertices; ++i) {
				unsigned int type = 0, indexNo = 0;
				bool vertexLE = true;
				VertexRecord record;
				if (!reader.ReadRecordHeader(WKBVertex, type, vertexLE) || !reader.ReadUInt32(indexNo, vertexLE)
					|| !reader.ReadPointZ(record.x, record.y, record.z)) {
					SetStatus(false, "WKBVertex解析失败");
					return nullptr;
				}
				vertexMap[indexNo] = static_cast<int>(i);
				vertices.push_back(record);
			}
			unsigned int numCells = 0;
			if (!reader.ReadUInt32(numCells, littleEndian)) {
				SetStatus(false, "体元数解析失败");
				return nullptr;
			}
			if (wkbType == WKBGeoTetrahedronVolume) {
				if (static_cast<std::int64_t>(numCells) * 41 > reader.Remaining()) {
					SetStatus(false, "四面体体元数与字节流长度不符");
					return nullptr;
				}
				geo3dml::TetrahedronVolume* volume = factory->NewTetrahedronVolume();
				for (const VertexRecord& v : vertices) {
					volume->AppendVertex(v.x, v.y, v.z);
				}
				for (unsigned int i = 0; i < numCells; ++i) {
					unsigned int type = 0, indexNo = 0, vertexIndices[4] = { 0, 0, 0, 0 }, neighborIndices[4] = { 0, 0, 0, 0 };
					bool cellLE = true;
					if (!reader.ReadRecordHeader(WKBTetrahedron, type, cellLE) || !reader.ReadUInt32(indexNo, cellLE)
						|| !reader.ReadIndices(vertexIndices, 4, cellLE) || !reader.ReadIndices(neighborIndices, 4, cellLE)) {
						delete volume;
						SetStatus(false, "WKBTetrahedron解析失败");
						return nullptr;
					}
					int v[4] = { 0, 0, 0, 0 };
					for (int n = 0; n < 4; ++n) {
						if (!MapIndex(vertexMap, vertexIndices[n], v[n])) {
							delete volume;
							SetStatus(false, "WKBTetrahedron引用了不存在的顶点IndexNo");
							return nullptr;
						}
					}
					volume->AppendTetrahedron(v[0], v[1], v[2], v[3]);
				}
				return volume;
			}
			if (wkbType == WKBGeoCuboidVolume) {
				if (static_cast<std::int64_t>(numCells) * 41 > reader.Remaining()) {
					SetStatus(false, "六面体体元数与字节流长度不符");
					return nullptr;
				}
				geo3dml::CuboidVolume* volume = factory->NewCuboidVolume();
				for (const VertexRecord& v : vertices) {
					volume->AppendVertex(v.x, v.y, v.z);
				}
				for (unsigned int i = 0; i < numCells; ++i) {
					unsigned int type = 0, indexNo = 0, vertexIndices[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
					bool cellLE = true;
					if (!reader.ReadRecordHeader(WKBCuboid, type, cellLE) || !reader.ReadUInt32(indexNo, cellLE)
						|| !reader.ReadIndices(vertexIndices, 8, cellLE)) {
						delete volume;
						SetStatus(false, "WKBCuboid解析失败");
						return nullptr;
					}
					int v[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
					for (int n = 0; n < 8; ++n) {
						if (!MapIndex(vertexMap, vertexIndices[n], v[n])) {
							delete volume;
							SetStatus(false, "WKBCuboid引用了不存在的顶点IndexNo");
							return nullptr;
						}
					}
					volume->AppendCuboid(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
				}
				return volume;
			}
			if (static_cast<std::int64_t>(numCells) * 87 > reader.Remaining()) {
				SetStatus(false, "三棱柱体元数与字节流长度不符");
				return nullptr;
			}
			geo3dml::TriangularPrismVolume* volume = factory->NewTriangularPrismVolume();
			for (const VertexRecord& v : vertices) {
				volume->AppendVertex(v.x, v.y, v.z);
			}
			for (unsigned int i = 0; i < numCells; ++i) {
				unsigned int type = 0, indexNo = 0;
				bool prismLE = true;
				if (!reader.ReadRecordHeader(WKBTriangularPrism, type, prismLE) || !reader.ReadUInt32(indexNo, prismLE)) {
					delete volume;
					SetStatus(false, "WKBTriangularPrism解析失败");
					return nullptr;
				}
				unsigned int topIndices[3] = { 0, 0, 0 }, bottomIndices[3] = { 0, 0, 0 }, neighborIndices[3] = { 0, 0, 0 };
				for (int t = 0; t < 2; ++t) {
					unsigned int triangleType = 0, triangleIndexNo = 0, triangleNeighbors[3] = { 0, 0, 0 };
					bool triangleLE = true;
					unsigned int* triangleIndices = (t == 0) ? topIndices : bottomIndices;
					if (!reader.ReadRecordHeader(WKBTriangle, triangleType, triangleLE) || !reader.ReadUInt32(triangleIndexNo, triangleLE)
						|| !reader.ReadIndices(triangleIndices, 3, triangleLE) || !reader.ReadIndices(triangleNeighbors, 3, triangleLE)) {
						delete volume;
						SetStatus(false, "WKBTriangularPrism嵌入三角形解析失败");
						return nullptr;
					}
				}
				if (!reader.ReadIndices(neighborIndices, 3, prismLE)) {
					delete volume;
					SetStatus(false, "WKBTriangularPrism邻接表解析失败");
					return nullptr;
				}
				int top[3] = { 0, 0, 0 }, bottom[3] = { 0, 0, 0 };
				for (int n = 0; n < 3; ++n) {
					if (!MapIndex(vertexMap, topIndices[n], top[n]) || !MapIndex(vertexMap, bottomIndices[n], bottom[n])) {
						delete volume;
						SetStatus(false, "WKBTriangularPrism引用了不存在的顶点IndexNo");
						return nullptr;
					}
				}
				volume->AppendPrism(top[0], top[1], top[2], bottom[0], bottom[1], bottom[2]);
			}
			return volume;
		}
		if (wkbType == WKBGeoCornerPointGrid) {
			unsigned int dimI = 0, dimJ = 0, dimK = 0;
			if (!reader.ReadUInt32(dimI, littleEndian) || !reader.ReadUInt32(dimJ, littleEndian) || !reader.ReadUInt32(dimK, littleEndian)
				|| dimI < 1 || dimJ < 1 || dimK < 1 || dimI > 100000 || dimJ > 100000 || dimK > 100000) {
				SetStatus(false, "角点网格维度非法");
				return nullptr;
			}
			std::int64_t numPillars = (static_cast<std::int64_t>(dimI) + 1) * (static_cast<std::int64_t>(dimJ) + 1);
			std::int64_t numCells = static_cast<std::int64_t>(dimI) * dimJ * dimK;
			if (numCells > 10000000 || numPillars * 63 + numCells * 71 > reader.Remaining()) {
				SetStatus(false, "角点网格规模超出支持范围或与字节流长度不符");
				return nullptr;
			}
			geo3dml::CornerPointGrid* grid = factory->NewCornerPointGrid(static_cast<int>(dimI), static_cast<int>(dimJ), static_cast<int>(dimK));
			std::vector<double> pillarHeads(numPillars * 3), pillarTails(numPillars * 3);
			for (std::int64_t p = 0; p < numPillars; ++p) {
				unsigned int type = 0;
				bool pillarLE = true;
				double head[3] = { 0, 0, 0 }, tail[3] = { 0, 0, 0 };
				if (!reader.ReadRecordHeader(WKBGeoCornerPointGridPillar, type, pillarLE)
					|| !reader.ReadPointZ(head[0], head[1], head[2]) || !reader.ReadPointZ(tail[0], tail[1], tail[2])) {
					delete grid;
					SetStatus(false, "WKBGeoCornerPointGridPillar解析失败");
					return nullptr;
				}
				for (int c = 0; c < 3; ++c) {
					pillarHeads[p * 3 + c] = head[c];
					pillarTails[p * 3 + c] = tail[c];
				}
				grid->AddNextPillar(head, tail);
			}
			const int cornerDX[8] = { 0, 1, 0, 1, 0, 1, 0, 1 };
			const int cornerDY[8] = { 0, 0, 1, 1, 0, 0, 1, 1 };
			for (std::int64_t c = 0; c < numCells; ++c) {
				int i = static_cast<int>(c % dimI);
				int j = static_cast<int>((c / dimI) % dimJ);
				int k = static_cast<int>(c / (static_cast<std::int64_t>(dimI) * dimJ));
				unsigned int type = 0;
				bool cellLE = true;
				unsigned char valid = 1, zValue = 0;
				double positions[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
				if (!reader.ReadRecordHeader(WKBGeoCornerPointGridCell, type, cellLE)
					|| !reader.ReadByte(valid) || !reader.ReadByte(zValue) || zValue > 1) {
					delete grid;
					SetStatus(false, "WKBGeoCornerPointGridCell解析失败");
					return nullptr;
				}
				for (int n = 0; n < 8; ++n) {
					if (!reader.ReadDouble(positions[n], cellLE)) {
						delete grid;
						SetStatus(false, "WKBGeoCornerPointGridCell位置值解析失败");
						return nullptr;
					}
				}
				double corners[8][3];
				for (int n = 0; n < 8; ++n) {
					std::int64_t pillarIndex = static_cast<std::int64_t>(j + cornerDY[n]) * (dimI + 1) + (i + cornerDX[n]);
					CornerPositionOnPillar(&pillarHeads[pillarIndex * 3], &pillarTails[pillarIndex * 3], positions[n], zValue == 0, corners[n]);
				}
				grid->AddNextCell(i, j, k, corners[0], corners[1], corners[2], corners[3], corners[4], corners[5], corners[6], corners[7], valid != 0);
			}
			return grid;
		}
		if (wkbType == WKBGeoTruncatedRegularGrid) {
			unsigned int planeType = 0;
			bool planeLE = true;
			double origin[3] = { 0, 0, 0 }, azimuth = 0, steps[2] = { 0, 0 };
			unsigned int dimension[2] = { 0, 0 };
			if (!reader.ReadRecordHeader(WKBGeoTruncatedRegularGridPlaneGrid, planeType, planeLE)
				|| !reader.ReadPointZ(origin[0], origin[1], origin[2])
				|| !reader.ReadDouble(azimuth, planeLE)
				|| !reader.ReadDouble(steps[0], planeLE) || !reader.ReadDouble(steps[1], planeLE)
				|| !reader.ReadUInt32(dimension[0], planeLE) || !reader.ReadUInt32(dimension[1], planeLE)) {
				SetStatus(false, "WKBGeoTruncatedRegularGridPlaneGrid解析失败");
				return nullptr;
			}
			geo3dml::TruncatedRegularGrid* grid = factory->NewTruncatedRegularGrid();
			grid->SetPlaneGridOrigin(geo3dml::Point3D(origin[0], origin[1], origin[2]));
			grid->SetPlaneGridAzimuth(azimuth);
			grid->SetPlaneGridCellSize(steps[0], steps[1]);
			grid->SetPlaneGridCellNumber(static_cast<int>(dimension[0]), static_cast<int>(dimension[1]));
			unsigned int numVertices = 0;
			if (!reader.ReadUInt32(numVertices, littleEndian)
				|| static_cast<std::int64_t>(numVertices) * 38 > reader.Remaining()) {
				delete grid;
				SetStatus(false, "截断规则网格顶点数非法");
				return nullptr;
			}
			std::map<unsigned int, int> vertexMap;
			for (unsigned int i = 0; i < numVertices; ++i) {
				unsigned int type = 0, indexNo = 0;
				bool vertexLE = true;
				double x = 0, y = 0, z = 0;
				if (!reader.ReadRecordHeader(WKBVertex, type, vertexLE) || !reader.ReadUInt32(indexNo, vertexLE) || !reader.ReadPointZ(x, y, z)) {
					delete grid;
					SetStatus(false, "WKBVertex解析失败");
					return nullptr;
				}
				vertexMap[indexNo] = static_cast<int>(i);
				grid->AppendVertex(x, y, z);
			}
			unsigned int numFaces = 0;
			if (!reader.ReadUInt32(numFaces, littleEndian)) {
				delete grid;
				SetStatus(false, "截断规则网格面片数解析失败");
				return nullptr;
			}
			std::map<unsigned int, int> faceMap;
			for (unsigned int i = 0; i < numFaces; ++i) {
				unsigned int type = 0, indexNo = 0, numFaceVertices = 0;
				bool faceLE = true;
				if (!reader.ReadRecordHeader(WKBGeoTruncatedRegularGridFace, type, faceLE) || !reader.ReadUInt32(indexNo, faceLE)
					|| !reader.ReadUInt32(numFaceVertices, faceLE)
					|| static_cast<std::int64_t>(numFaceVertices) * 4 > reader.Remaining()) {
					delete grid;
					SetStatus(false, "WKBGeoTruncatedRegularGridFace解析失败");
					return nullptr;
				}
				std::list<int> faceVertices;
				for (unsigned int v = 0; v < numFaceVertices; ++v) {
					unsigned int index = 0;
					int position = 0;
					if (!reader.ReadUInt32(index, faceLE) || !MapIndex(vertexMap, index, position)) {
						delete grid;
						SetStatus(false, "WKBGeoTruncatedRegularGridFace引用了不存在的顶点IndexNo");
						return nullptr;
					}
					faceVertices.push_back(position);
				}
				faceMap[indexNo] = static_cast<int>(i);
				grid->AppendFace(faceVertices);
			}
			unsigned int numCells = 0;
			if (!reader.ReadUInt32(numCells, littleEndian)) {
				delete grid;
				SetStatus(false, "截断规则网格体元数解析失败");
				return nullptr;
			}
			for (unsigned int i = 0; i < numCells; ++i) {
				unsigned int type = 0, indexNo = 0, numCellFaces = 0;
				bool cellLE = true;
				if (!reader.ReadRecordHeader(WKBGeoTruncatedRegularGridCell, type, cellLE) || !reader.ReadUInt32(indexNo, cellLE)
					|| !reader.ReadUInt32(numCellFaces, cellLE)
					|| static_cast<std::int64_t>(numCellFaces) * 4 + 12 > reader.Remaining()) {
					delete grid;
					SetStatus(false, "WKBGeoTruncatedRegularGridCell解析失败");
					return nullptr;
				}
				std::list<int> cellFaces;
				for (unsigned int f = 0; f < numCellFaces; ++f) {
					unsigned int index = 0;
					int position = 0;
					if (!reader.ReadUInt32(index, cellLE) || !MapIndex(faceMap, index, position)) {
						delete grid;
						SetStatus(false, "WKBGeoTruncatedRegularGridCell引用了不存在的面片IndexNo");
						return nullptr;
					}
					cellFaces.push_back(position);
				}
				unsigned int ci = 0, cj = 0, ck = 0;
				if (!reader.ReadUInt32(ci, cellLE) || !reader.ReadUInt32(cj, cellLE) || !reader.ReadUInt32(ck, cellLE)) {
					delete grid;
					SetStatus(false, "WKBGeoTruncatedRegularGridCell网格索引解析失败");
					return nullptr;
				}
				grid->AppendCell(cellFaces, static_cast<int>(ci), static_cast<int>(cj), static_cast<int>(ck));
			}
			return grid;
		}
		SetStatus(false, "不支持的Geo3DML WKB类型：" + std::to_string(wkbType));
		return nullptr;
	}

	bool Geo3DMLWKBCodec::IsOK() const {
		return isOK_;
	}

	std::string Geo3DMLWKBCodec::Error() const {
		return errorMessage_;
	}

	void Geo3DMLWKBCodec::SetStatus(bool isOK, const std::string& message) {
		isOK_ = isOK;
		errorMessage_ = message;
	}
}
