/**
 * @file JpgReaderTests.cpp
 * @brief JPEG format tests for CKImageReader
 */

#include "XBuffer.h"
#include "XText.h"
#include "TestFramework.h"
#include "JpgReader.h"

#include <cstdlib>
#include <cstring>
#include <math.h>

using namespace TestFramework;

#ifdef CK_LIB
#define CKGetPluginInfoCount CKGet_ImageReader_PluginInfoCount
#define CKGetPluginInfo      CKGet_ImageReader_PluginInfo
#define CKGetReader          CKGet_ImageReader_Reader
#endif

PLUGIN_EXPORT CKPluginInfo *CKGetPluginInfo(int index);
PLUGIN_EXPORT int CKGetPluginInfoCount();
PLUGIN_EXPORT CKDataReader *CKGetReader(int pos);

TEST(JpgReader, PluginMetadataAndDefaults)
{
    ASSERT_EQ(READER_COUNT, CKGetPluginInfoCount());
    CKPluginInfo *info = CKGetPluginInfo(READER_INDEX_JPG);
    ASSERT_TRUE(info != NULL);
    ASSERT_GUID_EQ(JPGREADER_GUID, info->m_GUID);
    ASSERT_EQ((int)CKPLUGIN_BITMAP_READER, (int)info->m_Type);
    ASSERT_EQ(0, strcmp(info->m_Extension.m_Data, "Jpg"));
    ASSERT_EQ(0, strcmp(info->m_Description.CStr(), "Joint Photographic Experts Group"));

    CKDataReader *raw = CKGetReader(READER_INDEX_JPG);
    ASSERT_TRUE(raw != NULL);
    CKBitmapReader *reader = static_cast<CKBitmapReader *>(raw);
    ASSERT_EQ(15, (int)reader->GetFlags());
    ASSERT_EQ(3, reader->GetOptionsCount());
    ASSERT_EQ(0, strcmp(reader->GetOptionDescription(0), "Percentage:Compression Level"));
    ASSERT_EQ(0, strcmp(reader->GetOptionDescription(1), "Percentage:Smoothing"));
    ASSERT_EQ(0, strcmp(reader->GetOptionDescription(2), "Flags:Options:Optimize=1,Grayscale=2,BaseLine=4"));

    CKBitmapProperties *def = NULL;
    reader->GetBitmapDefaultProperties(&def);
    ASSERT_TRUE(def != NULL);
    ASSERT_EQ((int)sizeof(JpgBitmapProperties), def->m_Size);
    ASSERT_GUID_EQ(JPGREADER_GUID, def->m_ReaderGuid);
    ASSERT_FALSE(reader->IsAlphaSaved(def));

    const JpgBitmapProperties *jdef = static_cast<const JpgBitmapProperties *>(def);
    ASSERT_TRUE(fabs((double)jdef->m_CompressionLevel - 0.75) < 1e-6);
    ASSERT_EQ((CKDWORD)(JPG_OPTION_OPTIMIZE | JPG_OPTION_BASELINE), jdef->m_Options);

    reader->Release();
}

TEST(JpgReader, SaveAndLoadRoundTrip)
{
    JpgReader reader;
    const int w = 16;
    const int h = 16;
    XBuffer<CKBYTE> bgra((size_t)(w * h * 4), 0);
    for (int y = 0; y < h; ++y)
    {
        for (int x = 0; x < w; ++x)
        {
            const size_t off = ((size_t)y * (size_t)w + (size_t)x) * 4;
            bgra[off + 0] = 32;  // B
            bgra[off + 1] = 192; // G
            bgra[off + 2] = 224; // R
            bgra[off + 3] = 255; // A
        }
    }

    JpgBitmapProperties props(JPGREADER_GUID, "jpg");
    props.m_CompressionLevel = 0.95f;
    ImageReader::FillFormatBGRA32(props.m_Format, w, h, w * 4, bgra.Data());
    props.m_Data = bgra.Data();

    void *encoded = NULL;
    const int encodedSize = reader.SaveMemory(&encoded, &props);
    ASSERT_TRUE(encodedSize > 0 && encoded != NULL);

    CKBitmapProperties *decoded = NULL;
    ASSERT_EQ(0, reader.ReadMemory(encoded, encodedSize, &decoded));
    ASSERT_TRUE(decoded != NULL && decoded->m_Data != NULL);
    ASSERT_EQ(w, decoded->m_Format.Width);
    ASSERT_EQ(h, decoded->m_Format.Height);
    ASSERT_EQ(32, decoded->m_Format.BitsPerPixel);

    const CKBYTE *px = static_cast<const CKBYTE *>(decoded->m_Data);
    ASSERT_TRUE(abs((int)px[0] - 32) <= 10);
    ASSERT_TRUE(abs((int)px[1] - 192) <= 10);
    ASSERT_TRUE(abs((int)px[2] - 224) <= 10);
    ASSERT_EQ(255, (int)px[3]);

    // SaveFile / ReadFile round-trip
    XText outPath = joinPath(g_TestOutputDir, "jpg_roundtrip_test.jpg");
    ASSERT_EQ(encodedSize, reader.SaveFile(const_cast<char *>(outPath.CStr()), &props));
    ASSERT_EQ(0, reader.ReadFile(const_cast<char *>(outPath.CStr()), &decoded));
    ASSERT_TRUE(decoded != NULL && decoded->m_Data != NULL);
    ASSERT_EQ(w, decoded->m_Format.Width);
    ASSERT_EQ(h, decoded->m_Format.Height);
    remove(outPath.CStr());

    // Grayscale option
    props.m_Options = JPG_OPTION_GRAYSCALE;
    void *grayBuf = NULL;
    const int graySize = reader.SaveMemory(&grayBuf, &props);
    ASSERT_TRUE(graySize > 0 && grayBuf != NULL);
    ASSERT_EQ(0, reader.ReadMemory(grayBuf, graySize, &decoded));
    const CKBYTE *gpx = static_cast<const CKBYTE *>(decoded->m_Data);
    ASSERT_EQ(gpx[0], gpx[1]);
    ASSERT_EQ(gpx[1], gpx[2]);
    ASSERT_EQ(255, (int)gpx[3]);

    reader.ReleaseMemory(grayBuf);
    reader.ReleaseMemory(encoded);
}

TEST(JpgReader, ErrorHandlingPreservesPreviousImage)
{
    JpgReader reader;
    CKBYTE bgra[4 * 4] = {
        32, 192, 224, 255,
        32, 192, 224, 255,
        32, 192, 224, 255,
        32, 192, 224, 255,
    };

    JpgBitmapProperties props(JPGREADER_GUID, "jpg");
    ImageReader::FillFormatBGRA32(props.m_Format, 2, 2, 8, bgra);
    props.m_Data = bgra;

    void *encoded = NULL;
    const int encodedSize = reader.SaveMemory(&encoded, &props);
    ASSERT_TRUE(encodedSize > 0 && encoded != NULL);

    CKBitmapProperties *decoded = NULL;
    ASSERT_EQ(0, reader.ReadMemory(encoded, encodedSize, &decoded));
    void *prevData = decoded->m_Data;
    ASSERT_TRUE(prevData != NULL);

    CKBYTE pngSig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    ASSERT_EQ(CKBITMAPERROR_UNSUPPORTEDFILE, reader.ReadMemory(pngSig, sizeof(pngSig), &decoded));
    ASSERT_EQ(prevData, decoded->m_Data);

    ASSERT_EQ(CKBITMAPERROR_FILECORRUPTED, reader.ReadMemory(pngSig, 1, &decoded));
    ASSERT_EQ(prevData, decoded->m_Data);

    ASSERT_EQ(CKBITMAPERROR_READERROR,
              reader.ReadFile(const_cast<char *>("nonexistent_nemo2_jpg_file.jpg"), &decoded));
    ASSERT_EQ(prevData, decoded->m_Data);

    reader.ReleaseMemory(encoded);
}

TEST(JpgReader, CorpusSamplesDecodeCleanly)
{
    XText jpgDir = joinPath(g_TestImagesDir, "jpg");
    XText progressiveDir = joinPath(jpgDir, "progressive");
    XBuffer<XText> dirs;
    dirs.PushBack(jpgDir);
    dirs.PushBack(progressiveDir);

    int decodedCount = 0;
    for (size_t d = 0; d < dirs.Size(); ++d)
    {
        XBuffer<XText> files = collectFilesWithExtension(dirs[d], ".jpg");
        for (size_t i = 0; i < files.Size(); ++i)
        {
            XText fullPath = joinPath(dirs[d], files[i]);
            JpgReader reader;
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
