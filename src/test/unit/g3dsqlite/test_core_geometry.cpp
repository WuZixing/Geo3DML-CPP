#include <gtest/gtest.h>

#include <geo3dml/Annotation.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/LineString.h>
#include <geo3dml/MultiLineString.h>
#include <geo3dml/MultiPoint.h>
#include <geo3dml/Point.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <string>

#include "CoreGeometryCodec.h"

namespace {

	double ReadDoubleLE(const std::string& blob, size_t offset) {
		double value = 0;
		std::memcpy(&value, blob.data() + offset, sizeof(value));
		return value;
	}

	unsigned int ReadUInt32LE(const std::string& blob, size_t offset) {
		unsigned int value = 0;
		for (int i = 0; i < 4; ++i) {
			value |= static_cast<unsigned int>(static_cast<unsigned char>(blob[offset + i])) << (8 * i);
		}
		return value;
	}

	class CoreGeometryCodecTest : public ::testing::Test {
	protected:
		geo3dml::DefaultObjectFactory factory_;
		g3dsqlite::CoreGeometryCodec codec_;
	};

	TEST_F(CoreGeometryCodecTest, EncodePointWritesGPHeaderAndWKB) {
		std::unique_ptr<geo3dml::Point> point(factory_.NewPoint());
		point->SetPosition(1.5, -2.25, 3.75);
		std::string blob;
		ASSERT_TRUE(codec_.Encode(point.get(), 4326, blob)) << codec_.Error();
		ASSERT_EQ(blob.size(), 56u + 29u);
		EXPECT_EQ(blob[0], 'G');
		EXPECT_EQ(blob[1], 'P');
		EXPECT_EQ(static_cast<unsigned char>(blob[2]), 0);
		EXPECT_EQ(static_cast<unsigned char>(blob[3]), 0x0A);
		EXPECT_EQ(ReadUInt32LE(blob, 4), 4326u);
		EXPECT_DOUBLE_EQ(ReadDoubleLE(blob, 8), 1.5);
		EXPECT_DOUBLE_EQ(ReadDoubleLE(blob, 16), 1.5);
		EXPECT_DOUBLE_EQ(ReadDoubleLE(blob, 24), -2.25);
		EXPECT_DOUBLE_EQ(ReadDoubleLE(blob, 32), -2.25);
		EXPECT_DOUBLE_EQ(ReadDoubleLE(blob, 40), 3.75);
		EXPECT_DOUBLE_EQ(ReadDoubleLE(blob, 48), 3.75);
		EXPECT_EQ(static_cast<unsigned char>(blob[56]), 1);
		EXPECT_EQ(ReadUInt32LE(blob, 57), 1001u);
		EXPECT_DOUBLE_EQ(ReadDoubleLE(blob, 61), 1.5);
		EXPECT_DOUBLE_EQ(ReadDoubleLE(blob, 69), -2.25);
		EXPECT_DOUBLE_EQ(ReadDoubleLE(blob, 77), 3.75);
	}

	TEST_F(CoreGeometryCodecTest, RoundTripPoint) {
		std::unique_ptr<geo3dml::Point> point(factory_.NewPoint());
		point->SetPosition(12345678.123456789, -87654321.987654321, 1024.5);
		std::string blob;
		ASSERT_TRUE(codec_.Encode(point.get(), 4526, blob)) << codec_.Error();
		std::unique_ptr<geo3dml::Geometry> decoded(codec_.Decode(blob.data(), static_cast<int>(blob.size()), &factory_));
		ASSERT_NE(decoded, nullptr) << codec_.Error();
		geo3dml::Point* decodedPoint = dynamic_cast<geo3dml::Point*>(decoded.get());
		ASSERT_NE(decodedPoint, nullptr);
		EXPECT_DOUBLE_EQ(decodedPoint->GetX(), point->GetX());
		EXPECT_DOUBLE_EQ(decodedPoint->GetY(), point->GetY());
		EXPECT_DOUBLE_EQ(decodedPoint->GetZ(), point->GetZ());
	}

	TEST_F(CoreGeometryCodecTest, RoundTripLineString) {
		std::unique_ptr<geo3dml::LineString> line(factory_.NewLineString());
		line->AddVertex(0, 0, 0);
		line->AddVertex(1.25, 2.5, -3.75);
		line->AddVertex(100000.125, -200000.25, 400000.5);
		std::string blob;
		ASSERT_TRUE(codec_.Encode(line.get(), 4326, blob)) << codec_.Error();
		EXPECT_EQ(ReadUInt32LE(blob, 57), 1002u);
		EXPECT_EQ(ReadUInt32LE(blob, 61), 3u);
		std::unique_ptr<geo3dml::Geometry> decoded(codec_.Decode(blob.data(), static_cast<int>(blob.size()), &factory_));
		ASSERT_NE(decoded, nullptr) << codec_.Error();
		geo3dml::LineString* decodedLine = dynamic_cast<geo3dml::LineString*>(decoded.get());
		ASSERT_NE(decodedLine, nullptr);
		ASSERT_EQ(decodedLine->GetVertexCount(), 3);
		for (int i = 0; i < 3; ++i) {
			double x = 0, y = 0, z = 0, dx = 0, dy = 0, dz = 0;
			line->GetVertexAt(i, x, y, z);
			decodedLine->GetVertexAt(i, dx, dy, dz);
			EXPECT_DOUBLE_EQ(dx, x);
			EXPECT_DOUBLE_EQ(dy, y);
			EXPECT_DOUBLE_EQ(dz, z);
		}
	}

	TEST_F(CoreGeometryCodecTest, RoundTripMultiPointAndAnnotation) {
		std::unique_ptr<geo3dml::Annotation> annotation(factory_.NewAnnotation());
		annotation->AddPoint(1, 2, 3);
		annotation->AddPoint(4, 5, 6);
		annotation->SetLabelOfPointAt(0, "标注一");
		annotation->SetLabelOfPointAt(1, "标注二");
		std::string blob;
		ASSERT_TRUE(codec_.Encode(annotation.get(), 4326, blob)) << codec_.Error();
		EXPECT_EQ(ReadUInt32LE(blob, 57), 1004u);
		EXPECT_EQ(ReadUInt32LE(blob, 61), 2u);
		EXPECT_EQ(g3dsqlite::CoreGeometryCodec::GeometryTypeName(annotation.get()), "MULTIPOINT");
		std::unique_ptr<geo3dml::Geometry> decoded(codec_.Decode(blob.data(), static_cast<int>(blob.size()), &factory_));
		ASSERT_NE(decoded, nullptr) << codec_.Error();
		geo3dml::MultiPoint* decodedPoints = dynamic_cast<geo3dml::MultiPoint*>(decoded.get());
		ASSERT_NE(decodedPoints, nullptr);
		ASSERT_EQ(decodedPoints->GetPointCount(), 2);
		double x = 0, y = 0, z = 0;
		decodedPoints->GetPointAt(1, x, y, z);
		EXPECT_DOUBLE_EQ(x, 4);
		EXPECT_DOUBLE_EQ(y, 5);
		EXPECT_DOUBLE_EQ(z, 6);
	}

	TEST_F(CoreGeometryCodecTest, RoundTripMultiLineString) {
		std::unique_ptr<geo3dml::MultiLineString> multiLine(factory_.NewMultiLineString());
		std::unique_ptr<geo3dml::LineString> line1(factory_.NewLineString());
		line1->AddVertex(0, 0, 0);
		line1->AddVertex(1, 1, 1);
		std::unique_ptr<geo3dml::LineString> line2(factory_.NewLineString());
		line2->AddVertex(2, 2, 2);
		line2->AddVertex(3, 3, 3);
		line2->AddVertex(4, 4, 4);
		multiLine->AddLineString(line1.get());
		multiLine->AddLineString(line2.get());
		std::string blob;
		ASSERT_TRUE(codec_.Encode(multiLine.get(), 4326, blob)) << codec_.Error();
		EXPECT_EQ(ReadUInt32LE(blob, 57), 1005u);
		EXPECT_EQ(ReadUInt32LE(blob, 61), 2u);
		std::unique_ptr<geo3dml::Geometry> decoded(codec_.Decode(blob.data(), static_cast<int>(blob.size()), &factory_));
		ASSERT_NE(decoded, nullptr) << codec_.Error();
		geo3dml::MultiLineString* decodedMultiLine = dynamic_cast<geo3dml::MultiLineString*>(decoded.get());
		ASSERT_NE(decodedMultiLine, nullptr);
		ASSERT_EQ(decodedMultiLine->GetLineStringCount(), 2);
		EXPECT_EQ(decodedMultiLine->GetVertexCountOfLineString(0), 2);
		EXPECT_EQ(decodedMultiLine->GetVertexCountOfLineString(1), 3);
		double x = 0, y = 0, z = 0;
		decodedMultiLine->GetVertexOfLineString(1, 2, x, y, z);
		EXPECT_DOUBLE_EQ(x, 4);
		EXPECT_DOUBLE_EQ(y, 4);
		EXPECT_DOUBLE_EQ(z, 4);
	}

	TEST_F(CoreGeometryCodecTest, EmptyPointFollowsRequirement152) {
		std::unique_ptr<geo3dml::Point> point(factory_.NewPoint());
		double nan = std::numeric_limits<double>::quiet_NaN();
		point->SetPosition(nan, nan, nan);
		EXPECT_TRUE(g3dsqlite::CoreGeometryCodec::IsEmptyGeometry(point.get()));
		std::string blob;
		ASSERT_TRUE(codec_.Encode(point.get(), 4326, blob)) << codec_.Error();
		ASSERT_EQ(blob.size(), 8u + 29u);
		EXPECT_EQ(static_cast<unsigned char>(blob[3]), 0x18);
		EXPECT_EQ(ReadUInt32LE(blob, 9), 1001u);
		EXPECT_TRUE(std::isnan(ReadDoubleLE(blob, 13)));
		EXPECT_TRUE(std::isnan(ReadDoubleLE(blob, 21)));
		EXPECT_TRUE(std::isnan(ReadDoubleLE(blob, 29)));
		geo3dml::Box3D envelope;
		bool isEmpty = false;
		ASSERT_TRUE(g3dsqlite::CoreGeometryCodec::ReadEnvelope(blob.data(), static_cast<int>(blob.size()), envelope, isEmpty));
		EXPECT_TRUE(isEmpty);
		EXPECT_TRUE(envelope.IsEmpty());
		std::unique_ptr<geo3dml::Geometry> decoded(codec_.Decode(blob.data(), static_cast<int>(blob.size()), &factory_));
		ASSERT_NE(decoded, nullptr) << codec_.Error();
		geo3dml::Point* decodedPoint = dynamic_cast<geo3dml::Point*>(decoded.get());
		ASSERT_NE(decodedPoint, nullptr);
		EXPECT_TRUE(std::isnan(decodedPoint->GetX()));
		EXPECT_TRUE(std::isnan(decodedPoint->GetY()));
		EXPECT_TRUE(std::isnan(decodedPoint->GetZ()));
	}

	TEST_F(CoreGeometryCodecTest, EmptyCollectionsFollowRequirement152) {
		std::unique_ptr<geo3dml::LineString> line(factory_.NewLineString());
		std::unique_ptr<geo3dml::MultiPoint> multiPoint(factory_.NewMultiPoint());
		std::unique_ptr<geo3dml::MultiLineString> multiLine(factory_.NewMultiLineString());
		std::string blob;
		ASSERT_TRUE(codec_.Encode(line.get(), 4326, blob)) << codec_.Error();
		EXPECT_EQ(static_cast<unsigned char>(blob[3]), 0x18);
		EXPECT_EQ(ReadUInt32LE(blob, 13), 0u);
		std::unique_ptr<geo3dml::Geometry> decodedLine(codec_.Decode(blob.data(), static_cast<int>(blob.size()), &factory_));
		ASSERT_NE(decodedLine, nullptr) << codec_.Error();
		EXPECT_EQ(dynamic_cast<geo3dml::LineString*>(decodedLine.get())->GetVertexCount(), 0);

		ASSERT_TRUE(codec_.Encode(multiPoint.get(), 4326, blob)) << codec_.Error();
		EXPECT_EQ(static_cast<unsigned char>(blob[3]), 0x18);
		std::unique_ptr<geo3dml::Geometry> decodedPoints(codec_.Decode(blob.data(), static_cast<int>(blob.size()), &factory_));
		ASSERT_NE(decodedPoints, nullptr) << codec_.Error();
		EXPECT_EQ(dynamic_cast<geo3dml::MultiPoint*>(decodedPoints.get())->GetPointCount(), 0);

		ASSERT_TRUE(codec_.Encode(multiLine.get(), 4326, blob)) << codec_.Error();
		EXPECT_EQ(static_cast<unsigned char>(blob[3]), 0x18);
		std::unique_ptr<geo3dml::Geometry> decodedLines(codec_.Decode(blob.data(), static_cast<int>(blob.size()), &factory_));
		ASSERT_NE(decodedLines, nullptr) << codec_.Error();
		EXPECT_EQ(dynamic_cast<geo3dml::MultiLineString*>(decodedLines.get())->GetLineStringCount(), 0);
	}

	TEST_F(CoreGeometryCodecTest, ReadEnvelopeReturnsXYZBounds) {
		std::unique_ptr<geo3dml::LineString> line(factory_.NewLineString());
		line->AddVertex(-1, 5, 10);
		line->AddVertex(3, -2, 20);
		std::string blob;
		ASSERT_TRUE(codec_.Encode(line.get(), 4326, blob)) << codec_.Error();
		geo3dml::Box3D envelope;
		bool isEmpty = true;
		ASSERT_TRUE(g3dsqlite::CoreGeometryCodec::ReadEnvelope(blob.data(), static_cast<int>(blob.size()), envelope, isEmpty));
		EXPECT_FALSE(isEmpty);
		EXPECT_DOUBLE_EQ(envelope.min.x, -1);
		EXPECT_DOUBLE_EQ(envelope.max.x, 3);
		EXPECT_DOUBLE_EQ(envelope.min.y, -2);
		EXPECT_DOUBLE_EQ(envelope.max.y, 5);
		EXPECT_DOUBLE_EQ(envelope.min.z, 10);
		EXPECT_DOUBLE_EQ(envelope.max.z, 20);
	}

	TEST_F(CoreGeometryCodecTest, DecodeBigEndianWKBPoint) {
		std::string blob("GP", 2);
		blob.push_back(0);
		blob.push_back(0x00);
		for (int i = 0; i < 4; ++i) {
			blob.push_back(0);
		}
		unsigned int typeBE = 1001;
		blob.push_back(0);
		for (int i = 3; i >= 0; --i) {
			blob.push_back(static_cast<char>((typeBE >> (8 * i)) & 0xFF));
		}
		double coordinates[3] = { 7.5, 8.5, 9.5 };
		for (double coordinate : coordinates) {
			std::uint64_t bits = 0;
			std::memcpy(&bits, &coordinate, sizeof(bits));
			for (int i = 7; i >= 0; --i) {
				blob.push_back(static_cast<char>((bits >> (8 * i)) & 0xFF));
			}
		}
		std::unique_ptr<geo3dml::Geometry> decoded(codec_.Decode(blob.data(), static_cast<int>(blob.size()), &factory_));
		ASSERT_NE(decoded, nullptr) << codec_.Error();
		geo3dml::Point* point = dynamic_cast<geo3dml::Point*>(decoded.get());
		ASSERT_NE(point, nullptr);
		EXPECT_DOUBLE_EQ(point->GetX(), 7.5);
		EXPECT_DOUBLE_EQ(point->GetY(), 8.5);
		EXPECT_DOUBLE_EQ(point->GetZ(), 9.5);
	}

	TEST_F(CoreGeometryCodecTest, RejectsMalformedBlobs) {
		std::unique_ptr<geo3dml::Point> point(factory_.NewPoint());
		point->SetPosition(1, 2, 3);
		std::string blob;
		ASSERT_TRUE(codec_.Encode(point.get(), 4326, blob)) << codec_.Error();

		std::string badMagic = blob;
		badMagic[0] = 'X';
		EXPECT_EQ(codec_.Decode(badMagic.data(), static_cast<int>(badMagic.size()), &factory_), nullptr);

		EXPECT_EQ(codec_.Decode(blob.data(), 7, &factory_), nullptr);
		EXPECT_EQ(codec_.Decode(blob.data(), static_cast<int>(blob.size()) - 1, &factory_), nullptr);

		std::string extended = blob;
		extended[3] = static_cast<char>(static_cast<unsigned char>(extended[3]) | 0x20);
		EXPECT_EQ(codec_.Decode(extended.data(), static_cast<int>(extended.size()), &factory_), nullptr);

		std::string badIndicator = blob;
		badIndicator[3] = static_cast<char>((static_cast<unsigned char>(badIndicator[3]) & 0xF8) | 5);
		EXPECT_EQ(codec_.Decode(badIndicator.data(), static_cast<int>(badIndicator.size()), &factory_), nullptr);

		std::string polygonType = blob;
		polygonType[57] = static_cast<char>(0xEB);
		polygonType[58] = static_cast<char>(0x03);
		EXPECT_EQ(codec_.Decode(polygonType.data(), static_cast<int>(polygonType.size()), &factory_), nullptr);

		EXPECT_EQ(codec_.Decode(blob.data(), static_cast<int>(blob.size()), nullptr), nullptr);
	}

	TEST_F(CoreGeometryCodecTest, EncodeRejectsExtendedGeometry) {
		std::unique_ptr<geo3dml::TIN> tin(factory_.NewTIN());
		std::string blob;
		EXPECT_FALSE(codec_.Encode(tin.get(), 4326, blob));
		EXPECT_FALSE(codec_.IsOK());
		EXPECT_FALSE(g3dsqlite::CoreGeometryCodec::IsCoreGeometry(tin.get()));
		EXPECT_TRUE(g3dsqlite::CoreGeometryCodec::GeometryTypeName(tin.get()).empty());
	}
}
