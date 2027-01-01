/**
 * @file PngReaderTests.cpp
 * @brief PNG format tests for CKImageReader
 */

#include "XBuffer.h"
#include "XText.h"
#include "TestFramework.h"
#include "PngReader.h"

#include <cstdio>
#include <cstring>

using namespace TestFramework;

#ifdef CK_LIB
#define CKGetPluginInfoCount CKGet_ImageReader_PluginInfoCount
#define CKGetPluginInfo      CKGet_ImageReader_PluginInfo
#define CKGetReader          CKGet_ImageReader_Reader
#endif

PLUGIN_EXPORT CKPluginInfo *CKGetPluginInfo(int index);
PLUGIN_EXPORT int CKGetPluginInfoCount();
PLUGIN_EXPORT CKDataReader *CKGetReader(int pos);

TEST(PngReader, PluginMetadataAndDefaults)
{
    ASSERT_EQ(READER_COUNT, CKGetPluginInfoCount());
    CKPluginInfo *info = CKGetPluginInfo(READER_INDEX_PNG);
    ASSERT_TRUE(info != NULL);
    ASSERT_GUID_EQ(PNGREADER_GUID, info->m_GUID);
    ASSERT_EQ((int)CKPLUGIN_BITMAP_READER, (int)info->m_Type);
    ASSERT_EQ(0, strcmp(info->m_Extension.m_Data, "Png"));
    ASSERT_EQ(0, strcmp(info->m_Description.CStr(), "Portable Network Graphics"));

    CKDataReader *raw = CKGetReader(READER_INDEX_PNG);
    ASSERT_TRUE(raw != NULL);
    ASSERT_TRUE(CKGetReader(READER_COUNT) == NULL);

    CKBitmapReader *reader = static_cast<CKBitmapReader *>(raw);
    ASSERT_EQ(15, (int)reader->GetFlags());
    ASSERT_EQ(4, reader->GetOptionsCount());
    ASSERT_EQ(0, strcmp(reader->GetOptionDescription(0),
                        "Enum:Compression Level:0 (No Compression)=0,1=1,2=2,3=3,4=4,5=5,6=6,7=7,8=8,9 (Max Compression)=9"));
    ASSERT_EQ(0, strcmp(reader->GetOptionDescription(1),
                        "Flags:Filter Method:None=0,Sub=1,Up=2,Average=4,Paeth=8"));
    ASSERT_EQ(0, strcmp(reader->GetOptionDescription(2),
                        "Enum:Bit Depth:1=1,2=2,4=4,8=8,24=24"));
    ASSERT_EQ(0, strcmp(reader->GetOptionDescription(3),
                        "Flags:Options:Grayscale=1,Alpha Channel=2"));

    CKBitmapProperties *def = NULL;
    reader->GetBitmapDefaultProperties(&def);
    ASSERT_TRUE(def != NULL);
    ASSERT_EQ((int)sizeof(PngBitmapProperties), def->m_Size);
    ASSERT_GUID_EQ(PNGREADER_GUID, def->m_ReaderGuid);
    ASSERT_FALSE(reader->IsAlphaSaved(def));

    PngBitmapProperties withAlpha(PNGREADER_GUID, "png");
    withAlpha.m_Options = PNG_OPTION_ALPHA;
    ASSERT_TRUE(reader->IsAlphaSaved(&withAlpha));
    withAlpha.m_Options = PNG_OPTION_GRAYSCALE | PNG_OPTION_ALPHA;
    ASSERT_TRUE(reader->IsAlphaSaved(&withAlpha));
    withAlpha.m_Options = PNG_OPTION_GRAYSCALE;
    ASSERT_FALSE(reader->IsAlphaSaved(&withAlpha));

    reader->Release();
}

TEST(PngReader, LosslessRoundTripRgbRgbaAndGrayAlpha)
{
    PngReader reader;
    CKBYTE pixels[8] = {
        0x11, 0x22, 0x33, 0x80,
        0x44, 0x55, 0x66, 0x40,
    };

    // RGBA lossless round-trip
    PngBitmapProperties props(PNGREADER_GUID, "png");
    props.m_Options = PNG_OPTION_ALPHA;
    ImageReader::FillFormatBGRA32(props.m_Format, 2, 1, 8, pixels);
    props.m_Data = pixels;

    void *encoded = NULL;
    const int encodedSize = reader.SaveMemory(&encoded, &props);
    ASSERT_TRUE(encodedSize > 0 && encoded != NULL);

    CKBitmapProperties *decoded = NULL;
    ASSERT_EQ(0, reader.ReadMemory(encoded, encodedSize, &decoded));
    ASSERT_TRUE(decoded != NULL && decoded->m_Data != NULL);
    ASSERT_EQ(2, decoded->m_Format.Width);
    ASSERT_EQ(1, decoded->m_Format.Height);
    ASSERT_EQ(0, memcmp(decoded->m_Data, pixels, sizeof(pixels)));

    // SaveFile / ReadFile round-trip
    XText outPath = joinPath(g_TestOutputDir, "png_roundtrip_test.png");
    ASSERT_EQ(encodedSize, reader.SaveFile(const_cast<char *>(outPath.CStr()), &props));
    ASSERT_EQ(0, reader.ReadFile(const_cast<char *>(outPath.CStr()), &decoded));
    ASSERT_TRUE(decoded != NULL && decoded->m_Data != NULL);
    ASSERT_EQ(0, memcmp(decoded->m_Data, pixels, sizeof(pixels)));
    remove(outPath.CStr());
    reader.ReleaseMemory(encoded);

    // Default RGB (no alpha flag -> alpha becomes 0xFF)
    props.m_Options = 0;
    encoded = NULL;
    const int rgbSize = reader.SaveMemory(&encoded, &props);
    ASSERT_TRUE(rgbSize > 0 && encoded != NULL);
    ASSERT_EQ(0, reader.ReadMemory(encoded, rgbSize, &decoded));
    const CKBYTE expectedRgb[8] = {
        0x11, 0x22, 0x33, 0xFF,
        0x44, 0x55, 0x66, 0xFF,
    };
    ASSERT_EQ(0, memcmp(decoded->m_Data, expectedRgb, sizeof(expectedRgb)));
    reader.ReleaseMemory(encoded);

    // Grayscale + Alpha
    props.m_Options = PNG_OPTION_GRAYSCALE | PNG_OPTION_ALPHA;
    encoded = NULL;
    const int grayAlphaSize = reader.SaveMemory(&encoded, &props);
    ASSERT_TRUE(grayAlphaSize > 0 && encoded != NULL);
    ASSERT_EQ(0, reader.ReadMemory(encoded, grayAlphaSize, &decoded));
    const CKBYTE *gapx = static_cast<const CKBYTE *>(decoded->m_Data);
    ASSERT_EQ(gapx[0], gapx[1]);
    ASSERT_EQ(gapx[1], gapx[2]);
    ASSERT_EQ(0x80, (int)gapx[3]);
    ASSERT_EQ(gapx[4], gapx[5]);
    ASSERT_EQ(gapx[5], gapx[6]);
    ASSERT_EQ(0x40, (int)gapx[7]);
    reader.ReleaseMemory(encoded);
}

TEST(PngReader, ErrorHandlingPreservesPreviousImage)
{
    PngReader reader;
    CKBYTE pixels[8] = {
        0x11, 0x22, 0x33, 0xFF,
        0x44, 0x55, 0x66, 0xFF,
    };

    PngBitmapProperties props(PNGREADER_GUID, "png");
    ImageReader::FillFormatBGRA32(props.m_Format, 2, 1, 8, pixels);
    props.m_Data = pixels;

    void *encoded = NULL;
    const int encodedSize = reader.SaveMemory(&encoded, &props);
    ASSERT_TRUE(encodedSize > 0 && encoded != NULL);

    CKBitmapProperties *decoded = NULL;
    ASSERT_EQ(0, reader.ReadMemory(encoded, encodedSize, &decoded));
    void *prevData = decoded->m_Data;
    ASSERT_TRUE(prevData != NULL);

    CKBYTE jpgSig[8] = {0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 'J', 'F'};
    ASSERT_EQ(CKBITMAPERROR_UNSUPPORTEDFILE, reader.ReadMemory(jpgSig, sizeof(jpgSig), &decoded));
    ASSERT_EQ(prevData, decoded->m_Data);

    ASSERT_EQ(CKBITMAPERROR_FILECORRUPTED, reader.ReadMemory(jpgSig, 4, &decoded));
    ASSERT_EQ(prevData, decoded->m_Data);

    ASSERT_EQ(CKBITMAPERROR_READERROR,
              reader.ReadFile(const_cast<char *>("nonexistent_nemo2_png_file.png"), &decoded));
    ASSERT_EQ(prevData, decoded->m_Data);

    reader.ReleaseMemory(encoded);
}

TEST(PngReader, CorpusSamplesDecodeCleanly)
{
    XText pngDir = joinPath(g_TestImagesDir, "png");
    XBuffer<XText> dirs;
    dirs.PushBack(pngDir);
    dirs.PushBack(joinPath(pngDir, "interlaced"));
    dirs.PushBack(joinPath(pngDir, "transparency"));

    int decodedCount = 0;
    for (size_t d = 0; d < dirs.Size(); ++d)
    {
        XBuffer<XText> files = collectFilesWithExtension(dirs[d], ".png");
        for (size_t i = 0; i < files.Size(); ++i)
        {
            XText fullPath = joinPath(dirs[d], files[i]);
            PngReader reader;
            CKBitmapProperties *props = NULL;
            const int err = reader.ReadFile(const_cast<char *>(fullPath.CStr()), &props);
            ASSERT_EQ(0, err);
            ASSERT_TRUE(props != NULL && props->m_Data != NULL);
            ASSERT_TRUE(props->m_Format.Width > 0 && props->m_Format.Height > 0);
            ASSERT_EQ(32, props->m_Format.BitsPerPixel);
            ASSERT_EQ(props->m_Format.Width * 4, props->m_Format.BytesPerLine);
            ++decodedCount;
        }
    }
    ASSERT_TRUE(decodedCount > 0);
}
