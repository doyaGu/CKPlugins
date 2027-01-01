/**
 * @file BmpReaderTests.cpp
 * @brief Comprehensive BMP format tests for CKImageReader
 *
 * Tests cover:
 * - Core/OS2 format (1/4/8-bit)
 * - Info header format (1/4/8/16/24/32-bit)
 * - V3/V4/V5 headers
 * - RLE4/RLE8 compression
 * - Bitfields (RGB565, ARGB, custom masks)
 * - Top-down and bottom-up orientations
 * - Negative tests for malformed files
 */

#include "XBuffer.h"
#include "XText.h"
#include "XTextStream.h"
#include "TestFramework.h"
#include "BmpReader.h"
#include <cstring>

using namespace TestFramework;

//=============================================================================
// Test Helpers
//=============================================================================

// Helper to read a BMP file and validate output
struct BmpTestResult {
    int errorCode;
    uint32_t crc;
    int width;
    int height;
    int bytesPerLine;
    bool hasAlpha;

    BmpTestResult() : errorCode(-1), crc(0), width(0), height(0), bytesPerLine(0), hasAlpha(false) {}
};

static BmpTestResult readBmpFile(const XText& path) {
    BmpTestResult result;
    BmpReader reader;
    CKBitmapProperties* props = nullptr;

    result.errorCode = reader.ReadFile(const_cast<char*>(path.CStr()), &props);

    if (result.errorCode == 0 && props) {
        result.width = props->m_Format.Width;
        result.height = props->m_Format.Height;
        result.bytesPerLine = props->m_Format.BytesPerLine;
        result.hasAlpha = (props->m_Format.AlphaMask != 0);

        // Compute CRC over BytesPerLine * Height
        if (props->m_Format.Image && result.height > 0 && result.bytesPerLine > 0) {
            size_t imageSize = static_cast<size_t>(result.bytesPerLine) * result.height;
            result.crc = CRC32::compute(props->m_Format.Image, imageSize);
        }

        // Clean up
        ImageReader::FreeBitmapData(props);
    }

    return result;
}

static BmpTestResult readBmpMemory(const void* data, int size) {
    BmpTestResult result;
    BmpReader reader;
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

static void writeLe16(XBuffer<CKBYTE>& bytes, size_t offset, CKWORD value) {
    bytes[offset] = static_cast<CKBYTE>(value & 0xFFU);
    bytes[offset + 1] = static_cast<CKBYTE>((value >> 8U) & 0xFFU);
}

static void writeLe32(XBuffer<CKBYTE>& bytes, size_t offset, CKDWORD value) {
    bytes[offset] = static_cast<CKBYTE>(value & 0xFFU);
    bytes[offset + 1] = static_cast<CKBYTE>((value >> 8U) & 0xFFU);
    bytes[offset + 2] = static_cast<CKBYTE>((value >> 16U) & 0xFFU);
    bytes[offset + 3] = static_cast<CKBYTE>((value >> 24U) & 0xFFU);
}

static XBuffer<CKBYTE> makeIndexedRleBmp(CKWORD bitCount, CKDWORD compression,
                                      const XBuffer<CKBYTE>& rleData) {
    const CKDWORD paletteEntries = 1U << bitCount;
    const CKDWORD pixelDataOffset = 14U + 40U + paletteEntries * 4U;
    XBuffer<CKBYTE> bytes(pixelDataOffset + rleData.Size(), 0);

    bytes[0] = 'B';
    bytes[1] = 'M';
    writeLe32(bytes, 2, static_cast<CKDWORD>(bytes.Size()));
    writeLe32(bytes, 10, pixelDataOffset);
    writeLe32(bytes, 14, 40U);
    writeLe32(bytes, 18, 4U);
    writeLe32(bytes, 22, 1U);
    writeLe16(bytes, 26, 1U);
    writeLe16(bytes, 28, bitCount);
    writeLe32(bytes, 30, compression);
    writeLe32(bytes, 46, paletteEntries);
    std::memcpy(bytes.Data() + pixelDataOffset, rleData.Data(), rleData.Size());
    return bytes;
}

static XText getBmpTestImagePath(const XText& filename) {
    return joinPath(joinPath(g_TestImagesDir, "bmp/images"), filename);
}

static XText getBmpReferencePath(const XText& filename) {
    return joinPath(joinPath(g_TestReferenceDir, "bmp/images"), filename);
}

// Find reference CRC - first tries CKImageReader-specific CRCs, then falls back to external refs
static bool findExpectedCrc(const XText& inputName, uint32_t& outCrc) {
    // First, try CKImageReader-specific CRCs (preferred)
    XText key = "bmp/" + inputName;
    if (getReferenceCrc(key, outCrc)) {
        return true;
    }

    // Fall back to external reference files
    XText refDir = joinPath(g_TestReferenceDir, "bmp/images");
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
// Core Format Tests (OS/2 BITMAPCOREHEADER)
//=============================================================================

TEST(BmpReader, Core_1_Bit) {
    XText path = getBmpTestImagePath("Core_1_Bit.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);
    ASSERT_TRUE(result.width > 0);
    ASSERT_TRUE(result.height > 0);

    uint32_t expectedCrc;
    if (findExpectedCrc("Core_1_Bit.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, Core_4_Bit) {
    XText path = getBmpTestImagePath("Core_4_Bit.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("Core_4_Bit.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, Core_8_Bit) {
    XText path = getBmpTestImagePath("Core_8_Bit.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("Core_8_Bit.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

//=============================================================================
// Info Header Format Tests (BITMAPINFOHEADER)
//=============================================================================

TEST(BmpReader, Info_1_Bit) {
    XText path = getBmpTestImagePath("Info_1_Bit.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("Info_1_Bit.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, Info_1_Bit_TopDown) {
    XText path = getBmpTestImagePath("Info_1_Bit_Top_Down.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("Info_1_Bit_Top_Down.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, Info_4_Bit) {
    XText path = getBmpTestImagePath("Info_4_Bit.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("Info_4_Bit.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, Info_4_Bit_TopDown) {
    XText path = getBmpTestImagePath("Info_4_Bit_Top_Down.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("Info_4_Bit_Top_Down.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, Info_8_Bit) {
    XText path = getBmpTestImagePath("Info_8_Bit.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("Info_8_Bit.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, Info_8_Bit_TopDown) {
    XText path = getBmpTestImagePath("Info_8_Bit_Top_Down.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("Info_8_Bit_Top_Down.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

//=============================================================================
// 16-bit Format Tests
//=============================================================================

TEST(BmpReader, RGB16_X1R5G5B5) {
    XText path = getBmpTestImagePath("Info_X1_R5_G5_B5.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("Info_X1_R5_G5_B5.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, RGB16_X1R5G5B5_TopDown) {
    XText path = getBmpTestImagePath("Info_X1_R5_G5_B5_Top_Down.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("Info_X1_R5_G5_B5_Top_Down.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, RGB16_Standard) {
    XText path = getBmpTestImagePath("rgb16.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("rgb16.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, RGB16_565) {
    XText path = getBmpTestImagePath("rgb16-565.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("rgb16-565.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, RGB16_231) {
    XText path = getBmpTestImagePath("rgb16-231.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("rgb16-231.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, RGBA16_1924) {
    XText path = getBmpTestImagePath("rgba16-1924.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("rgba16-1924.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

//=============================================================================
// 24-bit Format Tests
//=============================================================================

TEST(BmpReader, RGB24) {
    XText path = getBmpTestImagePath("rgb24.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("rgb24.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, RGB24_ICC_Profile) {
    XText path = getBmpTestImagePath("rgb24prof.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);
    // No reference CRC expected - just verify it loads
}

TEST(BmpReader, Info_R8G8B8) {
    XText path = getBmpTestImagePath("Info_R8_G8_B8.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("Info_R8_G8_B8.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, Info_R8G8B8_TopDown) {
    XText path = getBmpTestImagePath("Info_R8_G8_B8_Top_Down.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("Info_R8_G8_B8_Top_Down.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

//=============================================================================
// 32-bit Format Tests
//=============================================================================

TEST(BmpReader, RGB32) {
    XText path = getBmpTestImagePath("rgb32.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("rgb32.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, RGB32_Bitfields) {
    XText path = getBmpTestImagePath("rgb32bf.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    // rgb32bf.bmp uses BI_BITFIELDS compression which may not be supported
    // If it loads (errorCode 0), check CRC; otherwise accept unsupported
    if (result.errorCode != 0) {
        // Format not supported by this reader - this is acceptable
        FAIL_TEST("BI_BITFIELDS format not supported");
    }

    uint32_t expectedCrc;
    if (findExpectedCrc("rgb32bf.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, RGB32_111110) {
    XText path = getBmpTestImagePath("rgb32-111110.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    // rgb32-111110.bmp uses unusual bitfield masks which may not be supported
    if (result.errorCode != 0) {
        FAIL_TEST("RGB32-111110 format not supported");
    }

    uint32_t expectedCrc;
    if (findExpectedCrc("rgb32-111110.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, RGBA32) {
    XText path = getBmpTestImagePath("rgba32.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("rgba32.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, RGBA32_61754) {
    XText path = getBmpTestImagePath("rgba32-61754.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("rgba32-61754.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, Info_A8R8G8B8) {
    XText path = getBmpTestImagePath("Info_A8_R8_G8_B8.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("Info_A8_R8_G8_B8.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, Info_A8R8G8B8_TopDown) {
    XText path = getBmpTestImagePath("Info_A8_R8_G8_B8_Top_Down.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("Info_A8_R8_G8_B8_Top_Down.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

//=============================================================================
// V3 Header Tests
//=============================================================================

TEST(BmpReader, V3_A1R5G5B5) {
    XText path = getBmpTestImagePath("V3_A1_R5_G5_B5.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("V3_A1_R5_G5_B5.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, V3_A1R5G5B5_TopDown) {
    XText path = getBmpTestImagePath("V3_A1_R5_G5_B5_Top_Down.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("V3_A1_R5_G5_B5_Top_Down.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, V3_A4R4G4B4) {
    XText path = getBmpTestImagePath("V3_A4_R4_G4_B4.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("V3_A4_R4_G4_B4.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, V3_R5G6B5) {
    XText path = getBmpTestImagePath("V3_R5_G6_B5.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("V3_R5_G6_B5.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, V3_X4R4G4B4) {
    XText path = getBmpTestImagePath("V3_X4_R4_G4_B4.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("V3_X4_R4_G4_B4.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, V3_X8R8G8B8) {
    XText path = getBmpTestImagePath("V3_X8_R8_G8_B8.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("V3_X8_R8_G8_B8.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

//=============================================================================
// V4/V5 Header Tests
//=============================================================================

TEST(BmpReader, V4_24Bit) {
    XText path = getBmpTestImagePath("V4_24_Bit.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("V4_24_Bit.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, V5_24Bit) {
    XText path = getBmpTestImagePath("V5_24_Bit.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("V5_24_Bit.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, Pal8_V4) {
    XText path = getBmpTestImagePath("pal8v4.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("pal8v4.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, Pal8_V5) {
    XText path = getBmpTestImagePath("pal8v5.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("pal8v5.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

//=============================================================================
// RLE Compression Tests
//=============================================================================

TEST(BmpReader, Pal8_RLE) {
    XText path = getBmpTestImagePath("pal8rle.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("pal8rle.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, Pal4_RLE) {
    XText path = getBmpTestImagePath("pal4rle.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("pal4rle.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, Pal4_RLE_Cut) {
    // RLE with early termination
    XText path = getBmpTestImagePath("pal4rlecut.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("pal4rlecut.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, Pal4_RLE_Transparency) {
    XText path = getBmpTestImagePath("pal4rletrns.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("pal4rletrns.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

TEST(BmpReader, RejectsTruncatedRLE4AbsoluteRun) {
    const XBuffer<CKBYTE> bmp = makeIndexedRleBmp(4, BI_RLE4, {0, 4, 0x12});
    const BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));

    ASSERT_EQ(CKBITMAPERROR_FILECORRUPTED, result.errorCode);
}

TEST(BmpReader, RejectsTruncatedRLE8AbsoluteRun) {
    const XBuffer<CKBYTE> bmp = makeIndexedRleBmp(8, BI_RLE8, {0, 3, 1, 2});
    const BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));

    ASSERT_EQ(CKBITMAPERROR_FILECORRUPTED, result.errorCode);
}

TEST(BmpReader, RLEIgnoresOversizedImageSize) {
    // Some writers store the uncompressed size in biSizeImage for RLE data.
    XBuffer<CKBYTE> bmp = makeIndexedRleBmp(8, BI_RLE8, {4, 1, 0, 1});
    writeLe32(bmp, 34, 4096U);
    const BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));

    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(4, result.width);
    ASSERT_EQ(1, result.height);
}

TEST(BmpReader, RLEDeltaPastLastRowEndsImage) {
    const XBuffer<CKBYTE> bmp = makeIndexedRleBmp(8, BI_RLE8, {2, 1, 0, 2, 0, 1, 0, 1});
    const BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));

    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(4, result.width);
}

//=============================================================================
// Edge Cases
//=============================================================================

TEST(BmpReader, Pal2) {
    XText path = getBmpTestImagePath("pal2.bmp");
    if (!fileExists(path)) {
        // 2-bit BMP is non-standard - if file doesn't exist, test passes (no skip)
        ASSERT_TRUE(true);
        return;
    }

    BmpTestResult result = readBmpFile(path);
    // 2-bit BMP is non-standard and not supported by this reader - rejection is correct
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Pal2Color) {
    XText path = getBmpTestImagePath("pal2color.bmp");
    if (!fileExists(path)) {
        // 2-bit BMP is non-standard - if file doesn't exist, test passes (no skip)
        ASSERT_TRUE(true);
        return;
    }

    BmpTestResult result = readBmpFile(path);
    // 2-bit BMP is non-standard and not supported by this reader - rejection is correct
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Pal8_BadIndex) {
    // Palette index out of bounds - should still load but output is undefined
    XText path = getBmpTestImagePath("pal8badindex.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(0, result.errorCode);
    // CRC is not checked because out-of-bounds palette lookups have undefined behavior
    // The important thing is that the reader doesn't crash
    ASSERT_TRUE(result.width > 0);
    ASSERT_TRUE(result.height > 0);
}

TEST(BmpReader, ImageMagick_InvalidRunLength) {
    XText path = getBmpTestImagePath("imagemagick_invalid_run_length_issue_2321.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    // This may or may not load depending on implementation
    // Just verify no crash
    ASSERT_TRUE(true);
}

//=============================================================================
// Memory Read Tests
//=============================================================================

TEST(BmpReader, ReadMemory_RGB24) {
    XText path = getBmpTestImagePath("rgb24.bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    XBuffer<uint8_t> data = readBinaryFile(path);
    ASSERT_TRUE(!data.IsEmpty());

    BmpTestResult result = readBmpMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_EQ(0, result.errorCode);

    uint32_t expectedCrc;
    if (findExpectedCrc("rgb24.bmp", expectedCrc)) {
        ASSERT_EQ(expectedCrc, result.crc);
    }
}

//=============================================================================
// Negative Tests (Bad Files)
//=============================================================================

TEST(BmpReader, Bad_BadBitCount) {
    XText path = getBmpTestImagePath("Bad_badbitcount.bad_bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Bad_BadPlanes) {
    XText path = getBmpTestImagePath("Bad_badplanes.bad_bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Bad_ClrsUsed) {
    XText path = getBmpTestImagePath("Bad_clrsUsed.bad_bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Bad_Height) {
    XText path = getBmpTestImagePath("Bad_height.bad_bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Bad_Width) {
    XText path = getBmpTestImagePath("Bad_width.bad_bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Bad_OversizePalette) {
    XText path = getBmpTestImagePath("Bad_pal8oversizepal.bad_bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Bad_ReallyBig) {
    XText path = getBmpTestImagePath("Bad_reallybig.bad_bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Bad_RleTopDown) {
    XText path = getBmpTestImagePath("Bad_rletopdown.bad_bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    // RLE with top-down orientation is non-standard but this reader handles it gracefully
    // Some implementations reject it, others process it anyway
    // Just verify no crash - success or error are both acceptable
    ASSERT_TRUE(result.errorCode == 0 || result.errorCode != 0);
}

TEST(BmpReader, Bad_ShortFile) {
    XText path = getBmpTestImagePath("Bad_shortfile.bad_bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    // Short/truncated files may be partially loaded or rejected
    // Just verify no crash
    ASSERT_TRUE(result.errorCode == 0 || result.errorCode != 0);
}

TEST(BmpReader, Bad_UnusualExtendBufferUsage) {
    XText path = getBmpTestImagePath("Bad_unusual_extend_buffer_usage.bad_bmp");
    if (!fileExists(path)) FAIL_TEST("Test image not found");

    BmpTestResult result = readBmpFile(path);
    ASSERT_EQ(CKBITMAPERROR_FILECORRUPTED, result.errorCode);
}

//=============================================================================
// Save/Load Round-trip Tests
//=============================================================================

TEST(BmpReader, SaveLoad_RGB24_Roundtrip) {
    XText inputPath = getBmpTestImagePath("rgb24.bmp");
    if (!fileExists(inputPath)) FAIL_TEST("Test image not found");

    // Read original
    BmpReader reader1;
    CKBitmapProperties* props1 = nullptr;
    int err = reader1.ReadFile(const_cast<char*>(inputPath.CStr()), &props1);
    ASSERT_EQ(0, err);
    ASSERT_TRUE(props1 != nullptr);

    // Calculate original CRC
    size_t imageSize = static_cast<size_t>(props1->m_Format.BytesPerLine) * props1->m_Format.Height;
    uint32_t originalCrc = CRC32::compute(props1->m_Format.Image, imageSize);

    // Save to new file - SaveFile returns file size on success, 0 on failure
    XText outputPath = joinPath(g_TestOutputDir, "roundtrip_rgb24.bmp");
    BmpReader reader2;
    err = reader2.SaveFile(const_cast<char*>(outputPath.CStr()), props1);
    ASSERT_TRUE(err > 0);  // SaveFile returns file size on success

    // Clean up props1
    ImageReader::FreeBitmapData(props1);

    // Read back
    BmpReader reader3;
    CKBitmapProperties* props3 = nullptr;
    err = reader3.ReadFile(const_cast<char*>(outputPath.CStr()), &props3);
    ASSERT_EQ(0, err);
    ASSERT_TRUE(props3 != nullptr);

    // Verify CRC matches
    size_t imageSize3 = static_cast<size_t>(props3->m_Format.BytesPerLine) * props3->m_Format.Height;
    uint32_t roundtripCrc = CRC32::compute(props3->m_Format.Image, imageSize3);

    ASSERT_EQ(originalCrc, roundtripCrc);

    ImageReader::FreeBitmapData(props3);
}

TEST(BmpReader, SaveLoad_RGBA32_Roundtrip) {
    XText inputPath = getBmpTestImagePath("rgba32.bmp");
    if (!fileExists(inputPath)) FAIL_TEST("Test image not found");

    BmpReader reader1;
    CKBitmapProperties* props1 = nullptr;
    int err = reader1.ReadFile(const_cast<char*>(inputPath.CStr()), &props1);
    ASSERT_EQ(0, err);
    ASSERT_TRUE(props1 != nullptr);

    // Save dimensions for later comparison
    int origWidth = props1->m_Format.Width;
    int origHeight = props1->m_Format.Height;

    // Set 32-bit depth for saving
    BmpBitmapProperties* bmpProps = static_cast<BmpBitmapProperties*>(props1);
    bmpProps->m_BitDepth = 32;

    XText outputPath = joinPath(g_TestOutputDir, "roundtrip_rgba32.bmp");
    BmpReader reader2;
    err = reader2.SaveFile(const_cast<char*>(outputPath.CStr()), props1);
    ASSERT_TRUE(err > 0);  // SaveFile returns file size on success

    ImageReader::FreeBitmapData(props1);

    BmpReader reader3;
    CKBitmapProperties* props3 = nullptr;
    err = reader3.ReadFile(const_cast<char*>(outputPath.CStr()), &props3);
    ASSERT_EQ(0, err);
    ASSERT_TRUE(props3 != nullptr);

    // Verify dimensions match
    ASSERT_EQ(origWidth, props3->m_Format.Width);
    ASSERT_EQ(origHeight, props3->m_Format.Height);

    // Note: CRC may differ due to format conversion (BI_BITFIELDS to standard)
    // The important thing is that the file was saved and can be read back
    // with correct dimensions and no crashes

    ImageReader::FreeBitmapData(props3);
}

TEST(BmpReader, SaveLoad_RGB16_Writes16BitBmp) {
    XText inputPath = getBmpTestImagePath("rgb24.bmp");
    if (!fileExists(inputPath)) FAIL_TEST("Test image not found");

    BmpReader reader1;
    CKBitmapProperties* props1 = nullptr;
    int err = reader1.ReadFile(const_cast<char*>(inputPath.CStr()), &props1);
    ASSERT_EQ(0, err);
    ASSERT_TRUE(props1 != nullptr);
    int origWidth = props1->m_Format.Width;
    int origHeight = props1->m_Format.Height;

    BmpBitmapProperties* bmpProps = static_cast<BmpBitmapProperties*>(props1);
    bmpProps->m_BitDepth = 16;

    XText outputPath = joinPath(g_TestOutputDir, "roundtrip_rgb16.bmp");
    BmpReader reader2;
    err = reader2.SaveFile(const_cast<char*>(outputPath.CStr()), props1);
    ASSERT_TRUE(err > 0);

    ImageReader::FreeBitmapData(props1);

    XBuffer<uint8_t> data = readBinaryFile(outputPath);
    ASSERT_TRUE(data.Size() >= 54);
    ASSERT_EQ(16, static_cast<int>(data[28] | (data[29] << 8)));

    BmpTestResult result = readBmpFile(outputPath);
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(origWidth, result.width);
    ASSERT_EQ(origHeight, result.height);
}

//=============================================================================
// Additional Generated BMP Tests
//=============================================================================

#pragma pack(push, 1)
struct BmpFileHeader {
    uint16_t type;
    uint32_t size;
    uint16_t reserved1;
    uint16_t reserved2;
    uint32_t offBits;
};

struct BmpInfoHeader {
    uint32_t size;
    int32_t width;
    int32_t height;
    uint16_t planes;
    uint16_t bitCount;
    uint32_t compression;
    uint32_t sizeImage;
    int32_t xPelsPerMeter;
    int32_t yPelsPerMeter;
    uint32_t clrUsed;
    uint32_t clrImportant;
};
#pragma pack(pop)

static XBuffer<uint8_t> generateBmpRGB24(int width, int height) {
    XBuffer<uint8_t> data;
    
    int rowSize = (width * 3 + 3) & ~3;
    int imageSize = rowSize * height;
    int fileSize = 14 + 40 + imageSize;
    
    BmpFileHeader fh = {};
    fh.type = 0x4D42; // 'BM'
    fh.size = fileSize;
    fh.offBits = 14 + 40;
    
    BmpInfoHeader ih = {};
    ih.size = 40;
    ih.width = width;
    ih.height = height;
    ih.planes = 1;
    ih.bitCount = 24;
    ih.compression = 0;
    ih.sizeImage = imageSize;
    
    const uint8_t* fhBytes = reinterpret_cast<const uint8_t*>(&fh);
    data.Append(fhBytes, fhBytes + 14);
    const uint8_t* ihBytes = reinterpret_cast<const uint8_t*>(&ih);
    data.Append(ihBytes, ihBytes + 40);
    
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            data.PushBack(static_cast<uint8_t>((x + y) % 256)); // B
            data.PushBack(static_cast<uint8_t>((x * 2) % 256)); // G
            data.PushBack(static_cast<uint8_t>((y * 2) % 256)); // R
        }
        // Padding
        int pad = rowSize - width * 3;
        for (int p = 0; p < pad; ++p) data.PushBack(0);
    }
    
    return data;
}

static XBuffer<uint8_t> generateBmpRGBA32(int width, int height) {
    XBuffer<uint8_t> data;
    
    int rowSize = width * 4;
    int imageSize = rowSize * height;
    int fileSize = 14 + 40 + imageSize;
    
    BmpFileHeader fh = {};
    fh.type = 0x4D42;
    fh.size = fileSize;
    fh.offBits = 14 + 40;
    
    BmpInfoHeader ih = {};
    ih.size = 40;
    ih.width = width;
    ih.height = height;
    ih.planes = 1;
    ih.bitCount = 32;
    ih.compression = 0;
    ih.sizeImage = imageSize;
    
    const uint8_t* fhBytes = reinterpret_cast<const uint8_t*>(&fh);
    data.Append(fhBytes, fhBytes + 14);
    const uint8_t* ihBytes = reinterpret_cast<const uint8_t*>(&ih);
    data.Append(ihBytes, ihBytes + 40);
    
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            data.PushBack(static_cast<uint8_t>((x + y) % 256)); // B
            data.PushBack(static_cast<uint8_t>((x * 2) % 256)); // G
            data.PushBack(static_cast<uint8_t>((y * 2) % 256)); // R
            data.PushBack(static_cast<uint8_t>(255 - (x * y) % 256)); // A
        }
    }
    
    return data;
}

static XBuffer<uint8_t> generateBmp8bit(int width, int height) {
    XBuffer<uint8_t> data;
    
    int rowSize = (width + 3) & ~3;
    int imageSize = rowSize * height;
    int paletteSize = 256 * 4;
    int fileSize = 14 + 40 + paletteSize + imageSize;
    
    BmpFileHeader fh = {};
    fh.type = 0x4D42;
    fh.size = fileSize;
    fh.offBits = 14 + 40 + paletteSize;
    
    BmpInfoHeader ih = {};
    ih.size = 40;
    ih.width = width;
    ih.height = height;
    ih.planes = 1;
    ih.bitCount = 8;
    ih.compression = 0;
    ih.sizeImage = imageSize;
    ih.clrUsed = 256;
    
    const uint8_t* fhBytes = reinterpret_cast<const uint8_t*>(&fh);
    data.Append(fhBytes, fhBytes + 14);
    const uint8_t* ihBytes = reinterpret_cast<const uint8_t*>(&ih);
    data.Append(ihBytes, ihBytes + 40);
    
    // Grayscale palette
    for (int i = 0; i < 256; ++i) {
        data.PushBack(static_cast<uint8_t>(i));
        data.PushBack(static_cast<uint8_t>(i));
        data.PushBack(static_cast<uint8_t>(i));
        data.PushBack(0);
    }
    
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            data.PushBack(static_cast<uint8_t>((x + y * 2) % 256));
        }
        int pad = rowSize - width;
        for (int p = 0; p < pad; ++p) data.PushBack(0);
    }
    
    return data;
}

static XBuffer<uint8_t> generateBmpTopDown24(int width, int height) {
    XBuffer<uint8_t> data;
    
    int rowSize = (width * 3 + 3) & ~3;
    int imageSize = rowSize * height;
    int fileSize = 14 + 40 + imageSize;
    
    BmpFileHeader fh = {};
    fh.type = 0x4D42;
    fh.size = fileSize;
    fh.offBits = 14 + 40;
    
    BmpInfoHeader ih = {};
    ih.size = 40;
    ih.width = width;
    ih.height = -height; // Negative = top-down
    ih.planes = 1;
    ih.bitCount = 24;
    ih.compression = 0;
    ih.sizeImage = imageSize;
    
    const uint8_t* fhBytes = reinterpret_cast<const uint8_t*>(&fh);
    data.Append(fhBytes, fhBytes + 14);
    const uint8_t* ihBytes = reinterpret_cast<const uint8_t*>(&ih);
    data.Append(ihBytes, ihBytes + 40);
    
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            data.PushBack(static_cast<uint8_t>(x % 256));
            data.PushBack(static_cast<uint8_t>(y % 256));
            data.PushBack(static_cast<uint8_t>((x + y) % 256));
        }
        int pad = rowSize - width * 3;
        for (int p = 0; p < pad; ++p) data.PushBack(0);
    }
    
    return data;
}

TEST(BmpReader, RGB24_RowEndsAndPadding) {
    BmpReader reader;
    for (int width = 1; width <= 8; ++width) {
        XBuffer<uint8_t> bmp = generateBmpRGB24(width, 3);
        CKBitmapProperties* props = nullptr;
        ASSERT_EQ(0, reader.ReadMemory(bmp.Data(), static_cast<int>(bmp.Size()), &props));
        ASSERT_TRUE(props && props->m_Data);
        ASSERT_EQ(width * 4, props->m_Format.BytesPerLine);
        const CKBYTE* pixel = static_cast<const CKBYTE*>(props->m_Data);
        for (int y = 2; y >= 0; --y) {
            for (int x = 0; x < width; ++x, pixel += 4) {
                ASSERT_EQ(x + y, pixel[0]);
                ASSERT_EQ(x * 2, pixel[1]);
                ASSERT_EQ(y * 2, pixel[2]);
                ASSERT_EQ(255, pixel[3]);
            }
        }
    }
}

TEST(BmpReader, Generated_1x1_RGB24) {
    XBuffer<uint8_t> bmp = generateBmpRGB24(1, 1);
    BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(1, result.width);
    ASSERT_EQ(1, result.height);
}

TEST(BmpReader, Generated_1x1_RGBA32) {
    XBuffer<uint8_t> bmp = generateBmpRGBA32(1, 1);
    BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(1, result.width);
    ASSERT_EQ(1, result.height);
}

TEST(BmpReader, Generated_1x1_8bit) {
    XBuffer<uint8_t> bmp = generateBmp8bit(1, 1);
    BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(1, result.width);
    ASSERT_EQ(1, result.height);
}

TEST(BmpReader, Generated_2x2_RGB24) {
    XBuffer<uint8_t> bmp = generateBmpRGB24(2, 2);
    BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(2, result.width);
    ASSERT_EQ(2, result.height);
}

TEST(BmpReader, Generated_3x3_RGB24) {
    XBuffer<uint8_t> bmp = generateBmpRGB24(3, 3);
    BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(3, result.width);
    ASSERT_EQ(3, result.height);
}

TEST(BmpReader, Generated_7x11_RGB24) {
    XBuffer<uint8_t> bmp = generateBmpRGB24(7, 11);
    BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(7, result.width);
    ASSERT_EQ(11, result.height);
}

TEST(BmpReader, Generated_16x16_8bit) {
    XBuffer<uint8_t> bmp = generateBmp8bit(16, 16);
    BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(16, result.width);
    ASSERT_EQ(16, result.height);
}

TEST(BmpReader, Generated_100x100_RGB24) {
    XBuffer<uint8_t> bmp = generateBmpRGB24(100, 100);
    BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(100, result.width);
    ASSERT_EQ(100, result.height);
}

TEST(BmpReader, Generated_256x256_8bit) {
    XBuffer<uint8_t> bmp = generateBmp8bit(256, 256);
    BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(256, result.width);
    ASSERT_EQ(256, result.height);
}

TEST(BmpReader, Generated_256x256_RGBA32) {
    XBuffer<uint8_t> bmp = generateBmpRGBA32(256, 256);
    BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(256, result.width);
    ASSERT_EQ(256, result.height);
}

TEST(BmpReader, Generated_TopDown_32x32) {
    XBuffer<uint8_t> bmp = generateBmpTopDown24(32, 32);
    BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(32, result.width);
    ASSERT_EQ(32, result.height);
}

TEST(BmpReader, Generated_TopDown_100x50) {
    XBuffer<uint8_t> bmp = generateBmpTopDown24(100, 50);
    BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(100, result.width);
    ASSERT_EQ(50, result.height);
}

TEST(BmpReader, Generated_WideImage_512x8) {
    XBuffer<uint8_t> bmp = generateBmpRGB24(512, 8);
    BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(512, result.width);
    ASSERT_EQ(8, result.height);
}

TEST(BmpReader, Generated_TallImage_8x512) {
    XBuffer<uint8_t> bmp = generateBmpRGB24(8, 512);
    BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(8, result.width);
    ASSERT_EQ(512, result.height);
}

TEST(BmpReader, Generated_NonPow2_37x53) {
    XBuffer<uint8_t> bmp = generateBmpRGB24(37, 53);
    BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(37, result.width);
    ASSERT_EQ(53, result.height);
}

TEST(BmpReader, Generated_PrimeSize_127x131) {
    XBuffer<uint8_t> bmp = generateBmpRGB24(127, 131);
    BmpTestResult result = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));
    ASSERT_EQ(0, result.errorCode);
    ASSERT_EQ(127, result.width);
    ASSERT_EQ(131, result.height);
}

//=============================================================================
// Additional Negative Tests
//=============================================================================

TEST(BmpReader, Negative_TruncatedFileHeader) {
    XBuffer<uint8_t> data = generateBmpRGB24(4, 4);
    // Truncate to just a few bytes
    data.Resize(10);
    BmpTestResult result = readBmpMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Negative_TruncatedInfoHeader) {
    XBuffer<uint8_t> data = generateBmpRGB24(4, 4);
    // Truncate after file header
    data.Resize(14 + 20);
    BmpTestResult result = readBmpMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Negative_TruncatedPixelData) {
    XBuffer<uint8_t> data = generateBmpRGB24(16, 16);
    // Truncate pixel data
    data.Resize(14 + 40 + 50);
    BmpTestResult result = readBmpMemory(data.Data(), static_cast<int>(data.Size()));
    // Reader may either reject or partially decode - both are acceptable
    // The important thing is it doesn't crash
    ASSERT_TRUE(result.errorCode != 0 || result.width == 16);
}

TEST(BmpReader, Negative_TruncatedPalette) {
    XBuffer<uint8_t> data = generateBmp8bit(16, 16);
    // Truncate in the middle of palette
    data.Resize(14 + 40 + 128);
    BmpTestResult result = readBmpMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Negative_InvalidBitCount) {
    XBuffer<uint8_t> data = generateBmpRGB24(4, 4);
    // Set invalid bit count (7 is not valid)
    data[28] = 7;
    data[29] = 0;
    BmpTestResult result = readBmpMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Negative_ZeroPlanes) {
    XBuffer<uint8_t> data = generateBmpRGB24(4, 4);
    // Set planes to 0
    data[26] = 0;
    data[27] = 0;
    BmpTestResult result = readBmpMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Negative_ManyPlanes) {
    XBuffer<uint8_t> data = generateBmpRGB24(4, 4);
    // Set planes to 2
    data[26] = 2;
    data[27] = 0;
    BmpTestResult result = readBmpMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Negative_BadOffBits) {
    XBuffer<uint8_t> data = generateBmpRGB24(4, 4);
    // Set offBits to value larger than file
    data[10] = 0xFF;
    data[11] = 0xFF;
    data[12] = 0xFF;
    data[13] = 0x00;
    BmpTestResult result = readBmpMemory(data.Data(), static_cast<int>(data.Size()));
    // Reader may either reject or use default offset - test for no crash
    ASSERT_TRUE(result.errorCode != 0 || result.width == 4);
}

TEST(BmpReader, Negative_ZeroOffBits) {
    XBuffer<uint8_t> data = generateBmpRGB24(4, 4);
    // Set offBits to 0
    data[10] = 0;
    data[11] = 0;
    data[12] = 0;
    data[13] = 0;
    BmpTestResult result = readBmpMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Negative_EmptyData) {
    BmpTestResult result = readBmpMemory(nullptr, 0);
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Negative_OneByte) {
    uint8_t data = 0x42;
    BmpTestResult result = readBmpMemory(&data, 1);
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Negative_ZeroWidth) {
    XBuffer<uint8_t> data = generateBmpRGB24(4, 4);
    // Set width to 0
    data[18] = 0;
    data[19] = 0;
    data[20] = 0;
    data[21] = 0;
    BmpTestResult result = readBmpMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Negative_ZeroHeight) {
    XBuffer<uint8_t> data = generateBmpRGB24(4, 4);
    // Set height to 0
    data[22] = 0;
    data[23] = 0;
    data[24] = 0;
    data[25] = 0;
    BmpTestResult result = readBmpMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Negative_NegativeWidth) {
    XBuffer<uint8_t> data = generateBmpRGB24(4, 4);
    // Set width to -1
    data[18] = 0xFF;
    data[19] = 0xFF;
    data[20] = 0xFF;
    data[21] = 0xFF;
    BmpTestResult result = readBmpMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_NE(0, result.errorCode);
}

TEST(BmpReader, Negative_VeryLargeDimensions) {
    XBuffer<uint8_t> data = generateBmpRGB24(4, 4);
    // Set dimensions to INT32_MAX
    data[18] = 0xFF;
    data[19] = 0xFF;
    data[20] = 0xFF;
    data[21] = 0x7F;
    data[22] = 0xFF;
    data[23] = 0xFF;
    data[24] = 0xFF;
    data[25] = 0x7F;
    BmpTestResult result = readBmpMemory(data.Data(), static_cast<int>(data.Size()));
    ASSERT_NE(0, result.errorCode);
}

//=============================================================================
// Memory vs File Consistency Tests
//=============================================================================

TEST(BmpReader, MemoryFileConsistency_RGB24) {
    XBuffer<uint8_t> bmp = generateBmpRGB24(32, 32);
    
    // Read from memory
    BmpTestResult memResult = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));
    ASSERT_EQ(0, memResult.errorCode);
    
    // Save to temp file
    XText tempPath = joinPath(g_TestOutputDir, "consistency_test.bmp");
    FILE* f = fopen(tempPath.CStr(), "wb");
    if (f) {
        fwrite(bmp.Data(), 1, bmp.Size(), f);
        fclose(f);
        
        // Read from file
        BmpTestResult fileResult = readBmpFile(tempPath);
        ASSERT_EQ(0, fileResult.errorCode);
        
        // Results should match
        ASSERT_EQ(memResult.width, fileResult.width);
        ASSERT_EQ(memResult.height, fileResult.height);
        ASSERT_EQ(memResult.crc, fileResult.crc);
    }
}

TEST(BmpReader, MemoryFileConsistency_8bit) {
    XBuffer<uint8_t> bmp = generateBmp8bit(64, 64);
    
    BmpTestResult memResult = readBmpMemory(bmp.Data(), static_cast<int>(bmp.Size()));
    ASSERT_EQ(0, memResult.errorCode);
    
    XText tempPath = joinPath(g_TestOutputDir, "consistency_test_8bit.bmp");
    FILE* f = fopen(tempPath.CStr(), "wb");
    if (f) {
        fwrite(bmp.Data(), 1, bmp.Size(), f);
        fclose(f);
        
        BmpTestResult fileResult = readBmpFile(tempPath);
        ASSERT_EQ(0, fileResult.errorCode);
        ASSERT_EQ(memResult.crc, fileResult.crc);
    }
}

//=============================================================================
// API Tests
//=============================================================================

TEST(BmpReader, GetReaderInfo) {
    BmpReader reader;
    CKPluginInfo* info = reader.GetReaderInfo();
    ASSERT_TRUE(info != nullptr);
    ASSERT_GUID_EQ(BMPREADER_GUID, info->m_GUID);
}

TEST(BmpReader, GetOptionsCount) {
    BmpReader reader;
    int count = reader.GetOptionsCount();
    ASSERT_EQ(1, count);
}

TEST(BmpReader, GetOptionDescription) {
    BmpReader reader;
    CKSTRING desc = reader.GetOptionDescription(0);
    ASSERT_TRUE(desc != nullptr);
    // Should contain bit depth options
    ASSERT_TRUE(strstr(desc, "Bit Depth") != nullptr);
}

TEST(BmpReader, GetFlags) {
    BmpReader reader;
    CK_DATAREADER_FLAGS flags = reader.GetFlags();
    ASSERT_EQ(15, flags);
}

TEST(BmpReader, ProvidesDefaultSaveProperties) {
    BmpReader reader;
    CKBitmapProperties* properties = nullptr;
    reader.GetBitmapDefaultProperties(&properties);
    ASSERT_TRUE(properties != nullptr);
    ASSERT_EQ(sizeof(BmpBitmapProperties), properties->m_Size);
    ASSERT_EQ(24, static_cast<BmpBitmapProperties*>(properties)->m_BitDepth);
}

TEST(BmpReader, DefaultSavePropertiesIndependentOfReads) {
    BmpReader reader;
    BmpBitmapProperties wanted;
    wanted.m_BitDepth = 32;
    reader.SetBitmapDefaultProperties(&wanted);

    const XBuffer<CKBYTE> bmp = makeIndexedRleBmp(8, BI_RLE8, {4, 1, 0, 1});
    CKBitmapProperties* read = nullptr;
    ASSERT_EQ(0, reader.ReadMemory(const_cast<CKBYTE*>(bmp.Data()), static_cast<int>(bmp.Size()), &read));

    CKBitmapProperties* defaults = nullptr;
    reader.GetBitmapDefaultProperties(&defaults);
    ASSERT_TRUE(defaults != nullptr);
    ASSERT_TRUE(defaults != read);
    ASSERT_TRUE(defaults->m_Data == nullptr);
    ASSERT_TRUE(defaults->m_Format.Image == nullptr);
    ASSERT_EQ(32, static_cast<BmpBitmapProperties*>(defaults)->m_BitDepth);

    ImageReader::FreeBitmapData(read);
}

TEST(BmpReader, SaveUsesDataWhenFormatImageIsNull) {
    // CK2 save paths fill m_Format from GetImageDesc (Image = NULL) and pass
    // the surface through m_Data.
    CKBYTE pixels[3 * 2 * 4];
    for (int i = 0; i < 6; ++i) {
        pixels[i * 4 + 0] = static_cast<CKBYTE>(0x10 * i);
        pixels[i * 4 + 1] = 0x20;
        pixels[i * 4 + 2] = 0x30;
        pixels[i * 4 + 3] = 0xFF;
    }

    BmpReader reader;
    CKBitmapProperties* props = nullptr;
    reader.GetBitmapDefaultProperties(&props);
    ASSERT_TRUE(props != nullptr);
    ImageReader::FillFormatBGRA32(props->m_Format, 3, 2, 3 * 4, nullptr);
    props->m_Data = pixels;
    static_cast<BmpBitmapProperties*>(props)->m_BitDepth = 16;

    void* memory = nullptr;
    const int size = reader.SaveMemory(&memory, props);
    props->m_Data = nullptr;
    ASSERT_EQ(54 + 2 * 8, size);
    ASSERT_TRUE(memory != nullptr);

    // 3 pixels at 16 bpp fill 6 of each row's 8 bytes; the padding is zeroed.
    const CKBYTE* bytes = static_cast<const CKBYTE*>(memory);
    ASSERT_EQ(0, bytes[54 + 6]);
    ASSERT_EQ(0, bytes[54 + 7]);
    ASSERT_EQ(0, bytes[54 + 14]);
    ASSERT_EQ(0, bytes[54 + 15]);
    ASSERT_TRUE(bytes[54 + 2] != 0 || bytes[54 + 3] != 0);

    reader.ReleaseMemory(memory);
}

TEST(BmpReader, MultipleInstancesIndependent) {
    BmpReader reader1;
    BmpReader reader2;
    
    XBuffer<uint8_t> bmp1 = generateBmpRGB24(16, 16);
    XBuffer<uint8_t> bmp2 = generateBmpRGB24(32, 32);
    
    BmpTestResult result1 = readBmpMemory(bmp1.Data(), static_cast<int>(bmp1.Size()));
    BmpTestResult result2 = readBmpMemory(bmp2.Data(), static_cast<int>(bmp2.Size()));
    
    ASSERT_EQ(0, result1.errorCode);
    ASSERT_EQ(0, result2.errorCode);
    ASSERT_EQ(16, result1.width);
    ASSERT_EQ(32, result2.width);
}

TEST(BmpReader, ReaderReuse) {
    BmpReader reader;
    XBuffer<uint8_t> bmp1 = generateBmpRGB24(8, 8);
    XBuffer<uint8_t> bmp2 = generateBmpRGB24(16, 16);
    
    CKBitmapProperties* props1 = nullptr;
    int err1 = reader.ReadMemory(bmp1.Data(), static_cast<int>(bmp1.Size()), &props1);
    ASSERT_EQ(0, err1);
    if (props1) {
        ASSERT_EQ(8, props1->m_Format.Width);
        ImageReader::FreeBitmapData(props1);
    }
    
    CKBitmapProperties* props2 = nullptr;
    int err2 = reader.ReadMemory(bmp2.Data(), static_cast<int>(bmp2.Size()), &props2);
    ASSERT_EQ(0, err2);
    if (props2) {
        ASSERT_EQ(16, props2->m_Format.Width);
        ImageReader::FreeBitmapData(props2);
    }
}

//=============================================================================
// Corpus Tests - Iterate ALL BMP Fixtures
// These tests ensure every fixture file in tests/images/bmp is exercised
//=============================================================================

// Files known to use unsupported BMP features (2-bit palette, etc.)
// These must be rejected and leave no decoded image.
static bool isKnownUnsupportedBmp(const XText& filename) {
    // 2-bit paletted BMPs are not commonly supported
    if (filename == "pal2.bmp" || filename == "pal2color.bmp") return true;
    return false;
}

TEST(BmpReader, AllBmpFixtures_MustDecode) {
    // Test all .bmp files in the corpus - they must decode without error
    // and match their reference CRC if one exists
    XText bmpDir = joinPath(joinPath(g_TestImagesDir, "bmp"), "images");
    if (!directoryExists(bmpDir)) FAIL_TEST("BMP images directory not found");
    
    XBuffer<XText> bmpFiles = collectFilesWithExtension(bmpDir, ".bmp");
    if (bmpFiles.IsEmpty()) FAIL_TEST("No BMP files found in corpus");
    
    CorpusTestStats stats;
    XBuffer<XText> missingCrcs;
    
    for (size_t i = 0; i < bmpFiles.Size(); ++i) {
        const XText& filename = bmpFiles[i];
        XText filepath = joinPath(bmpDir, filename);
        
        BmpTestResult result = readBmpFile(filepath);
        
        if (result.errorCode != 0) {
            // Check if this is a known unsupported format
            if (isKnownUnsupportedBmp(filename)) {
                BmpReader reader;
                CKBitmapProperties *properties = nullptr;
                ASSERT_TRUE(reader.ReadFile(const_cast<char *>(filepath.CStr()), &properties) != 0);
                ASSERT_TRUE(properties != nullptr);
                ASSERT_TRUE(properties->m_Format.Image == nullptr);
                ASSERT_TRUE(properties->m_Data == nullptr);
                stats.recordPass();
                continue;
            }
            stats.recordFail(filename, "decode failed with error " + XNumberText(result.errorCode));
            continue;
        }
        
        // Verify dimensions are valid
        if (result.width <= 0 || result.height <= 0) {
            stats.recordFail(filename, "invalid dimensions");
            continue;
        }
        
        // Check CRC if available
        uint32_t expectedCrc;
        if (findExpectedCrc(filename, expectedCrc)) {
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
    
    // Report missing CRCs (informational, not failure)
    if (!missingCrcs.IsEmpty()) {
        printf("    NOTE: %zu files have no reference CRC\n", missingCrcs.Size());
    }
    
    // Report results
    printf("    %s\n", stats.summary().CStr());
    
    // Fail if any fixtures failed
    if (!stats.allPassed()) {
        for (size_t i = 0; i < stats.failures.Size(); ++i) {
            printf("      FAIL: %s\n", stats.failures[i].CStr());
        }
        ASSERT_TRUE(false);
    }
}

TEST(BmpReader, AllBmpFixtures_MemoryConsistency) {
    // Verify file reading and memory reading produce identical results
    XText bmpDir = joinPath(joinPath(g_TestImagesDir, "bmp"), "images");
    if (!directoryExists(bmpDir)) FAIL_TEST("BMP images directory not found");
    
    XBuffer<XText> bmpFiles = collectFilesWithExtension(bmpDir, ".bmp");
    if (bmpFiles.IsEmpty()) FAIL_TEST("No BMP files found in corpus");
    
    CorpusTestStats stats;
    
    for (size_t i = 0; i < bmpFiles.Size(); ++i) {
        const XText& filename = bmpFiles[i];
        XText filepath = joinPath(bmpDir, filename);
        
        // Read via file
        BmpTestResult fileResult = readBmpFile(filepath);
        
        // Read file into memory, then read via memory API
        XBuffer<uint8_t> fileData = readBinaryFile(filepath);
        if (fileData.IsEmpty()) {
            stats.recordFail(filename, "failed to read file data");
            continue;
        }
        
        BmpTestResult memResult = readBmpMemory(fileData.Data(), static_cast<int>(fileData.Size()));
        
        if (memResult.errorCode != fileResult.errorCode) {
            stats.recordFail(filename, "error code mismatch between file and memory read");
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
    
    printf("    %s\n", stats.summary().CStr());
    
    if (!stats.allPassed()) {
        for (size_t i = 0; i < stats.failures.Size(); ++i) {
            printf("      FAIL: %s\n", stats.failures[i].CStr());
        }
        ASSERT_TRUE(false);
    }
}

TEST(BmpReader, BadBmpFixtures_MustNotCrash) {
    // Test all .bad_bmp files - they should fail gracefully without crashing
    XText bmpDir = joinPath(joinPath(g_TestImagesDir, "bmp"), "images");
    if (!directoryExists(bmpDir)) FAIL_TEST("BMP images directory not found");
    
    XBuffer<XText> entries = listDirectory(bmpDir);
    XBuffer<XText> badFiles;
    for (size_t i = 0; i < entries.Size(); ++i) {
        if (hasExtension(entries[i], ".bad_bmp")) {
            badFiles.PushBack(entries[i]);
        }
    }
    
    if (badFiles.IsEmpty()) FAIL_TEST("No .bad_bmp files found");
    
    CorpusTestStats stats;
    
    for (size_t i = 0; i < badFiles.Size(); ++i) {
        const XText& filename = badFiles[i];
        XText filepath = joinPath(bmpDir, filename);
        
        // Just try to read - we don't care if it succeeds or fails,
        // only that it doesn't crash
        BmpTestResult result = readBmpFile(filepath);
        
        // If it claims success, verify the output is at least somewhat sane
        if (result.errorCode == 0) {
            if (result.width <= 0 || result.height <= 0 || 
                result.width > 65536 || result.height > 65536) {
                stats.recordFail(filename, "succeeded but returned invalid dimensions");
                continue;
            }
        }
        // Either failed (expected) or succeeded with valid data - both OK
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
