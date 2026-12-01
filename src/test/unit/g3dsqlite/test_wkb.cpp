#include <gtest/gtest.h>

#include <geo3dml/CornerPointGrid.h>
#include <geo3dml/CuboidVolume.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/MultiTIN.h>
#include <geo3dml/RectifiedGrid.h>
#include <geo3dml/TetrahedronVolume.h>
#include <geo3dml/TIN.h>
#include <geo3dml/TriangularPrismVolume.h>
#include <geo3dml/TruncatedRegularGrid.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <list>
#include <memory>
#include <string>

#include "Base64.h"
#include "BlobCompression.h"
#include "Geo3DMLWKBCodec.h"

namespace {

	unsigned int ReadUInt32LE(const std::string& blob, size_t offset) {
		unsigned int value = 0;
		for (int i = 0; i < 4; ++i) {
			value |= static_cast<unsigned int>(static_cast<unsigned char>(blob[offset + i])) << (8 * i);
		}
		return value;
	}

	class Geo3DMLWKBCodecTest : public ::testing::Test {
	protected:
		geo3dml::DefaultObjectFactory factory_;
		g3dsqlite::Geo3DMLWKBCodec codec_;
	};

	TEST_F(Geo3DMLWKBCodecTest, TINEncodingFollowsStandardLayout) {
		std::unique_ptr<geo3dml::TIN> tin(factory_.NewTIN());
		tin->AppendVertex(0, 0, 0);
		tin->AppendVertex(1, 0, 0);
		tin->AppendVertex(0, 1, 0);
		tin->AppendTriangle(0, 1, 2);
		std::string blob;
		ASSERT_TRUE(codec_.Encode(tin.get(), blob)) << codec_.Error();
		ASSERT_EQ(blob.size(), 5u + 4u + 3u * 38u + 4u + 33u);
		EXPECT_EQ(static_cast<unsigned char>(blob[0]), 1);
		EXPECT_EQ(ReadUInt32LE(blob, 1), 9111u);
		EXPECT_EQ(ReadUInt32LE(blob, 5), 3u);
		EXPECT_EQ(ReadUInt32LE(blob, 10), 9101u);
		EXPECT_EQ(ReadUInt32LE(blob, 14), 0u);
		EXPECT_EQ(ReadUInt32LE(blob, 19), 1001u);
		size_t triangleOffset = 5 + 4 + 3 * 38 + 4;
		EXPECT_EQ(ReadUInt32LE(blob, triangleOffset + 1), 9112u);
		EXPECT_EQ(ReadUInt32LE(blob, triangleOffset + 9), 0u);
		EXPECT_EQ(ReadUInt32LE(blob, triangleOffset + 13), 1u);
		EXPECT_EQ(ReadUInt32LE(blob, triangleOffset + 17), 2u);
		EXPECT_EQ(ReadUInt32LE(blob, triangleOffset + 21), 0xFFFFFFFFu);
		EXPECT_EQ(ReadUInt32LE(blob, triangleOffset + 25), 0xFFFFFFFFu);
		EXPECT_EQ(ReadUInt32LE(blob, triangleOffset + 29), 0xFFFFFFFFu);
	}

	TEST_F(Geo3DMLWKBCodecTest, TINRoundTrip) {
		std::unique_ptr<geo3dml::TIN> tin(factory_.NewTIN());
		tin->AppendVertex(1.5, 2.25, -3.75);
		tin->AppendVertex(100000.125, -200000.5, 400000.25);
		tin->AppendVertex(0, 0, 0);
		tin->AppendVertex(5, 5, 5);
		tin->AppendTriangle(0, 1, 2);
		tin->AppendTriangle(1, 3, 2);
		std::string blob;
		ASSERT_TRUE(codec_.Encode(tin.get(), blob)) << codec_.Error();
		std::unique_ptr<geo3dml::Geometry> decoded(codec_.Decode(blob.data(), static_cast<int>(blob.size()), &factory_));
		ASSERT_NE(decoded, nullptr) << codec_.Error();
		geo3dml::TIN* decodedTin = dynamic_cast<geo3dml::TIN*>(decoded.get());
		ASSERT_NE(decodedTin, nullptr);
		ASSERT_EQ(decodedTin->GetVertexCount(), 4);
		ASSERT_EQ(decodedTin->GetTriangleCount(), 2);
		for (int i = 0; i < 4; ++i) {
			double x = 0, y = 0, z = 0, dx = 0, dy = 0, dz = 0;
			tin->GetVertexAt(i, x, y, z);
			decodedTin->GetVertexAt(i, dx, dy, dz);
			EXPECT_DOUBLE_EQ(dx, x);
			EXPECT_DOUBLE_EQ(dy, y);
			EXPECT_DOUBLE_EQ(dz, z);
		}
		int v1 = 0, v2 = 0, v3 = 0;
		decodedTin->GetTriangleAt(1, v1, v2, v3);
		EXPECT_EQ(v1, 1);
		EXPECT_EQ(v2, 3);
		EXPECT_EQ(v3, 2);
	}

	TEST_F(Geo3DMLWKBCodecTest, TINNonSequentialIndexNoMapping) {
		std::string blob;
		auto appendU32 = [&blob](unsigned int value) {
			for (int i = 0; i < 4; ++i) {
				blob.push_back(static_cast<char>((value >> (8 * i)) & 0xFF));
			}
		};
		auto appendDouble = [&blob](double value) {
			std::uint64_t bits = 0;
			std::memcpy(&bits, &value, sizeof(bits));
			for (int i = 0; i < 8; ++i) {
				blob.push_back(static_cast<char>((bits >> (8 * i)) & 0xFF));
			}
		};
		blob.push_back(1);
		appendU32(9111);
		appendU32(3);
		unsigned int indexNos[3] = { 10, 20, 30 };
		for (int i = 0; i < 3; ++i) {
			blob.push_back(1);
			appendU32(9101);
			appendU32(indexNos[i]);
			blob.push_back(1);
			appendU32(1001);
			appendDouble(i);
			appendDouble(0);
			appendDouble(0);
		}
		appendU32(1);
		blob.push_back(1);
		appendU32(9112);
		appendU32(7);
		appendU32(30);
		appendU32(10);
		appendU32(20);
		appendU32(0xFFFFFFFF);
		appendU32(0xFFFFFFFF);
		appendU32(0xFFFFFFFF);
		std::unique_ptr<geo3dml::Geometry> decoded(codec_.Decode(blob.data(), static_cast<int>(blob.size()), &factory_));
		ASSERT_NE(decoded, nullptr) << codec_.Error();
		geo3dml::TIN* tin = dynamic_cast<geo3dml::TIN*>(decoded.get());
		ASSERT_NE(tin, nullptr);
		int v1 = 0, v2 = 0, v3 = 0;
		tin->GetTriangleAt(0, v1, v2, v3);
		EXPECT_EQ(v1, 2);
		EXPECT_EQ(v2, 0);
		EXPECT_EQ(v3, 1);
	}

	TEST_F(Geo3DMLWKBCodecTest, MultiTINRoundTripAsGeometryCollection) {
		std::unique_ptr<geo3dml::MultiTIN> multiTin(factory_.NewMultiTIN());
		std::unique_ptr<geo3dml::TIN> tin1(factory_.NewTIN());
		tin1->AppendVertex(0, 0, 0);
		tin1->AppendVertex(1, 0, 0);
		tin1->AppendVertex(0, 1, 0);
		tin1->AppendTriangle(0, 1, 2);
		std::unique_ptr<geo3dml::TIN> tin2(factory_.NewTIN());
		tin2->AppendVertex(5, 5, 5);
		tin2->AppendVertex(6, 5, 5);
		tin2->AppendVertex(5, 6, 5);
		tin2->AppendTriangle(0, 1, 2);
		multiTin->AddTIN(tin1.get());
		multiTin->AddTIN(tin2.get());
		std::string blob;
		ASSERT_TRUE(codec_.Encode(multiTin.get(), blob)) << codec_.Error();
		EXPECT_EQ(ReadUInt32LE(blob, 1), 7u);
		EXPECT_EQ(ReadUInt32LE(blob, 5), 2u);
		std::unique_ptr<geo3dml::Geometry> decoded(codec_.Decode(blob.data(), static_cast<int>(blob.size()), &factory_));
		ASSERT_NE(decoded, nullptr) << codec_.Error();
		geo3dml::MultiTIN* decodedMulti = dynamic_cast<geo3dml::MultiTIN*>(decoded.get());
		ASSERT_NE(decodedMulti, nullptr);
		ASSERT_EQ(decodedMulti->GetTINCount(), 2);
		EXPECT_EQ(decodedMulti->GetVertexCountOfTIN(1), 3);
		double x = 0, y = 0, z = 0;
		decodedMulti->GetVertexOfTIN(1, 0, x, y, z);
		EXPECT_DOUBLE_EQ(x, 5);
		EXPECT_DOUBLE_EQ(y, 5);
		EXPECT_DOUBLE_EQ(z, 5);
	}

	TEST_F(Geo3DMLWKBCodecTest, TetrahedronVolumeRoundTrip) {
		std::unique_ptr<geo3dml::TetrahedronVolume> volume(factory_.NewTetrahedronVolume());
		volume->AppendVertex(0, 0, 0);
		volume->AppendVertex(1, 0, 0);
		volume->AppendVertex(0, 1, 0);
		volume->AppendVertex(0, 0, 1);
		volume->AppendVertex(1, 1, 1);
		volume->AppendTetrahedron(0, 1, 2, 3);
		volume->AppendTetrahedron(1, 2, 3, 4);
		std::string blob;
		ASSERT_TRUE(codec_.Encode(volume.get(), blob)) << codec_.Error();
		EXPECT_EQ(ReadUInt32LE(blob, 1), 9113u);
		std::unique_ptr<geo3dml::Geometry> decoded(codec_.Decode(blob.data(), static_cast<int>(blob.size()), &factory_));
		ASSERT_NE(decoded, nullptr) << codec_.Error();
		geo3dml::TetrahedronVolume* decodedVolume = dynamic_cast<geo3dml::TetrahedronVolume*>(decoded.get());
		ASSERT_NE(decodedVolume, nullptr);
		EXPECT_EQ(decodedVolume->GetVertexCount(), 5);
		ASSERT_EQ(decodedVolume->GetTetrahedronCount(), 2);
		int v1 = 0, v2 = 0, v3 = 0, v4 = 0;
		decodedVolume->GetTetrahedronAt(1, v1, v2, v3, v4);
		EXPECT_EQ(v1, 1);
		EXPECT_EQ(v2, 2);
		EXPECT_EQ(v3, 3);
		EXPECT_EQ(v4, 4);
	}

	TEST_F(Geo3DMLWKBCodecTest, CuboidVolumeRoundTrip) {
		std::unique_ptr<geo3dml::CuboidVolume> volume(factory_.NewCuboidVolume());
		for (int i = 0; i < 8; ++i) {
			volume->AppendVertex(i % 2, (i / 2) % 2, i / 4);
		}
		volume->AppendCuboid(0, 1, 3, 2, 4, 5, 7, 6);
		std::string blob;
		ASSERT_TRUE(codec_.Encode(volume.get(), blob)) << codec_.Error();
		EXPECT_EQ(ReadUInt32LE(blob, 1), 9115u);
		std::unique_ptr<geo3dml::Geometry> decoded(codec_.Decode(blob.data(), static_cast<int>(blob.size()), &factory_));
		ASSERT_NE(decoded, nullptr) << codec_.Error();
		geo3dml::CuboidVolume* decodedVolume = dynamic_cast<geo3dml::CuboidVolume*>(decoded.get());
		ASSERT_NE(decodedVolume, nullptr);
		EXPECT_EQ(decodedVolume->GetVertexCount(), 8);
		ASSERT_EQ(decodedVolume->GetCuboidCount(), 1);
		int v[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
		decodedVolume->GetCuboidAt(0, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
		EXPECT_EQ(v[0], 0);
		EXPECT_EQ(v[3], 2);
		EXPECT_EQ(v[7], 6);
	}

	TEST_F(Geo3DMLWKBCodecTest, TriangularPrismVolumeRoundTrip) {
		std::unique_ptr<geo3dml::TriangularPrismVolume> volume(factory_.NewTriangularPrismVolume());
		volume->AppendVertex(0, 0, 1);
		volume->AppendVertex(1, 0, 1);
		volume->AppendVertex(0, 1, 1);
		volume->AppendVertex(0, 0, 0);
		volume->AppendVertex(1, 0, 0);
		volume->AppendVertex(0, 1, 0);
		volume->AppendPrism(0, 1, 2, 3, 4, 5);
		std::string blob;
		ASSERT_TRUE(codec_.Encode(volume.get(), blob)) << codec_.Error();
		EXPECT_EQ(ReadUInt32LE(blob, 1), 9124u);
		std::unique_ptr<geo3dml::Geometry> decoded(codec_.Decode(blob.data(), static_cast<int>(blob.size()), &factory_));
		ASSERT_NE(decoded, nullptr) << codec_.Error();
		geo3dml::TriangularPrismVolume* decodedVolume = dynamic_cast<geo3dml::TriangularPrismVolume*>(decoded.get());
		ASSERT_NE(decodedVolume, nullptr);
		EXPECT_EQ(decodedVolume->GetVertexCount(), 6);
		ASSERT_EQ(decodedVolume->GetPrismCount(), 1);
		int top1 = 0, top2 = 0, top3 = 0, bottom1 = 0, bottom2 = 0, bottom3 = 0;
		decodedVolume->GetPrismAt(0, top1, top2, top3, bottom1, bottom2, bottom3);
		EXPECT_EQ(top1, 0);
		EXPECT_EQ(top2, 1);
		EXPECT_EQ(top3, 2);
		EXPECT_EQ(bottom1, 3);
		EXPECT_EQ(bottom2, 4);
		EXPECT_EQ(bottom3, 5);
	}

	TEST_F(Geo3DMLWKBCodecTest, CornerPointGridRoundTrip) {
		std::unique_ptr<geo3dml::CornerPointGrid> grid(factory_.NewCornerPointGrid(2, 2, 2));
		for (int j = 0; j <= 2; ++j) {
			for (int i = 0; i <= 2; ++i) {
				double head[3] = { i * 10.0, j * 10.0, 0 };
				double tail[3] = { i * 10.0, j * 10.0, -100 };
				grid->AddNextPillar(head, tail);
			}
		}
		for (int k = 0; k < 2; ++k) {
			for (int j = 0; j < 2; ++j) {
				for (int i = 0; i < 2; ++i) {
					double zBottom = -10.0 * k;
					double zTop = -10.0 * (k + 1);
					double bfl[3] = { i * 10.0, j * 10.0, zBottom };
					double bfr[3] = { (i + 1) * 10.0, j * 10.0, zBottom };
					double bbl[3] = { i * 10.0, (j + 1) * 10.0, zBottom };
					double bbr[3] = { (i + 1) * 10.0, (j + 1) * 10.0, zBottom };
					double tfl[3] = { i * 10.0, j * 10.0, zTop };
					double tfr[3] = { (i + 1) * 10.0, j * 10.0, zTop };
					double tbl[3] = { i * 10.0, (j + 1) * 10.0, zTop };
					double tbr[3] = { (i + 1) * 10.0, (j + 1) * 10.0, zTop };
					grid->AddNextCell(i, j, k, bfl, bfr, bbl, bbr, tfl, tfr, tbl, tbr, !(i == 1 && j == 1 && k == 1));
				}
			}
		}
		std::string blob;
		ASSERT_TRUE(codec_.Encode(grid.get(), blob)) << codec_.Error();
		EXPECT_EQ(ReadUInt32LE(blob, 1), 9117u);
		std::unique_ptr<geo3dml::Geometry> decoded(codec_.Decode(blob.data(), static_cast<int>(blob.size()), &factory_));
		ASSERT_NE(decoded, nullptr) << codec_.Error();
		geo3dml::CornerPointGrid* decodedGrid = dynamic_cast<geo3dml::CornerPointGrid*>(decoded.get());
		ASSERT_NE(decodedGrid, nullptr);
		int dimI = 0, dimJ = 0, dimK = 0;
		decodedGrid->GetDimensions(dimI, dimJ, dimK);
		EXPECT_EQ(dimI, 2);
		EXPECT_EQ(dimJ, 2);
		EXPECT_EQ(dimK, 2);
		double bfl[3], bfr[3], bbl[3], bbr[3], tfl[3], tfr[3], tbl[3], tbr[3];
		bool isValid = true;
		decodedGrid->GetCellAt(1, 1, 1, bfl, bfr, bbl, bbr, tfl, tfr, tbl, tbr, isValid);
		EXPECT_FALSE(isValid);
		EXPECT_DOUBLE_EQ(bfl[0], 10);
		EXPECT_DOUBLE_EQ(bfl[1], 10);
		EXPECT_DOUBLE_EQ(bfl[2], -10);
		EXPECT_DOUBLE_EQ(tbr[2], -20);
		decodedGrid->GetCellAt(0, 0, 0, bfl, bfr, bbl, bbr, tfl, tfr, tbl, tbr, isValid);
		EXPECT_TRUE(isValid);
		EXPECT_DOUBLE_EQ(tfl[2], -10);
	}

	TEST_F(Geo3DMLWKBCodecTest, TruncatedRegularGridRoundTrip) {
		std::unique_ptr<geo3dml::TruncatedRegularGrid> grid(factory_.NewTruncatedRegularGrid());
		grid->SetPlaneGridOrigin(geo3dml::Point3D(100, 200, 0));
		grid->SetPlaneGridAzimuth(30);
		grid->SetPlaneGridCellSize(10, 20);
		grid->SetPlaneGridCellNumber(2, 3);
		grid->AppendVertex(0, 0, 0);
		grid->AppendVertex(1, 0, 0);
		grid->AppendVertex(1, 1, 0);
		grid->AppendVertex(0, 1, 0);
		grid->AppendVertex(0, 0, -1);
		grid->AppendVertex(1, 0, -1);
		grid->AppendVertex(1, 1, -1);
		grid->AppendVertex(0, 1, -1);
		std::list<int> topFace = { 0, 1, 2, 3 };
		std::list<int> bottomFace = { 4, 5, 6, 7 };
		std::list<int> sideFace = { 0, 1, 5, 4 };
		std::list<int> sideFace2 = { 1, 2, 6, 5 };
		grid->AppendFace(topFace);
		grid->AppendFace(bottomFace);
		grid->AppendFace(sideFace);
		grid->AppendFace(sideFace2);
		std::list<int> cellFaces = { 0, 1, 2, 3 };
		grid->AppendCell(cellFaces, 1, 2, 3);
		std::string blob;
		ASSERT_TRUE(codec_.Encode(grid.get(), blob)) << codec_.Error();
		EXPECT_EQ(ReadUInt32LE(blob, 1), 9120u);
		EXPECT_EQ(ReadUInt32LE(blob, 6), 9121u);
		std::unique_ptr<geo3dml::Geometry> decoded(codec_.Decode(blob.data(), static_cast<int>(blob.size()), &factory_));
		ASSERT_NE(decoded, nullptr) << codec_.Error();
		geo3dml::TruncatedRegularGrid* decodedGrid = dynamic_cast<geo3dml::TruncatedRegularGrid*>(decoded.get());
		ASSERT_NE(decodedGrid, nullptr);
		EXPECT_DOUBLE_EQ(decodedGrid->GetPlaneGridOrigin().x, 100);
		EXPECT_DOUBLE_EQ(decodedGrid->GetPlaneGridAzimuth(), 30);
		double xSize = 0, ySize = 0;
		decodedGrid->GetPlaneGridCellSize(xSize, ySize);
		EXPECT_DOUBLE_EQ(xSize, 10);
		EXPECT_DOUBLE_EQ(ySize, 20);
		int xNumber = 0, yNumber = 0;
		decodedGrid->GetPlaneGridCellNumber(xNumber, yNumber);
		EXPECT_EQ(xNumber, 2);
		EXPECT_EQ(yNumber, 3);
		EXPECT_EQ(decodedGrid->GetVertexCount(), 8);
		EXPECT_EQ(decodedGrid->GetFaceCount(), 4);
		ASSERT_EQ(decodedGrid->GetCellCount(), 1);
		std::list<int> faces;
		int i = 0, j = 0, k = 0;
		decodedGrid->GetCellAt(0, faces, i, j, k);
		EXPECT_EQ(i, 1);
		EXPECT_EQ(j, 2);
		EXPECT_EQ(k, 3);
		ASSERT_EQ(faces.size(), 4u);
		EXPECT_EQ(faces.front(), 0);
		EXPECT_EQ(faces.back(), 3);
	}

	TEST_F(Geo3DMLWKBCodecTest, RectifiedGridHasNoWKBPayload) {
		std::unique_ptr<geo3dml::RectifiedGrid> grid(factory_.NewRectifiedGrid(geo3dml::Point3D(0, 0, 0), 1, 1, 1, 2, 2, 2));
		std::string blob;
		EXPECT_FALSE(codec_.Encode(grid.get(), blob));
		EXPECT_FALSE(g3dsqlite::Geo3DMLWKBCodec::IsWKBExtendedGeometry(grid.get()));
	}

	TEST_F(Geo3DMLWKBCodecTest, RejectsMalformedBlobs) {
		EXPECT_EQ(codec_.Decode(nullptr, 0, &factory_), nullptr);
		std::string shortBlob(4, '\0');
		EXPECT_EQ(codec_.Decode(shortBlob.data(), static_cast<int>(shortBlob.size()), &factory_), nullptr);
		std::string badType;
		badType.push_back(1);
		for (int i = 0; i < 4; ++i) {
			badType.push_back(static_cast<char>((9999u >> (8 * i)) & 0xFF));
		}
		EXPECT_EQ(codec_.Decode(badType.data(), static_cast<int>(badType.size()), &factory_), nullptr);
		EXPECT_EQ(codec_.Decode(badType.data(), static_cast<int>(badType.size()), nullptr), nullptr);
	}

	TEST(Base64Test, KnownVectorsAndRoundTrip) {
		EXPECT_EQ(g3dsqlite::Base64::Encode("foo", 3), "Zm9v");
		EXPECT_EQ(g3dsqlite::Base64::Encode("foob", 4), "Zm9vYg==");
		EXPECT_EQ(g3dsqlite::Base64::Encode("fooba", 5), "Zm9vYmE=");
		EXPECT_EQ(g3dsqlite::Base64::Encode("foobar", 6), "Zm9vYmFy");
		std::string decoded;
		ASSERT_TRUE(g3dsqlite::Base64::Decode("Zm9vYmFy", decoded));
		EXPECT_EQ(decoded, "foobar");
		ASSERT_TRUE(g3dsqlite::Base64::Decode("Zm9v\n Yg==", decoded));
		EXPECT_EQ(decoded, "foob");
		std::string binary(256, '\0');
		for (int i = 0; i < 256; ++i) {
			binary[i] = static_cast<char>(i);
		}
		std::string encoded = g3dsqlite::Base64::Encode(binary.data(), static_cast<int>(binary.size()));
		ASSERT_TRUE(g3dsqlite::Base64::Decode(encoded, decoded));
		EXPECT_EQ(decoded, binary);
		EXPECT_FALSE(g3dsqlite::Base64::Decode("Zm9vYg=", decoded));
		EXPECT_FALSE(g3dsqlite::Base64::Decode("Zm9vYg==x", decoded));
		EXPECT_FALSE(g3dsqlite::Base64::Decode("Zm9v!g==", decoded));
		EXPECT_FALSE(g3dsqlite::Base64::Decode("Z", decoded));
	}

	TEST(BlobCompressionTest, RoundTripAndSizeReduction) {
		std::string repetitive(100000, 'A');
		std::string compressed;
		ASSERT_TRUE(g3dsqlite::BlobCompression::Compress(repetitive.data(), static_cast<int>(repetitive.size()), compressed));
		EXPECT_LT(compressed.size(), repetitive.size() / 10);
		std::string decompressed;
		ASSERT_TRUE(g3dsqlite::BlobCompression::Decompress(compressed.data(), static_cast<int>(compressed.size()), decompressed));
		EXPECT_EQ(decompressed, repetitive);
		std::string empty;
		ASSERT_TRUE(g3dsqlite::BlobCompression::Compress(nullptr, 0, compressed));
		ASSERT_TRUE(g3dsqlite::BlobCompression::Decompress(compressed.data(), static_cast<int>(compressed.size()), empty));
		EXPECT_TRUE(empty.empty());
		std::string garbage = "not-zlib-data";
		EXPECT_FALSE(g3dsqlite::BlobCompression::Decompress(garbage.data(), static_cast<int>(garbage.size()), decompressed));
	}
}
