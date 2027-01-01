/**
 * @file TgaReaderTests.cpp
 * @brief Comprehensive TGA format tests for CKImageReader
 *
 * Tests cover:
 * - Uncompressed types (1, 2, 3): colormapped, truecolor, grayscale
 * - RLE compressed types (9, 10, 11)
 * - Various bit depths: 8, 15, 16, 24, 32
 * - Origin variations: top-left, top-right, bottom-left, bottom-right
 * - Colormap offset handling
 * - Save/load round-trips with optional RLE
 */

#include "XBuffer.h"
#include "XText.h"
#include "XTextStream.h"
#include "TestFramework.h"
#include "TgaReader.h"
#include <cstring>
#include <algorithm>

using namespace TestFramework;

//=============================================================================
// Test Helpers
//=============================================================================

struct TgaTestResult {
    int errorCode;
    uint32_t crc;
    int width;
    int height;
    int bytesPerLine;
    bool hasAlpha;

    TgaTestResult() : errorCode(-1), crc(0), width(0), height(0), bytesPerLine(0), hasAlpha(false) {}
};

static TgaTestResult readTgaFile(const XText& path) {
    TgaTestResult result;
    TgaReader reader;
    CKBitmapProperties* props = nullptr;

    result.errorCode = reader.ReadFile(const_cast<char*>(path.CStr()), &props);

    if (result.errorCode == 0 && props) {
        result.width = props->m_Format.Width;
        result.height = props->m_Format.Height;
        result.bytesPerLine = props->m_Format.BytesPerLine;
        result.hasAlpha = (props->m_Format.AlphaMask != 0);

        if (props->m_Format.Image && result.height > 0 && result.bytesPerLine > 0) {
            size_t imageSize = static_cast<size_t>(result.bytesPerLine) * result.height;
            result.crc = CRC32::compute(props->m_Format.Image, imageSize);
        }

        ImageReader::FreeBitmapData(props);
    }

    return result;
}

static TgaTestResult readTgaMemory(const void* data, int size) {
    TgaTestResult result;
    TgaReader reader;
    CKBitmapProperties* props = nullptr;

    result.errorCode = reader.ReadMemory(const_cast<void*>(data), size, &props);

    if (result.errorCode == 0 && props) {
        result.width = props->m_Format.Width;
        result.height = props->m_Format.Height;
        result.bytesPerLine = props->m_Format.BytesPerLine;
        result.hasAlpha = (props->m_Format.AlphaMask != 0);

        if (props->m_Format.Image && result.height > 0 && result.bytesPerLine > 0) {
            size_t imageSize = static_cast<size_t>(result.bytesPerLine) * result.height;
            result.crc = CRC32::compute(props->m_Format.Image, imageSize);
        }

        ImageReader::FreeBitmapData(props);
    }

    return result;
}

static XText getTgaTestImagePath(const XText& subdir, const XText& filename) {
    return joinPath(joinPath(joinPath(g_TestImagesDir, "tga"), subdir), filename);
}

static XText getTgaReferencePath(const XText& subdir, const XText& filename) {
    return joinPath(joinPath(joinPath(g_TestReferenceDir, "tga"), subdir), filename);
}

static bool findTgaExpectedCrc(const XText& subdir, const XText& inputName, uint32_t& outCrc) {
    // First, try CKImageReader-specific CRCs (preferred)
    XText key = "tga/" + subdir + "/" + inputName;
    if (getReferenceCrc(key, outCrc)) {
        return true;
    }

    // Fall back to external reference files
    XText refDir = joinPath(joinPath(g_TestReferenceDir, "tga"), subdir);
    XBuffer<XText> files = listDirectory(refDir);

    for (size_t i = 0; i < files.Size(); ++i) {
        ReferenceInfo info = parseReferenceFilename(files[i]);
        if (info.valid && info.inputName == inputName) {
            outCrc = info.expectedCrc;
            return true;
        }
    }
    return false;
}

//=============================================================================
// Testsuite - Basic Format Tests
//=============================================================================

TEST(TgaReader, Uncompressed_BlackWhite_8bit) {
    XText path = getTgaTestImagePath("testsuite", "ubw8.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    TgaTestResult result = readTgaFile(path);
    ASSERT_EQ(0, result.errorCode);
    ASSERT_TRUE(result.width > 0);
    ASSERT_TRUE(result.height > 0);

    uint32_t expectedCrc;
    if (findTgaExpectedCrc("testsuite", "ubw8.tga", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(TgaReader, Compressed_BlackWhite_8bit) {
    XText path = getTgaTestImagePath("testsuite", "cbw8.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    TgaTestResult result = readTgaFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findTgaExpectedCrc("testsuite", "cbw8.tga", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(TgaReader, Uncompressed_ColorMap_8bit) {
    XText path = getTgaTestImagePath("testsuite", "ucm8.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    TgaTestResult result = readTgaFile(path);
    ASSERT_EQ(0, result.errorCode);
    // ucm8 may not have a reference, just verify load
}

TEST(TgaReader, Compressed_ColorMap_8bit) {
    XText path = getTgaTestImagePath("testsuite", "ccm8.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    TgaTestResult result = readTgaFile(path);
    ASSERT_EQ(0, result.errorCode);
}

TEST(TgaReader, Uncompressed_TrueColor_16bit) {
    XText path = getTgaTestImagePath("testsuite", "utc16.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    TgaTestResult result = readTgaFile(path);
    ASSERT_EQ(0, result.errorCode);
}

TEST(TgaReader, Uncompressed_TrueColor_24bit) {
    XText path = getTgaTestImagePath("testsuite", "utc24.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    TgaTestResult result = readTgaFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findTgaExpectedCrc("testsuite", "utc24.tga", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(TgaReader, Compressed_TrueColor_24bit) {
    XText path = getTgaTestImagePath("testsuite", "ctc24.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    TgaTestResult result = readTgaFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findTgaExpectedCrc("testsuite", "ctc24.tga", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(TgaReader, Uncompressed_TrueColor_32bit) {
    XText path = getTgaTestImagePath("testsuite", "utc32.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    TgaTestResult result = readTgaFile(path);
    ASSERT_EQ(0, result.errorCode);
    ASSERT_TRUE(result.hasAlpha);

    uint32_t expectedCrc;
    if (findTgaExpectedCrc("testsuite", "utc32.tga", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

//=============================================================================
// Origin Tests
//=============================================================================

TEST(TgaReader, Origin_BottomLeft) {
    XText path = getTgaTestImagePath("testsuite", "bottom_left.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    TgaTestResult result = readTgaFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findTgaExpectedCrc("testsuite", "bottom_left.tga", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(TgaReader, Origin_BottomRight) {
    XText path = getTgaTestImagePath("testsuite", "bottom_right.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    TgaTestResult result = readTgaFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findTgaExpectedCrc("testsuite", "bottom_right.tga", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(TgaReader, Origin_TopLeft) {
    XText path = getTgaTestImagePath("testsuite", "top_left.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    TgaTestResult result = readTgaFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findTgaExpectedCrc("testsuite", "top_left.tga", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(TgaReader, Origin_TopRight) {
    XText path = getTgaTestImagePath("testsuite", "top_right.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    TgaTestResult result = readTgaFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findTgaExpectedCrc("testsuite", "top_right.tga", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

//=============================================================================
// 16-bit Attribute Tests
//=============================================================================

TEST(TgaReader, B5_WithAttrib) {
    XText path = getTgaTestImagePath("testsuite", "b5-attrib.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    TgaTestResult result = readTgaFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findTgaExpectedCrc("testsuite", "b5-attrib.tga", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(TgaReader, B5_NoAttrib) {
    XText path = getTgaTestImagePath("testsuite", "b5-noattrib.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    TgaTestResult result = readTgaFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findTgaExpectedCrc("testsuite", "b5-noattrib.tga", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(TgaReader, B5_ColorMap) {
    XText path = getTgaTestImagePath("testsuite", "b5-cmap.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    TgaTestResult result = readTgaFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findTgaExpectedCrc("testsuite", "b5-cmap.tga", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(TgaReader, B5_UnusedColorMap) {
    XText path = getTgaTestImagePath("testsuite", "b5-unused-cmap.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    TgaTestResult result = readTgaFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findTgaExpectedCrc("testsuite", "b5-unused-cmap.tga", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

//=============================================================================
// Colormap Offset Test
//=============================================================================

TEST(TgaReader, ColorMap_Offset) {
    XText path = getTgaTestImagePath("testsuite", "cmap_offset.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    TgaTestResult result = readTgaFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findTgaExpectedCrc("testsuite", "cmap_offset.tga", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

//=============================================================================
// Encoding Tests
//=============================================================================

TEST(TgaReader, Encoding_BlackWhite) {
    XText path = getTgaTestImagePath("encoding", "black_white.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    TgaTestResult result = readTgaFile(path);
    ASSERT_EQ(0, result.errorCode);
}

//=============================================================================
// Memory Read Tests
//=============================================================================

TEST(TgaReader, ReadMemory_TrueColor24) {
    XText path = getTgaTestImagePath("testsuite", "utc24.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    XBuffer<uint8_t> data = readBinaryFile(path);
    ASSERT_TRUE(!data.IsEmpty());

    TgaTestResult result = readTgaMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findTgaExpectedCrc("testsuite", "utc24.tga", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(TgaReader, ReadMemory_TrueColor32) {
    XText path = getTgaTestImagePath("testsuite", "utc32.tga");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    XBuffer<uint8_t> data = readBinaryFile(path);
    ASSERT_TRUE(!data.IsEmpty());

    TgaTestResult result = readTgaMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_TRUE(result.hasAlpha);
}

//=============================================================================
// Save/Load Round-trip Tests
//=============================================================================

TEST(TgaReader, SaveLoad_24bit_NoRLE) {
    XText inputPath = getTgaTestImagePath("testsuite", "utc24.tga");
    if (!fileExists(inputPath)) FAIL_TEST("Test image not found");

    // Read original
    TgaReader reader1;
    CKBitmapProperties* props1 = nullptr;
    int err = reader1.ReadFile(const_cast<char*>(inputPath.CStr()), &props1);
    ASSERT_EQ(0, err);
    ASSERT_TRUE(props1 != nullptr);

    size_t imageSize = static_cast<size_t>(props1->m_Format.BytesPerLine) * props1->m_Format.Height;
    uint32_t originalCrc = CRC32::compute(props1->m_Format.Image, imageSize);

    // Configure for 24-bit, no RLE
    TgaBitmapProperties* tgaProps = static_cast<TgaBitmapProperties*>(props1);
    tgaProps->m_BitDepth = 24;
    tgaProps->m_UseRLE = 0;

    XText outputPath = joinPath(g_TestOutputDir, "roundtrip_tga24.tga");
    TgaReader reader2;
    err = reader2.SaveFile(const_cast<char*>(outputPath.CStr()), props1);
    ASSERT_TRUE(err > 0);  // SaveFile returns file size on success

    ImageReader::FreeBitmapData(props1);

    // Read back
    TgaReader reader3;
    CKBitmapProperties* props3 = nullptr;
    err = reader3.ReadFile(const_cast<char*>(outputPath.CStr()), &props3);
    ASSERT_EQ(0, err);
    ASSERT_TRUE(props3 != nullptr);

    size_t imageSize3 = static_cast<size_t>(props3->m_Format.BytesPerLine) * props3->m_Format.Height;
    uint32_t roundtripCrc = CRC32::compute(props3->m_Format.Image, imageSize3);

    ASSERT_EQ(originalCrc, roundtripCrc);

    ImageReader::FreeBitmapData(props3);
}

TEST(TgaReader, SaveLoad_24bit_RLE) {
    XText inputPath = getTgaTestImagePath("testsuite", "utc24.tga");
    if (!fileExists(inputPath)) FAIL_TEST("Test image not found");

    TgaReader reader1;
    CKBitmapProperties* props1 = nullptr;
    int err = reader1.ReadFile(const_cast<char*>(inputPath.CStr()), &props1);
    ASSERT_EQ(0, err);
    ASSERT_TRUE(props1 != nullptr);

    size_t imageSize = static_cast<size_t>(props1->m_Format.BytesPerLine) * props1->m_Format.Height;
    uint32_t originalCrc = CRC32::compute(props1->m_Format.Image, imageSize);

    // Configure for 24-bit with RLE
    TgaBitmapProperties* tgaProps = static_cast<TgaBitmapProperties*>(props1);
    tgaProps->m_BitDepth = 24;
    tgaProps->m_UseRLE = 1;

    XText outputPath = joinPath(g_TestOutputDir, "roundtrip_tga24_rle.tga");
    TgaReader reader2;
    err = reader2.SaveFile(const_cast<char*>(outputPath.CStr()), props1);
    ASSERT_TRUE(err > 0);  // SaveFile returns file size on success

    ImageReader::FreeBitmapData(props1);

    // Read back
    TgaReader reader3;
    CKBitmapProperties* props3 = nullptr;
    err = reader3.ReadFile(const_cast<char*>(outputPath.CStr()), &props3);
    ASSERT_EQ(0, err);
    ASSERT_TRUE(props3 != nullptr);

    size_t imageSize3 = static_cast<size_t>(props3->m_Format.BytesPerLine) * props3->m_Format.Height;
    uint32_t roundtripCrc = CRC32::compute(props3->m_Format.Image, imageSize3);

    ASSERT_EQ(originalCrc, roundtripCrc);

    ImageReader::FreeBitmapData(props3);
}

TEST(TgaReader, SaveLoad_32bit_NoRLE) {
    XText inputPath = getTgaTestImagePath("testsuite", "utc32.tga");
    if (!fileExists(inputPath)) FAIL_TEST("Test image not found");

    TgaReader reader1;
    CKBitmapProperties* props1 = nullptr;
    int err = reader1.ReadFile(const_cast<char*>(inputPath.CStr()), &props1);
    ASSERT_EQ(0, err);
    ASSERT_TRUE(props1 != nullptr);

    size_t imageSize = static_cast<size_t>(props1->m_Format.BytesPerLine) * props1->m_Format.Height;
    uint32_t originalCrc = CRC32::compute(props1->m_Format.Image, imageSize);

    // Configure for 32-bit, no RLE
    TgaBitmapProperties* tgaProps = static_cast<TgaBitmapProperties*>(props1);
    tgaProps->m_BitDepth = 32;
    tgaProps->m_UseRLE = 0;

    XText outputPath = joinPath(g_TestOutputDir, "roundtrip_tga32.tga");
    TgaReader reader2;
    err = reader2.SaveFile(const_cast<char*>(outputPath.CStr()), props1);
    ASSERT_TRUE(err > 0);  // SaveFile returns file size on success

    ImageReader::FreeBitmapData(props1);

    // Read back
    TgaReader reader3;
    CKBitmapProperties* props3 = nullptr;
    err = reader3.ReadFile(const_cast<char*>(outputPath.CStr()), &props3);
    ASSERT_EQ(0, err);
    ASSERT_TRUE(props3 != nullptr);

    size_t imageSize3 = static_cast<size_t>(props3->m_Format.BytesPerLine) * props3->m_Format.Height;
    uint32_t roundtripCrc = CRC32::compute(props3->m_Format.Image, imageSize3);

    ASSERT_EQ(originalCrc, roundtripCrc);

    ImageReader::FreeBitmapData(props3);
}

TEST(TgaReader, SaveLoad_32bit_RLE) {
    XText inputPath = getTgaTestImagePath("testsuite", "utc32.tga");
    if (!fileExists(inputPath)) FAIL_TEST("Test image not found");

    TgaReader reader1;
    CKBitmapProperties* props1 = nullptr;
    int err = reader1.ReadFile(const_cast<char*>(inputPath.CStr()), &props1);
    ASSERT_EQ(0, err);
    ASSERT_TRUE(props1 != nullptr);

    size_t imageSize = static_cast<size_t>(props1->m_Format.BytesPerLine) * props1->m_Format.Height;
    uint32_t originalCrc = CRC32::compute(props1->m_Format.Image, imageSize);

    // Configure for 32-bit with RLE
    TgaBitmapProperties* tgaProps = static_cast<TgaBitmapProperties*>(props1);
    tgaProps->m_BitDepth = 32;
    tgaProps->m_UseRLE = 1;

    XText outputPath = joinPath(g_TestOutputDir, "roundtrip_tga32_rle.tga");
    TgaReader reader2;
    err = reader2.SaveFile(const_cast<char*>(outputPath.CStr()), props1);
    ASSERT_TRUE(err > 0);  // SaveFile returns file size on success

    ImageReader::FreeBitmapData(props1);

    // Read back
    TgaReader reader3;
    CKBitmapProperties* props3 = nullptr;
    err = reader3.ReadFile(const_cast<char*>(outputPath.CStr()), &props3);
    ASSERT_EQ(0, err);
    ASSERT_TRUE(props3 != nullptr);

    size_t imageSize3 = static_cast<size_t>(props3->m_Format.BytesPerLine) * props3->m_Format.Height;
    uint32_t roundtripCrc = CRC32::compute(props3->m_Format.Image, imageSize3);

    ASSERT_EQ(originalCrc, roundtripCrc);

    ImageReader::FreeBitmapData(props3);
}

TEST(TgaReader, SaveLoad_16bit_Writes16BitTga) {
    XText inputPath = getTgaTestImagePath("testsuite", "utc24.tga");
    if (!fileExists(inputPath)) FAIL_TEST("Test image not found");

    TgaReader reader1;
    CKBitmapProperties* props1 = nullptr;
    int err = reader1.ReadFile(const_cast<char*>(inputPath.CStr()), &props1);
    ASSERT_EQ(0, err);
    ASSERT_TRUE(props1 != nullptr);
    int origWidth = props1->m_Format.Width;
    int origHeight = props1->m_Format.Height;

    TgaBitmapProperties* tgaProps = static_cast<TgaBitmapProperties*>(props1);
    tgaProps->m_BitDepth = 16;
    tgaProps->m_UseRLE = 0;

    XText outputPath = joinPath(g_TestOutputDir, "roundtrip_tga16.tga");
    TgaReader reader2;
    err = reader2.SaveFile(const_cast<char*>(outputPath.CStr()), props1);
    ASSERT_TRUE(err > 0);

    ImageReader::FreeBitmapData(props1);

    XBuffer<uint8_t> data = readBinaryFile(outputPath);
    ASSERT_TRUE(data.Size() >= 18);
    ASSERT_EQ(2, static_cast<int>(data[2]));
    ASSERT_EQ(16, static_cast<int>(data[16]));

    TgaTestResult result = readTgaFile(outputPath);
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(origWidth, result.width);
    ASSERT_EQ(origHeight, result.height);
}

TEST(TgaReader, SaveLoad_Greyscale_WritesGreyscaleTga) {
    XText inputPath = getTgaTestImagePath("testsuite", "utc24.tga");
    if (!fileExists(inputPath)) FAIL_TEST("Test image not found");

    TgaReader reader1;
    CKBitmapProperties* props1 = nullptr;
    int err = reader1.ReadFile(const_cast<char*>(inputPath.CStr()), &props1);
    ASSERT_EQ(0, err);
    ASSERT_TRUE(props1 != nullptr);
    int origWidth = props1->m_Format.Width;
    int origHeight = props1->m_Format.Height;

    TgaBitmapProperties* tgaProps = static_cast<TgaBitmapProperties*>(props1);
    tgaProps->m_BitDepth = 64;
    tgaProps->m_UseRLE = 0;

    XText outputPath = joinPath(g_TestOutputDir, "roundtrip_tga_greyscale.tga");
    TgaReader reader2;
    err = reader2.SaveFile(const_cast<char*>(outputPath.CStr()), props1);
    ASSERT_TRUE(err > 0);

    ImageReader::FreeBitmapData(props1);

    XBuffer<uint8_t> data = readBinaryFile(outputPath);
    ASSERT_TRUE(data.Size() >= 18);
    ASSERT_EQ(3, static_cast<int>(data[2]));
    ASSERT_EQ(8, static_cast<int>(data[16]));

    TgaTestResult result = readTgaFile(outputPath);
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(origWidth, result.width);
    ASSERT_EQ(origHeight, result.height);
}

TEST(TgaReader, SaveLoad_16bit_RLE_Writes16BitTga) {
    XText inputPath = getTgaTestImagePath("testsuite", "utc24.tga");
    if (!fileExists(inputPath)) FAIL_TEST("Test image not found");

    TgaReader reader1;
    CKBitmapProperties* props1 = nullptr;
    int err = reader1.ReadFile(const_cast<char*>(inputPath.CStr()), &props1);
    ASSERT_EQ(0, err);
    ASSERT_TRUE(props1 != nullptr);

    TgaBitmapProperties* tgaProps = static_cast<TgaBitmapProperties*>(props1);
    tgaProps->m_BitDepth = 16;
    tgaProps->m_UseRLE = 1;

    XText outputPath = joinPath(g_TestOutputDir, "roundtrip_tga16_rle.tga");
    TgaReader reader2;
    err = reader2.SaveFile(const_cast<char*>(outputPath.CStr()), props1);
    ASSERT_TRUE(err > 0);

    ImageReader::FreeBitmapData(props1);

    XBuffer<uint8_t> data = readBinaryFile(outputPath);
    ASSERT_TRUE(data.Size() >= 18);
    ASSERT_EQ(10, static_cast<int>(data[2]));
    ASSERT_EQ(16, static_cast<int>(data[16]));

    TgaTestResult result = readTgaFile(outputPath);
    ASSERT_EQ(0, result.errorCode);
}

TEST(TgaReader, SaveLoad_Greyscale_RLE_WritesGreyscaleTga) {
    XText inputPath = getTgaTestImagePath("testsuite", "utc24.tga");
    if (!fileExists(inputPath)) FAIL_TEST("Test image not found");

    TgaReader reader1;
    CKBitmapProperties* props1 = nullptr;
    int err = reader1.ReadFile(const_cast<char*>(inputPath.CStr()), &props1);
    ASSERT_EQ(0, err);
    ASSERT_TRUE(props1 != nullptr);

    TgaBitmapProperties* tgaProps = static_cast<TgaBitmapProperties*>(props1);
    tgaProps->m_BitDepth = 64;
    tgaProps->m_UseRLE = 1;

    XText outputPath = joinPath(g_TestOutputDir, "roundtrip_tga_greyscale_rle.tga");
    TgaReader reader2;
    err = reader2.SaveFile(const_cast<char*>(outputPath.CStr()), props1);
    ASSERT_TRUE(err > 0);

    ImageReader::FreeBitmapData(props1);

    XBuffer<uint8_t> data = readBinaryFile(outputPath);
    ASSERT_TRUE(data.Size() >= 18);
    ASSERT_EQ(11, static_cast<int>(data[2]));
    ASSERT_EQ(8, static_cast<int>(data[16]));

    TgaTestResult result = readTgaFile(outputPath);
    ASSERT_EQ(0, result.errorCode);
}

//=============================================================================
// API Tests
//=============================================================================

TEST(TgaReader, GetReaderInfo) {
    TgaReader reader;
    CKPluginInfo* info = reader.GetReaderInfo();
    ASSERT_TRUE(info != nullptr);
    ASSERT_GUID_EQ(TGAREADER_GUID, info->m_GUID);
}

TEST(TgaReader, GetOptionsCount) {
    TgaReader reader;
    int count = reader.GetOptionsCount();
    ASSERT_EQ(2, count); // Bit depth + RLE
}

TEST(TgaReader, GetOptionDescription_BitDepth) {
    TgaReader reader;
    CKSTRING desc = reader.GetOptionDescription(0);
    ASSERT_TRUE(desc != nullptr);
    ASSERT_TRUE(strstr(desc, "Bit Depth") != nullptr);
}

TEST(TgaReader, GetOptionDescription_RLE) {
    TgaReader reader;
    CKSTRING desc = reader.GetOptionDescription(1);
    ASSERT_TRUE(desc != nullptr);
    ASSERT_TRUE(strstr(desc, "Run Length") != nullptr || strstr(desc, "RLE") != nullptr);
}

TEST(TgaReader, GetFlags) {
    TgaReader reader;
    CK_DATAREADER_FLAGS flags = reader.GetFlags();
    ASSERT_EQ(15, flags);
}

TEST(TgaReader, ProvidesDefaultSaveProperties) {
    TgaReader reader;
    CKBitmapProperties* properties = nullptr;
    reader.GetBitmapDefaultProperties(&properties);
    ASSERT_TRUE(properties != nullptr);
    ASSERT_EQ(sizeof(TgaBitmapProperties), properties->m_Size);
    TgaBitmapProperties* tgaProperties = static_cast<TgaBitmapProperties*>(properties);
    ASSERT_EQ(24, tgaProperties->m_BitDepth);
    ASSERT_EQ(0, tgaProperties->m_UseRLE);
}

TEST(TgaReader, SaveUsesDataAndDefaultsSurviveReads) {
    // CK2 save paths fill m_Format from GetImageDesc (Image = NULL) and pass
    // the surface through m_Data.
    CKBYTE pixels[2 * 2 * 4];
    for (int i = 0; i < 4; ++i) {
        pixels[i * 4 + 0] = static_cast<CKBYTE>(0x40 * i);
        pixels[i * 4 + 1] = 0x11;
        pixels[i * 4 + 2] = 0x22;
        pixels[i * 4 + 3] = 0xFF;
    }

    TgaReader writer;
    CKBitmapProperties* props = nullptr;
    writer.GetBitmapDefaultProperties(&props);
    ASSERT_TRUE(props != nullptr);
    ImageReader::FillFormatBGRA32(props->m_Format, 2, 2, 2 * 4, nullptr);
    props->m_Data = pixels;

    void* memory = nullptr;
    const int size = writer.SaveMemory(&memory, props);
    props->m_Data = nullptr;
    ASSERT_TRUE(size > 18);
    ASSERT_TRUE(memory != nullptr);

    TgaReader reader;
    TgaBitmapProperties wanted;
    wanted.m_BitDepth = 16;
    wanted.m_UseRLE = 1;
    reader.SetBitmapDefaultProperties(&wanted);

    CKBitmapProperties* read = nullptr;
    ASSERT_EQ(0, reader.ReadMemory(memory, size, &read));
    ASSERT_TRUE(read != nullptr);
    ASSERT_EQ(0, std::memcmp(read->m_Format.Image, pixels, sizeof(pixels)));

    CKBitmapProperties* defaults = nullptr;
    reader.GetBitmapDefaultProperties(&defaults);
    ASSERT_TRUE(defaults != read);
    ASSERT_TRUE(defaults->m_Data == nullptr);
    TgaBitmapProperties* tgaDefaults = static_cast<TgaBitmapProperties*>(defaults);
    ASSERT_EQ(16, tgaDefaults->m_BitDepth);
    ASSERT_EQ(1, tgaDefaults->m_UseRLE);

    ImageReader::FreeBitmapData(read);
    writer.ReleaseMemory(memory);
}

TEST(TgaReader, IsAlphaSaved_24bit) {
    TgaReader reader;
    TgaBitmapProperties props;
    props.m_BitDepth = 24;
    ASSERT_FALSE(reader.IsAlphaSaved(&props));
}

TEST(TgaReader, IsAlphaSaved_32bit) {
    TgaReader reader;
    TgaBitmapProperties props;
    props.m_BitDepth = 32;
    ASSERT_TRUE(reader.IsAlphaSaved(&props));
}

//=============================================================================
// Additional Generated TGA Tests
//=============================================================================

static XBuffer<uint8_t> generateTgaUncompressed24(int width, int height, uint8_t origin = 0x20) {
    XBuffer<uint8_t> data;
    
    // TGA header - 18 bytes
    data.PushBack(0);       // ID length
    data.PushBack(0);       // Colormap type (none)
    data.PushBack(2);       // Image type (uncompressed true-color)
    // Colormap spec - 5 bytes
    data.PushBack(0); data.PushBack(0);  // First entry index
    data.PushBack(0); data.PushBack(0);  // Colormap length
    data.PushBack(0);       // Colormap entry size
    // Image spec - 10 bytes
    data.PushBack(0); data.PushBack(0);  // X origin
    data.PushBack(0); data.PushBack(0);  // Y origin
    data.PushBack(static_cast<uint8_t>(width & 0xFF));
    data.PushBack(static_cast<uint8_t>((width >> 8) & 0xFF));
    data.PushBack(static_cast<uint8_t>(height & 0xFF));
    data.PushBack(static_cast<uint8_t>((height >> 8) & 0xFF));
    data.PushBack(24);      // Pixel depth
    data.PushBack(origin);  // Image descriptor (origin)
    
    // Pixel data
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            data.PushBack(static_cast<uint8_t>((x + y) % 256)); // B
            data.PushBack(static_cast<uint8_t>((x * 2) % 256)); // G
            data.PushBack(static_cast<uint8_t>((y * 2) % 256)); // R
        }
    }
    
    return data;
}

static XBuffer<uint8_t> generateTgaUncompressed32(int width, int height, uint8_t origin = 0x28) {
    XBuffer<uint8_t> data;
    
    data.PushBack(0);       // ID length
    data.PushBack(0);       // Colormap type
    data.PushBack(2);       // Image type
    data.PushBack(0); data.PushBack(0);
    data.PushBack(0); data.PushBack(0);
    data.PushBack(0);
    data.PushBack(0); data.PushBack(0);
    data.PushBack(0); data.PushBack(0);
    data.PushBack(static_cast<uint8_t>(width & 0xFF));
    data.PushBack(static_cast<uint8_t>((width >> 8) & 0xFF));
    data.PushBack(static_cast<uint8_t>(height & 0xFF));
    data.PushBack(static_cast<uint8_t>((height >> 8) & 0xFF));
    data.PushBack(32);      // Pixel depth
    data.PushBack(origin);  // Image descriptor
    
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            data.PushBack(static_cast<uint8_t>((x + y) % 256));
            data.PushBack(static_cast<uint8_t>((x * 2) % 256));
            data.PushBack(static_cast<uint8_t>((y * 2) % 256));
            data.PushBack(static_cast<uint8_t>(255 - (x * y) % 256)); // A
        }
    }
    
    return data;
}

static XBuffer<uint8_t> generateTgaGrayscale(int width, int height) {
    XBuffer<uint8_t> data;
    
    data.PushBack(0);       // ID length
    data.PushBack(0);       // Colormap type
    data.PushBack(3);       // Image type (uncompressed grayscale)
    data.PushBack(0); data.PushBack(0);
    data.PushBack(0); data.PushBack(0);
    data.PushBack(0);
    data.PushBack(0); data.PushBack(0);
    data.PushBack(0); data.PushBack(0);
    data.PushBack(static_cast<uint8_t>(width & 0xFF));
    data.PushBack(static_cast<uint8_t>((width >> 8) & 0xFF));
    data.PushBack(static_cast<uint8_t>(height & 0xFF));
    data.PushBack(static_cast<uint8_t>((height >> 8) & 0xFF));
    data.PushBack(8);       // Pixel depth
    data.PushBack(0x20);    // Top-left origin
    
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            data.PushBack(static_cast<uint8_t>((x + y * 3) % 256));
        }
    }
    
    return data;
}

static XBuffer<uint8_t> generateTgaColormapped(int width, int height) {
    XBuffer<uint8_t> data;
    
    data.PushBack(0);       // ID length
    data.PushBack(1);       // Colormap type (has colormap)
    data.PushBack(1);       // Image type (uncompressed colormapped)
    // Colormap spec
    data.PushBack(0); data.PushBack(0);  // First entry index
    data.PushBack(0); data.PushBack(1);  // Colormap length = 256
    data.PushBack(24);      // Colormap entry size
    // Image spec
    data.PushBack(0); data.PushBack(0);
    data.PushBack(0); data.PushBack(0);
    data.PushBack(static_cast<uint8_t>(width & 0xFF));
    data.PushBack(static_cast<uint8_t>((width >> 8) & 0xFF));
    data.PushBack(static_cast<uint8_t>(height & 0xFF));
    data.PushBack(static_cast<uint8_t>((height >> 8) & 0xFF));
    data.PushBack(8);       // Pixel depth (index)
    data.PushBack(0x20);    // Top-left origin
    
    // Colormap (256 entries, 24-bit)
    for (int i = 0; i < 256; ++i) {
        data.PushBack(static_cast<uint8_t>(i));       // B
        data.PushBack(static_cast<uint8_t>(i / 2));   // G
        data.PushBack(static_cast<uint8_t>(255 - i)); // R
    }
    
    // Pixel indices
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            data.PushBack(static_cast<uint8_t>((x + y * 2) % 256));
        }
    }
    
    return data;
}

static XBuffer<uint8_t> generateTgaRLE24(int width, int height) {
    XBuffer<uint8_t> data;
    
    data.PushBack(0);       // ID length
    data.PushBack(0);       // Colormap type
    data.PushBack(10);      // Image type (RLE true-color)
    data.PushBack(0); data.PushBack(0);
    data.PushBack(0); data.PushBack(0);
    data.PushBack(0);
    data.PushBack(0); data.PushBack(0);
    data.PushBack(0); data.PushBack(0);
    data.PushBack(static_cast<uint8_t>(width & 0xFF));
    data.PushBack(static_cast<uint8_t>((width >> 8) & 0xFF));
    data.PushBack(static_cast<uint8_t>(height & 0xFF));
    data.PushBack(static_cast<uint8_t>((height >> 8) & 0xFF));
    data.PushBack(24);      // Pixel depth
    data.PushBack(0x20);    // Top-left origin
    
    // Encode each row with RLE
    for (int y = 0; y < height; ++y) {
        int x = 0;
        while (x < width) {
            // Alternate between runs and literals
            if ((y + x) % 2 == 0 && x + 4 <= width) {
                // Run packet
                int runLen = (std::min)(4, width - x);
                data.PushBack(static_cast<uint8_t>(0x80 | (runLen - 1)));
                data.PushBack(static_cast<uint8_t>((x + y) % 256));
                data.PushBack(static_cast<uint8_t>((x * 2) % 256));
                data.PushBack(static_cast<uint8_t>((y * 2) % 256));
                x += runLen;
            } else {
                // Literal packet
                int litLen = (std::min)(3, width - x);
                data.PushBack(static_cast<uint8_t>(litLen - 1));
                for (int i = 0; i < litLen; ++i) {
                    data.PushBack(static_cast<uint8_t>((x + i + y) % 256));
                    data.PushBack(static_cast<uint8_t>(((x + i) * 2) % 256));
                    data.PushBack(static_cast<uint8_t>((y * 2) % 256));
                }
                x += litLen;
            }
        }
    }
    
    return data;
}

static XBuffer<uint8_t> generateTga16bit(int width, int height) {
    XBuffer<uint8_t> data;
    
    data.PushBack(0);       // ID length
    data.PushBack(0);       // Colormap type
    data.PushBack(2);       // Image type (uncompressed true-color)
    data.PushBack(0); data.PushBack(0);
    data.PushBack(0); data.PushBack(0);
    data.PushBack(0);
    data.PushBack(0); data.PushBack(0);
    data.PushBack(0); data.PushBack(0);
    data.PushBack(static_cast<uint8_t>(width & 0xFF));
    data.PushBack(static_cast<uint8_t>((width >> 8) & 0xFF));
    data.PushBack(static_cast<uint8_t>(height & 0xFF));
    data.PushBack(static_cast<uint8_t>((height >> 8) & 0xFF));
    data.PushBack(16);      // Pixel depth (15/16-bit)
    data.PushBack(0x20);    // Top-left origin
    
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            // 16-bit: ARRRRRGG GGGBBBBB (1-5-5-5)
            uint8_t r = (x * 2) % 32;
            uint8_t g = (y * 2) % 32;
            uint8_t b = ((x + y) * 2) % 32;
            uint16_t pixel = (1 << 15) | (r << 10) | (g << 5) | b;
            data.PushBack(static_cast<uint8_t>(pixel & 0xFF));
            data.PushBack(static_cast<uint8_t>((pixel >> 8) & 0xFF));
        }
    }
    
    return data;
}

TEST(TgaReader, Generated_1x1_24bit) {
    XBuffer<uint8_t> tga = generateTgaUncompressed24(1, 1);
    TgaTestResult result = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(1, result.width);
    ASSERT_EQ(1, result.height);
}

TEST(TgaReader, BGRA32_InterleavedRowsAndOrigins) {
    // Five rows in two-way interleaved order, with varying alpha.
    const int rows[] = {0, 3, 1, 4, 2};
    TgaReader reader;
    for (int origin = 0; origin < 4; ++origin) {
        XBuffer<uint8_t> tga = generateTgaUncompressed32(3, 5, static_cast<uint8_t>(0x48 | (origin << 4)));
        tga.PushBack(0xAB); // Trailing data is not part of the pixel array.
        CKBitmapProperties* props = nullptr;
        ASSERT_EQ(0, reader.ReadMemory(tga.Data(), static_cast<int>(tga.Size()), &props));
        ASSERT_TRUE(props && props->m_Data);
        const CKBYTE* pixel = static_cast<const CKBYTE*>(props->m_Data);
        for (int y = 0; y < 5; ++y) {
            int fileY = rows[(origin & 2) ? y : 4 - y];
            for (int x = 0; x < 3; ++x, pixel += 4) {
                int fileX = (origin & 1) ? 2 - x : x;
                const CKBYTE* expected = tga.Data() + 18 + (fileY * 3 + fileX) * 4;
                ASSERT_EQ(0, memcmp(expected, pixel, 4));
            }
        }
    }
}

TEST(TgaReader, Generated_1x1_32bit) {
    XBuffer<uint8_t> tga = generateTgaUncompressed32(1, 1);
    TgaTestResult result = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(1, result.width);
    ASSERT_EQ(1, result.height);
}

TEST(TgaReader, Generated_1x1_Grayscale) {
    XBuffer<uint8_t> tga = generateTgaGrayscale(1, 1);
    TgaTestResult result = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(1, result.width);
    ASSERT_EQ(1, result.height);
}

TEST(TgaReader, Generated_2x2_24bit) {
    XBuffer<uint8_t> tga = generateTgaUncompressed24(2, 2);
    TgaTestResult result = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(2, result.width);
    ASSERT_EQ(2, result.height);
}

TEST(TgaReader, Generated_16x16_24bit) {
    XBuffer<uint8_t> tga = generateTgaUncompressed24(16, 16);
    TgaTestResult result = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(16, result.width);
    ASSERT_EQ(16, result.height);
}

TEST(TgaReader, Generated_100x100_32bit) {
    XBuffer<uint8_t> tga = generateTgaUncompressed32(100, 100);
    TgaTestResult result = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(100, result.width);
    ASSERT_EQ(100, result.height);
}

TEST(TgaReader, Generated_256x256_Grayscale) {
    XBuffer<uint8_t> tga = generateTgaGrayscale(256, 256);
    TgaTestResult result = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(256, result.width);
    ASSERT_EQ(256, result.height);
}

TEST(TgaReader, Generated_64x64_Colormapped) {
    XBuffer<uint8_t> tga = generateTgaColormapped(64, 64);
    TgaTestResult result = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(64, result.width);
    ASSERT_EQ(64, result.height);
}

TEST(TgaReader, Generated_32x32_RLE24) {
    XBuffer<uint8_t> tga = generateTgaRLE24(32, 32);
    TgaTestResult result = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(32, result.width);
    ASSERT_EQ(32, result.height);
}

TEST(TgaReader, Generated_64x64_16bit) {
    XBuffer<uint8_t> tga = generateTga16bit(64, 64);
    TgaTestResult result = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(64, result.width);
    ASSERT_EQ(64, result.height);
}

TEST(TgaReader, Generated_BottomLeft_Origin) {
    XBuffer<uint8_t> tga = generateTgaUncompressed24(32, 32, 0x00); // Bottom-left
    TgaTestResult result = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(32, result.width);
    ASSERT_EQ(32, result.height);
}

TEST(TgaReader, Generated_BottomRight_Origin) {
    XBuffer<uint8_t> tga = generateTgaUncompressed24(32, 32, 0x10); // Bottom-right
    TgaTestResult result = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(32, result.width);
    ASSERT_EQ(32, result.height);
}

TEST(TgaReader, Generated_TopRight_Origin) {
    XBuffer<uint8_t> tga = generateTgaUncompressed24(32, 32, 0x30); // Top-right
    TgaTestResult result = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(32, result.width);
    ASSERT_EQ(32, result.height);
}

TEST(TgaReader, Generated_WideImage_512x8) {
    XBuffer<uint8_t> tga = generateTgaUncompressed24(512, 8);
    TgaTestResult result = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(512, result.width);
    ASSERT_EQ(8, result.height);
}

TEST(TgaReader, Generated_TallImage_8x512) {
    XBuffer<uint8_t> tga = generateTgaUncompressed24(8, 512);
    TgaTestResult result = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(8, result.width);
    ASSERT_EQ(512, result.height);
}

TEST(TgaReader, Generated_NonPow2_37x53) {
    XBuffer<uint8_t> tga = generateTgaUncompressed24(37, 53);
    TgaTestResult result = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(37, result.width);
    ASSERT_EQ(53, result.height);
}

TEST(TgaReader, Generated_PrimeSize_127x131) {
    XBuffer<uint8_t> tga = generateTgaUncompressed24(127, 131);
    TgaTestResult result = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(127, result.width);
    ASSERT_EQ(131, result.height);
}

//=============================================================================
// Additional Negative Tests
//=============================================================================

TEST(TgaReader, Negative_TruncatedHeader) {
    XBuffer<uint8_t> data = generateTgaUncompressed24(4, 4);
    data.Resize(10);
    TgaTestResult result = readTgaMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_NE(0, result.errorCode);
}

TEST(TgaReader, Negative_TruncatedPixelData) {
    XBuffer<uint8_t> data = generateTgaUncompressed24(32, 32);
    data.Resize(18 + 100);  // Header + partial pixels
    TgaTestResult result = readTgaMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_EQ(CKBITMAPERROR_FILECORRUPTED, result.errorCode);
}

TEST(TgaReader, Negative_PixelDataOneByteShort) {
    XBuffer<uint8_t> data = generateTgaUncompressed24(4, 4);
    data.PopBack();
    TgaTestResult result = readTgaMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_EQ(CKBITMAPERROR_FILECORRUPTED, result.errorCode);
}

TEST(TgaReader, Negative_TruncatedColormap) {
    XBuffer<uint8_t> data = generateTgaColormapped(16, 16);
    data.Resize(18 + 100);  // Header + partial colormap
    TgaTestResult result = readTgaMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_NE(0, result.errorCode);
}

TEST(TgaReader, Truncated_File) {
    XText path = getTgaTestImagePath("testsuite", "utc24.tga");
    if (!fileExists(path)) {
        XBuffer<uint8_t> tga = generateTgaUncompressed24(16, 16);
        TgaTestResult result = readTgaMemory(tga.Data(), 18);
        ASSERT_NE(0, result.errorCode);
        return;
    }

    XBuffer<uint8_t> data = readBinaryFile(path);
    ASSERT_TRUE(data.Size() > 100);

    // Truncate to just header
    TgaTestResult result = readTgaMemory(data.Data(), 18);
    ASSERT_NE(0, result.errorCode);
}

TEST(TgaReader, Empty_File) {
    uint8_t emptyData[1] = {0};
    TgaTestResult result = readTgaMemory(emptyData, 0);
    ASSERT_NE(0, result.errorCode);
}

TEST(TgaReader, Invalid_ImageType) {
    XBuffer<uint8_t> data = generateTgaUncompressed24(16, 16);
    // Corrupt image type byte (offset 2)
    data[2] = 99; // Invalid type
    TgaTestResult result = readTgaMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_NE(0, result.errorCode);
}

TEST(TgaReader, Negative_ZeroWidth) {
    XBuffer<uint8_t> data = generateTgaUncompressed24(4, 4);
    data[12] = 0; data[13] = 0; // Width = 0
    TgaTestResult result = readTgaMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_NE(0, result.errorCode);
}

TEST(TgaReader, Negative_ZeroHeight) {
    XBuffer<uint8_t> data = generateTgaUncompressed24(4, 4);
    data[14] = 0; data[15] = 0; // Height = 0
    TgaTestResult result = readTgaMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_NE(0, result.errorCode);
}

TEST(TgaReader, Negative_InvalidPixelDepth) {
    XBuffer<uint8_t> data = generateTgaUncompressed24(4, 4);
    data[16] = 7; // Invalid pixel depth
    TgaTestResult result = readTgaMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_NE(0, result.errorCode);
}

TEST(TgaReader, Negative_EmptyData) {
    TgaTestResult result = readTgaMemory(nullptr, 0);
    ASSERT_NE(0, result.errorCode);
}

TEST(TgaReader, Negative_OneByte) {
    uint8_t data = 0;
    TgaTestResult result = readTgaMemory(&data, 1);
    ASSERT_NE(0, result.errorCode);
}

TEST(TgaReader, Negative_VeryLargeDimensions) {
    XBuffer<uint8_t> data = generateTgaUncompressed24(4, 4);
    // Set dimensions to max
    data[12] = 0xFF; data[13] = 0xFF; // Width = 65535
    data[14] = 0xFF; data[15] = 0xFF; // Height = 65535
    TgaTestResult result = readTgaMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_NE(0, result.errorCode);
}

//=============================================================================
// Memory vs File Consistency Tests
//=============================================================================

TEST(TgaReader, MemoryFileConsistency_24bit) {
    XBuffer<uint8_t> tga = generateTgaUncompressed24(32, 32);
    
    TgaTestResult memResult = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, memResult.errorCode);
    
    XText tempPath = joinPath(g_TestOutputDir, "tga_consistency_test.tga");
    FILE* f = fopen(tempPath.CStr(), "wb");
    if (f) {
        fwrite(tga.Data(), 1, tga.Size(), f);
        fclose(f);
        
        TgaTestResult fileResult = readTgaFile(tempPath);
        ASSERT_EQ(0, fileResult.errorCode);
        ASSERT_EQ(memResult.width, fileResult.width);
        ASSERT_EQ(memResult.height, fileResult.height);
        ASSERT_EQ(memResult.crc, fileResult.crc);
    }
}

TEST(TgaReader, MemoryFileConsistency_Grayscale) {
    XBuffer<uint8_t> tga = generateTgaGrayscale(64, 64);
    
    TgaTestResult memResult = readTgaMemory(tga.Data(), static_cast<int>(tga.Size()));
    ASSERT_EQ(0, memResult.errorCode);
    
    XText tempPath = joinPath(g_TestOutputDir, "tga_consistency_gray.tga");
    FILE* f = fopen(tempPath.CStr(), "wb");
    if (f) {
        fwrite(tga.Data(), 1, tga.Size(), f);
        fclose(f);
        
        TgaTestResult fileResult = readTgaFile(tempPath);
        ASSERT_EQ(0, fileResult.errorCode);
        ASSERT_EQ(memResult.crc, fileResult.crc);
    }
}

//=============================================================================
// Additional API Tests
//=============================================================================

TEST(TgaReader, MultipleInstancesIndependent) {
    TgaReader reader1;
    TgaReader reader2;
    
    XBuffer<uint8_t> tga1 = generateTgaUncompressed24(16, 16);
    XBuffer<uint8_t> tga2 = generateTgaUncompressed24(32, 32);
    
    TgaTestResult result1 = readTgaMemory(tga1.Data(), static_cast<int>(tga1.Size()));
    TgaTestResult result2 = readTgaMemory(tga2.Data(), static_cast<int>(tga2.Size()));
    
    ASSERT_EQ(0, result1.errorCode);
    ASSERT_EQ(0, result2.errorCode);
    ASSERT_EQ(16, result1.width);
    ASSERT_EQ(32, result2.width);
}

TEST(TgaReader, ReaderReuse) {
    TgaReader reader;
    XBuffer<uint8_t> tga1 = generateTgaUncompressed24(8, 8);
    XBuffer<uint8_t> tga2 = generateTgaUncompressed24(16, 16);
    
    CKBitmapProperties* props1 = nullptr;
    int err1 = reader.ReadMemory(tga1.Data(), static_cast<int>(tga1.Size()), &props1);
    ASSERT_EQ(0, err1);
    if (props1) {
        ASSERT_EQ(8, props1->m_Format.Width);
        ImageReader::FreeBitmapData(props1);
    }
    
    CKBitmapProperties* props2 = nullptr;
    int err2 = reader.ReadMemory(tga2.Data(), static_cast<int>(tga2.Size()), &props2);
    ASSERT_EQ(0, err2);
    if (props2) {
        ASSERT_EQ(16, props2->m_Format.Width);
        ImageReader::FreeBitmapData(props2);
    }
}

//=============================================================================
// Corpus Tests - Iterate ALL TGA Fixtures
// These tests ensure every fixture file in tests/images/tga is exercised
//=============================================================================

TEST(TgaReader, AllTgaTestsuite_MustDecode) {
    // Test all .tga files in testsuite subdirectory
    XText tgaDir = joinPath(joinPath(g_TestImagesDir, "tga"), "testsuite");
    if (!directoryExists(tgaDir)) FAIL_TEST("TGA testsuite directory not found");
    
    XBuffer<XText> tgaFiles = collectFilesWithExtension(tgaDir, ".tga");
    if (tgaFiles.IsEmpty()) FAIL_TEST("No TGA files found in testsuite");
    
    CorpusTestStats stats;
    XBuffer<XText> missingCrcs;
    
    for (size_t i = 0; i < tgaFiles.Size(); ++i) {
        const XText& filename = tgaFiles[i];
        XText filepath = joinPath(tgaDir, filename);
        
        TgaTestResult result = readTgaFile(filepath);
        
        if (result.errorCode != 0) {
            stats.recordFail(filename, "decode failed with error " + XNumberText(result.errorCode));
            continue;
        }
        
        if (result.width <= 0 || result.height <= 0) {
            stats.recordFail(filename, "invalid dimensions");
            continue;
        }
        
        // Check CRC if available
        uint32_t expectedCrc;
        if (findTgaExpectedCrc("testsuite", filename, expectedCrc)) {
            if (result.crc != expectedCrc) {
                XTextStream oss;
                oss << "CRC mismatch: expected " << std::hex << expectedCrc 
                    << " got " << result.crc;
                stats.recordFail(filename, oss.Text());
                continue;
            }
        } else {
            missingCrcs.PushBack(filename);
        }
        
        stats.recordPass();
    }
    
    if (!missingCrcs.IsEmpty()) {
        printf("    NOTE: %zu testsuite files have no reference CRC\n", missingCrcs.Size());
    }
    
    printf("    %s\n", stats.summary().CStr());
    
    if (!stats.allPassed()) {
        for (size_t i = 0; i < stats.failures.Size(); ++i) {
            printf("      FAIL: %s\n", stats.failures[i].CStr());
        }
        ASSERT_TRUE(false);
    }
}

TEST(TgaReader, AllTgaEncoding_MustDecode) {
    // Test all .tga files in encoding subdirectory
    XText tgaDir = joinPath(joinPath(g_TestImagesDir, "tga"), "encoding");
    if (!directoryExists(tgaDir)) FAIL_TEST("TGA encoding directory not found");
    
    XBuffer<XText> tgaFiles = collectFilesWithExtension(tgaDir, ".tga");
    if (tgaFiles.IsEmpty()) FAIL_TEST("No TGA files found in encoding");
    
    CorpusTestStats stats;
    XBuffer<XText> missingCrcs;
    
    for (size_t i = 0; i < tgaFiles.Size(); ++i) {
        const XText& filename = tgaFiles[i];
        XText filepath = joinPath(tgaDir, filename);
        
        TgaTestResult result = readTgaFile(filepath);
        
        if (result.errorCode != 0) {
            stats.recordFail(filename, "decode failed with error " + XNumberText(result.errorCode));
            continue;
        }
        
        if (result.width <= 0 || result.height <= 0) {
            stats.recordFail(filename, "invalid dimensions");
            continue;
        }
        
        // Check CRC if available
        uint32_t expectedCrc;
        if (findTgaExpectedCrc("encoding", filename, expectedCrc)) {
            if (result.crc != expectedCrc) {
                XTextStream oss;
                oss << "CRC mismatch: expected " << std::hex << expectedCrc 
                    << " got " << result.crc;
                stats.recordFail(filename, oss.Text());
                continue;
            }
        } else {
            missingCrcs.PushBack(filename);
        }
        
        stats.recordPass();
    }
    
    if (!missingCrcs.IsEmpty()) {
        printf("    NOTE: %zu encoding files have no reference CRC\n", missingCrcs.Size());
    }
    
    printf("    %s\n", stats.summary().CStr());
    
    if (!stats.allPassed()) {
        for (size_t i = 0; i < stats.failures.Size(); ++i) {
            printf("      FAIL: %s\n", stats.failures[i].CStr());
        }
        ASSERT_TRUE(false);
    }
}

TEST(TgaReader, AllTgaFixtures_MemoryConsistency) {
    // Verify file reading and memory reading produce identical results
    // across both testsuite and encoding directories
    const char* subdirs[] = {"testsuite", "encoding"};
    
    CorpusTestStats stats;
    
    for (int d = 0; d < 2; ++d) {
        XText tgaDir = joinPath(joinPath(g_TestImagesDir, "tga"), subdirs[d]);
        if (!directoryExists(tgaDir)) continue;
        
        XBuffer<XText> tgaFiles = collectFilesWithExtension(tgaDir, ".tga");
        
        for (size_t i = 0; i < tgaFiles.Size(); ++i) {
            const XText& filename = tgaFiles[i];
            XText filepath = joinPath(tgaDir, filename);
            
            TgaTestResult fileResult = readTgaFile(filepath);
            
            XBuffer<uint8_t> fileData = readBinaryFile(filepath);
            if (fileData.IsEmpty()) {
                stats.recordFail(filename, "failed to read file data");
                continue;
            }
            
            TgaTestResult memResult = readTgaMemory(fileData.Data(), static_cast<int>(fileData.Size()));
            
            if (memResult.errorCode != fileResult.errorCode) {
                stats.recordFail(filename, "error code mismatch");
                continue;
            }
            
            if (memResult.crc != fileResult.crc) {
                XTextStream oss;
                oss << "CRC mismatch: file=" << std::hex << fileResult.crc 
                    << " mem=" << memResult.crc;
                stats.recordFail(filename, oss.Text());
                continue;
            }
            
            stats.recordPass();
        }
    }
    
    if (stats.total == 0) FAIL_TEST("No TGA fixtures found");
    
    printf("    %s\n", stats.summary().CStr());
    
    if (!stats.allPassed()) {
        for (size_t i = 0; i < stats.failures.Size(); ++i) {
            printf("      FAIL: %s\n", stats.failures[i].CStr());
        }
        ASSERT_TRUE(false);
    }
}

//=============================================================================
// Regression Tests - Malformed/Edge-case TGA Files
// These tests ensure the reader handles problematic files gracefully
//=============================================================================

TEST(TgaReader, RegressionCorpus_MustNotCrash) {
    // Test all regression TGA files - they must not crash
    // Some may decode, some may fail, but none should cause crashes or hangs
    XText regDir = joinPath(joinPath(g_TestReferenceDir, ".."), "regression/tga");
    if (!directoryExists(regDir)) {
        // Try alternate path
        regDir = joinPath(g_TestImagesDir, "../regression/tga");
    }
    if (!directoryExists(regDir)) FAIL_TEST("TGA regression directory not found");
    
    XBuffer<XText> tgaFiles = collectFilesWithExtension(regDir, ".tga");
    if (tgaFiles.IsEmpty()) FAIL_TEST("No TGA regression files found");
    
    CorpusTestStats stats;
    int decodedOk = 0;
    int failedGracefully = 0;
    
    for (size_t i = 0; i < tgaFiles.Size(); ++i) {
        const XText& filename = tgaFiles[i];
        XText filepath = joinPath(regDir, filename);
        
        // Just try to read - success or graceful failure is OK
        TgaTestResult result = readTgaFile(filepath);
        
        if (result.errorCode == 0) {
            // If it claims success, verify output is reasonable
            if (result.width <= 0 || result.height <= 0 || 
                result.width > 65536 || result.height > 65536) {
                stats.recordFail(filename, "succeeded but returned invalid dimensions");
                continue;
            }
            ++decodedOk;
        } else {
            ++failedGracefully;
        }
        
        stats.recordPass();
    }
    
    printf("    %s (decoded: %d, rejected: %d)\n", 
           stats.summary().CStr(), decodedOk, failedGracefully);
    
    if (!stats.allPassed()) {
        for (size_t i = 0; i < stats.failures.Size(); ++i) {
            printf("      FAIL: %s\n", stats.failures[i].CStr());
        }
        ASSERT_TRUE(false);
    }
}

TEST(TgaReader, RegressionCorpus_MemoryMustNotCrash) {
    // Same as above but via memory reading
    XText regDir = joinPath(joinPath(g_TestReferenceDir, ".."), "regression/tga");
    if (!directoryExists(regDir)) {
        regDir = joinPath(g_TestImagesDir, "../regression/tga");
    }
    if (!directoryExists(regDir)) FAIL_TEST("TGA regression directory not found");
    
    XBuffer<XText> tgaFiles = collectFilesWithExtension(regDir, ".tga");
    if (tgaFiles.IsEmpty()) FAIL_TEST("No TGA regression files found");
    
    CorpusTestStats stats;
    
    for (size_t i = 0; i < tgaFiles.Size(); ++i) {
        const XText& filename = tgaFiles[i];
        XText filepath = joinPath(regDir, filename);
        
        XBuffer<uint8_t> fileData = readBinaryFile(filepath);
        if (fileData.IsEmpty()) {
            stats.recordFail(filename, "failed to read regression input");
            continue;
        }
        
        TgaTestResult result = readTgaMemory(fileData.Data(), static_cast<int>(fileData.Size()));
        
        if (result.errorCode == 0) {
            if (result.width <= 0 || result.height <= 0 || 
                result.width > 65536 || result.height > 65536) {
                stats.recordFail(filename, "succeeded but returned invalid dimensions");
                continue;
            }
        }
        // Either failed or succeeded with valid data - both OK
        stats.recordPass();
    }
    
    printf("    %s\n", stats.summary().CStr());
    
    if (!stats.allPassed()) {
        for (size_t i = 0; i < stats.failures.Size(); ++i) {
            printf("      FAIL: %s\n", stats.failures[i].CStr());
        }
        ASSERT_TRUE(false);
    }
}
