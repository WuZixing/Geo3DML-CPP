#include "CoreGeometryCodec.h"

#include <geo3dml/Annotation.h>
#include <geo3dml/LineString.h>
#include <geo3dml/MultiLineString.h>
#include <geo3dml/MultiPoint.h>
#include <geo3dml/Point.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

namespace g3dsqlite {

	namespace {

		constexpr unsigned char GPBinaryVersion = 0;
		constexpr unsigned char FlagLittleEndian = 0x08;
		constexpr unsigned char FlagEmpty = 0x10;
		constexpr unsigned char FlagExtended = 0x20;
		constexpr unsigned char EnvelopeXYZIndicator = 2;
		constexpr unsigned int WKBPoint = 1;
		constexpr unsigned int WKBLineString = 2;
		constexpr unsigned int WKBMultiPoint = 4;
		constexpr unsigned int WKBMultiLineString = 5;
		constexpr unsigned int WKBPointZ = 1001;
		constexpr unsigned int WKBLineStringZ = 1002;
		constexpr unsigned int WKBMultiPointZ = 1004;
		constexpr unsigned int WKBMultiLineStringZ = 1005;

		void AppendByte(std::string& buffer, unsigned char value) {
			buffer.push_back(static_cast<char>(value));
		}

		void AppendUInt32LE(std::string& buffer, unsigned int value) {
			for (int i = 0; i < 4; ++i) {
				buffer.push_back(static_cast<char>((value >> (8 * i)) & 0xFF));
			}
		}

		void AppendInt32LE(std::string& buffer, int value) {
			AppendUInt32LE(buffer, static_cast<unsigned int>(value));
		}

		void AppendDoubleLE(std::string& buffer, double value) {
			std::uint64_t bits = 0;
			std::memcpy(&bits, &value, sizeof(bits));
			for (int i = 0; i < 8; ++i) {
				buffer.push_back(static_cast<char>((bits >> (8 * i)) & 0xFF));
			}
		}

		void AppendPointZ(std::string& buffer, double x, double y, double z) {
			AppendByte(buffer, 1);
			AppendUInt32LE(buffer, WKBPointZ);
			AppendDoubleLE(buffer, x);
			AppendDoubleLE(buffer, y);
			AppendDoubleLE(buffer, z);
		}

		void AppendLineStringZ(std::string& buffer, const geo3dml::LineString* line) {
			AppendByte(buffer, 1);
			AppendUInt32LE(buffer, WKBLineStringZ);
			int vertexCount = line->GetVertexCount();
			AppendUInt32LE(buffer, static_cast<unsigned int>(vertexCount));
			for (int i = 0; i < vertexCount; ++i) {
				double x = 0, y = 0, z = 0;
				line->GetVertexAt(i, x, y, z);
				AppendDoubleLE(buffer, x);
				AppendDoubleLE(buffer, y);
				AppendDoubleLE(buffer, z);
			}
		}

		int EnvelopeByteSize(int indicator) {
			switch (indicator) {
			case 0:
				return 0;
			case 1:
			case 3:
				return 32;
			case 2:
				return 48;
			case 4:
				return 64;
			default:
				return -1;
			}
		}

		class BinaryReader {
		public:
			BinaryReader(const unsigned char* data, int size) : data_(data), size_(size), pos_(0) {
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

			bool ReadCoordinates(double& x, double& y, double& z, bool hasZ, bool littleEndian) {
				if (!ReadDouble(x, littleEndian) || !ReadDouble(y, littleEndian)) {
					return false;
				}
				if (hasZ) {
					return ReadDouble(z, littleEndian);
				}
				z = 0;
				return true;
			}

		private:
			const unsigned char* data_;
			int size_;
			int pos_;
		};

		bool ReadWKBHeader(BinaryReader& reader, unsigned int& wkbType, bool& littleEndian, bool& hasZ) {
			unsigned char byteOrder = 0;
			if (!reader.ReadByte(byteOrder) || (byteOrder != 0 && byteOrder != 1)) {
				return false;
			}
			littleEndian = (byteOrder == 1);
			if (!reader.ReadUInt32(wkbType, littleEndian)) {
				return false;
			}
			hasZ = (wkbType >= 1000 && wkbType < 2000);
			return true;
		}

		bool IsPointType(unsigned int wkbType) {
			return wkbType == WKBPoint || wkbType == WKBPointZ;
		}

		bool IsLineStringType(unsigned int wkbType) {
			return wkbType == WKBLineString || wkbType == WKBLineStringZ;
		}

		bool IsMultiPointType(unsigned int wkbType) {
			return wkbType == WKBMultiPoint || wkbType == WKBMultiPointZ;
		}

		bool IsMultiLineStringType(unsigned int wkbType) {
			return wkbType == WKBMultiLineString || wkbType == WKBMultiLineStringZ;
		}

	}

	bool CoreGeometryCodec::IsCoreGeometry(const geo3dml::Geometry* geometry) {
		return dynamic_cast<const geo3dml::Point*>(geometry) != nullptr
			|| dynamic_cast<const geo3dml::LineString*>(geometry) != nullptr
			|| dynamic_cast<const geo3dml::MultiPoint*>(geometry) != nullptr
			|| dynamic_cast<const geo3dml::MultiLineString*>(geometry) != nullptr;
	}

	std::string CoreGeometryCodec::GeometryTypeName(const geo3dml::Geometry* geometry) {
		if (dynamic_cast<const geo3dml::Point*>(geometry) != nullptr) {
			return "POINT";
		}
		if (dynamic_cast<const geo3dml::MultiLineString*>(geometry) != nullptr) {
			return "MULTILINESTRING";
		}
		if (dynamic_cast<const geo3dml::LineString*>(geometry) != nullptr) {
			return "LINESTRING";
		}
		if (dynamic_cast<const geo3dml::MultiPoint*>(geometry) != nullptr) {
			return "MULTIPOINT";
		}
		return std::string();
	}

	bool CoreGeometryCodec::IsEmptyGeometry(const geo3dml::Geometry* geometry) {
		const geo3dml::Point* point = dynamic_cast<const geo3dml::Point*>(geometry);
		if (point != nullptr) {
			return std::isnan(point->GetX()) || std::isnan(point->GetY()) || std::isnan(point->GetZ());
		}
		const geo3dml::MultiLineString* multiLine = dynamic_cast<const geo3dml::MultiLineString*>(geometry);
		if (multiLine != nullptr) {
			return multiLine->GetLineStringCount() == 0;
		}
		const geo3dml::LineString* line = dynamic_cast<const geo3dml::LineString*>(geometry);
		if (line != nullptr) {
			return line->GetVertexCount() == 0;
		}
		const geo3dml::MultiPoint* multiPoint = dynamic_cast<const geo3dml::MultiPoint*>(geometry);
		if (multiPoint != nullptr) {
			return multiPoint->GetPointCount() == 0;
		}
		return false;
	}

	bool CoreGeometryCodec::Encode(const geo3dml::Geometry* geometry, int srsId, std::string& blob) {
		SetStatus(true);
		blob.clear();
		if (geometry == nullptr) {
			SetStatus(false, "几何对象为空");
			return false;
		}
		std::string wkb;
		const geo3dml::Point* point = dynamic_cast<const geo3dml::Point*>(geometry);
		const geo3dml::MultiLineString* multiLine = dynamic_cast<const geo3dml::MultiLineString*>(geometry);
		const geo3dml::LineString* line = dynamic_cast<const geo3dml::LineString*>(geometry);
		const geo3dml::MultiPoint* multiPoint = dynamic_cast<const geo3dml::MultiPoint*>(geometry);
		if (point != nullptr) {
			if (IsEmptyGeometry(point)) {
				double nan = std::numeric_limits<double>::quiet_NaN();
				AppendPointZ(wkb, nan, nan, nan);
			} else {
				AppendPointZ(wkb, point->GetX(), point->GetY(), point->GetZ());
			}
		} else if (multiLine != nullptr) {
			AppendByte(wkb, 1);
			AppendUInt32LE(wkb, WKBMultiLineStringZ);
			int lineCount = multiLine->GetLineStringCount();
			AppendUInt32LE(wkb, static_cast<unsigned int>(lineCount));
			for (int i = 0; i < lineCount; ++i) {
				AppendByte(wkb, 1);
				AppendUInt32LE(wkb, WKBLineStringZ);
				int vertexCount = multiLine->GetVertexCountOfLineString(i);
				AppendUInt32LE(wkb, static_cast<unsigned int>(vertexCount));
				for (int v = 0; v < vertexCount; ++v) {
					double x = 0, y = 0, z = 0;
					multiLine->GetVertexOfLineString(i, v, x, y, z);
					AppendDoubleLE(wkb, x);
					AppendDoubleLE(wkb, y);
					AppendDoubleLE(wkb, z);
				}
			}
		} else if (line != nullptr) {
			AppendLineStringZ(wkb, line);
		} else if (multiPoint != nullptr) {
			AppendByte(wkb, 1);
			AppendUInt32LE(wkb, WKBMultiPointZ);
			int pointCount = multiPoint->GetPointCount();
			AppendUInt32LE(wkb, static_cast<unsigned int>(pointCount));
			for (int i = 0; i < pointCount; ++i) {
				double x = 0, y = 0, z = 0;
				multiPoint->GetPointAt(i, x, y, z);
				AppendPointZ(wkb, x, y, z);
			}
		} else {
			SetStatus(false, "非核心类型几何，须以Geo3DML标准WKB扩展格式存储于g3d_shape");
			return false;
		}
		bool empty = IsEmptyGeometry(geometry);
		unsigned char flags = empty ? (FlagEmpty | FlagLittleEndian) : (EnvelopeXYZIndicator | FlagLittleEndian);
		blob.append("GP", 2);
		AppendByte(blob, GPBinaryVersion);
		AppendByte(blob, flags);
		AppendInt32LE(blob, srsId);
		if (!empty) {
			geo3dml::Box3D box = geometry->GetMinimumBoundingRectangle();
			if (box.IsEmpty()) {
				SetStatus(false, "非空几何的外包盒无效");
				return false;
			}
			AppendDoubleLE(blob, box.min.x);
			AppendDoubleLE(blob, box.max.x);
			AppendDoubleLE(blob, box.min.y);
			AppendDoubleLE(blob, box.max.y);
			AppendDoubleLE(blob, box.min.z);
			AppendDoubleLE(blob, box.max.z);
		}
		blob += wkb;
		return true;
	}

	geo3dml::Geometry* CoreGeometryCodec::Decode(const void* data, int size, geo3dml::ObjectFactory* factory) {
		SetStatus(true);
		if (factory == nullptr) {
			SetStatus(false, "几何对象工厂为空");
			return nullptr;
		}
		if (data == nullptr || size < 8) {
			SetStatus(false, "GeoPackage二进制几何字节流过短");
			return nullptr;
		}
		const unsigned char* bytes = static_cast<const unsigned char*>(data);
		if (bytes[0] != 'G' || bytes[1] != 'P') {
			SetStatus(false, "不是GeoPackage二进制几何（缺少GP魔数）");
			return nullptr;
		}
		if (bytes[2] != GPBinaryVersion) {
			SetStatus(false, "不支持的GeoPackage二进制版本");
			return nullptr;
		}
		unsigned char flags = bytes[3];
		if ((flags & FlagExtended) != 0) {
			SetStatus(false, "不支持ExtendedGeoPackageBinary编码");
			return nullptr;
		}
		bool headerLittleEndian = (flags & FlagLittleEndian) != 0;
		bool emptyFlag = (flags & FlagEmpty) != 0;
		int envelopeBytes = EnvelopeByteSize(flags & 0x07);
		if (envelopeBytes < 0) {
			SetStatus(false, "非法的GP头包络指示");
			return nullptr;
		}
		if (size < 8 + envelopeBytes) {
			SetStatus(false, "GP头包络字节数不足");
			return nullptr;
		}
		BinaryReader reader(bytes + 8 + envelopeBytes, size - 8 - envelopeBytes);
		unsigned int wkbType = 0;
		bool littleEndian = true;
		bool hasZ = false;
		if (!ReadWKBHeader(reader, wkbType, littleEndian, hasZ)) {
			SetStatus(false, "WKB载荷头解析失败");
			return nullptr;
		}
		double nan = std::numeric_limits<double>::quiet_NaN();
		if (IsPointType(wkbType)) {
			geo3dml::Point* point = factory->NewPoint();
			double x = nan, y = nan, z = nan;
			if (!emptyFlag && !reader.ReadCoordinates(x, y, z, hasZ, littleEndian)) {
				delete point;
				SetStatus(false, "WKB Point坐标解析失败");
				return nullptr;
			}
			point->SetPosition(x, y, z);
			return point;
		}
		if (IsLineStringType(wkbType)) {
			geo3dml::LineString* line = factory->NewLineString();
			unsigned int vertexCount = 0;
			if (!reader.ReadUInt32(vertexCount, littleEndian)) {
				delete line;
				SetStatus(false, "WKB LineString顶点数解析失败");
				return nullptr;
			}
			if (!emptyFlag && static_cast<std::int64_t>(vertexCount) * (hasZ ? 24 : 16) > reader.Remaining()) {
				delete line;
				SetStatus(false, "WKB LineString顶点数与字节流长度不符");
				return nullptr;
			}
			for (unsigned int i = 0; !emptyFlag && i < vertexCount; ++i) {
				double x = 0, y = 0, z = 0;
				if (!reader.ReadCoordinates(x, y, z, hasZ, littleEndian)) {
					delete line;
					SetStatus(false, "WKB LineString顶点坐标解析失败");
					return nullptr;
				}
				line->AddVertex(x, y, z);
			}
			return line;
		}
		if (IsMultiPointType(wkbType)) {
			geo3dml::MultiPoint* multiPoint = factory->NewMultiPoint();
			unsigned int pointCount = 0;
			if (!reader.ReadUInt32(pointCount, littleEndian)) {
				delete multiPoint;
				SetStatus(false, "WKB MultiPoint点数解析失败");
				return nullptr;
			}
			for (unsigned int i = 0; !emptyFlag && i < pointCount; ++i) {
				unsigned int memberType = 0;
				bool memberLittleEndian = true;
				bool memberHasZ = false;
				double x = 0, y = 0, z = 0;
				if (!ReadWKBHeader(reader, memberType, memberLittleEndian, memberHasZ) || !IsPointType(memberType)
					|| !reader.ReadCoordinates(x, y, z, memberHasZ, memberLittleEndian)) {
					delete multiPoint;
					SetStatus(false, "WKB MultiPoint成员解析失败");
					return nullptr;
				}
				multiPoint->AddPoint(x, y, z);
			}
			return multiPoint;
		}
		if (IsMultiLineStringType(wkbType)) {
			geo3dml::MultiLineString* multiLine = factory->NewMultiLineString();
			unsigned int lineCount = 0;
			if (!reader.ReadUInt32(lineCount, littleEndian)) {
				delete multiLine;
				SetStatus(false, "WKB MultiLineString线数解析失败");
				return nullptr;
			}
			for (unsigned int i = 0; !emptyFlag && i < lineCount; ++i) {
				unsigned int memberType = 0;
				bool memberLittleEndian = true;
				bool memberHasZ = false;
				unsigned int vertexCount = 0;
				if (!ReadWKBHeader(reader, memberType, memberLittleEndian, memberHasZ) || !IsLineStringType(memberType)
					|| !reader.ReadUInt32(vertexCount, memberLittleEndian)
					|| static_cast<std::int64_t>(vertexCount) * (memberHasZ ? 24 : 16) > reader.Remaining()) {
					delete multiLine;
					SetStatus(false, "WKB MultiLineString成员头解析失败");
					return nullptr;
				}
				geo3dml::LineString* line = factory->NewLineString();
				for (unsigned int v = 0; v < vertexCount; ++v) {
					double x = 0, y = 0, z = 0;
					if (!reader.ReadCoordinates(x, y, z, memberHasZ, memberLittleEndian)) {
						delete line;
						delete multiLine;
						SetStatus(false, "WKB MultiLineString成员顶点坐标解析失败");
						return nullptr;
					}
					line->AddVertex(x, y, z);
				}
				multiLine->AddLineString(line);
				delete line;
			}
			return multiLine;
		}
		SetStatus(false, "不支持的WKB几何类型：" + std::to_string(wkbType));
		return nullptr;
	}

	bool CoreGeometryCodec::ReadEnvelope(const void* data, int size, geo3dml::Box3D& envelope, bool& isEmpty) {
		envelope = geo3dml::Box3D();
		isEmpty = false;
		if (data == nullptr || size < 8) {
			return false;
		}
		const unsigned char* bytes = static_cast<const unsigned char*>(data);
		if (bytes[0] != 'G' || bytes[1] != 'P' || bytes[2] != GPBinaryVersion) {
			return false;
		}
		unsigned char flags = bytes[3];
		if ((flags & FlagExtended) != 0) {
			return false;
		}
		int envelopeBytes = EnvelopeByteSize(flags & 0x07);
		if (envelopeBytes < 0 || size < 8 + envelopeBytes) {
			return false;
		}
		isEmpty = (flags & FlagEmpty) != 0;
		if (isEmpty || envelopeBytes == 0) {
			return true;
		}
		bool littleEndian = (flags & FlagLittleEndian) != 0;
		BinaryReader reader(bytes + 8, envelopeBytes);
		double minX = 0, maxX = 0, minY = 0, maxY = 0, minZ = 0, maxZ = 0;
		if (!reader.ReadDouble(minX, littleEndian) || !reader.ReadDouble(maxX, littleEndian)
			|| !reader.ReadDouble(minY, littleEndian) || !reader.ReadDouble(maxY, littleEndian)) {
			return false;
		}
		if ((flags & 0x07) == 2 || (flags & 0x07) == 4) {
			if (!reader.ReadDouble(minZ, littleEndian) || !reader.ReadDouble(maxZ, littleEndian)) {
				return false;
			}
		}
		envelope = geo3dml::Box3D(geo3dml::Point3D(minX, minY, minZ), geo3dml::Point3D(maxX, maxY, maxZ));
		return true;
	}

	bool CoreGeometryCodec::IsOK() const {
		return isOK_;
	}

	std::string CoreGeometryCodec::Error() const {
		return errorMessage_;
	}

	void CoreGeometryCodec::SetStatus(bool isOK, const std::string& message) {
		isOK_ = isOK;
		errorMessage_ = message;
	}
}
