#include "JpgReader.h"

#include "StbImageCodec.h"

#include <cstdio>
#include <math.h>

namespace
{

int ClampJpegQuality(float compressionLevel)
{
    if (compressionLevel != compressionLevel)
        return 75;
    const float scaled = (compressionLevel > 1.0f && compressionLevel <= 100.0f)
                             ? compressionLevel
                             : (compressionLevel * 100.0f);
    int quality = (int)floor((double)scaled + 0.5);
    if (quality < 1)
        quality = 1;
    else if (quality > 100)
        quality = 100;
    return quality;
}

} // namespace

//=============================================================================
// JpgReader Implementation
//=============================================================================

JpgReader::JpgReader() : ImageReader()
{
    m_Properties.Init(JPGREADER_GUID, "jpg");
    m_DefaultProperties.Init(JPGREADER_GUID, "jpg");
}

JpgReader::~JpgReader()
{
    FreeBitmapData(&m_Properties);
}

CKPluginInfo *JpgReader::GetReaderInfo()
{
    return &g_PluginInfo[READER_INDEX_JPG];
}

int JpgReader::GetOptionsCount()
{
    return 3;
}

CKSTRING JpgReader::GetOptionDescription(int i)
{
    switch (i)
    {
    case 0:
        return "Percentage:Compression Level";
    case 1:
        return "Percentage:Smoothing";
    case 2:
        return "Flags:Options:Optimize=1,Grayscale=2,BaseLine=4";
    default:
        return "";
    }
}

CKBOOL JpgReader::IsAlphaSaved(CKBitmapProperties * /*bp*/)
{
    return FALSE;
}

void JpgReader::GetBitmapDefaultProperties(CKBitmapProperties **bp)
{
    if (bp)
        *bp = &m_DefaultProperties;
}

void JpgReader::SetBitmapDefaultProperties(CKBitmapProperties *bp)
{
    if (bp && bp->m_Size >= (int)sizeof(JpgBitmapProperties))
    {
        const JpgBitmapProperties *src = static_cast<const JpgBitmapProperties *>(bp);
        m_DefaultProperties.m_CompressionLevel = src->m_CompressionLevel;
        m_DefaultProperties.m_Smoothing = src->m_Smoothing;
        m_DefaultProperties.m_Options = src->m_Options;
    }
}

int JpgReader::ReadFile(CKSTRING filename, CKBitmapProperties **bp)
{
    if (!filename || !bp)
        return CKBITMAPERROR_GENERIC;

    *bp = &m_Properties;

    FILE *fp = fopen(filename, "rb");
    if (!fp)
        return CKBITMAPERROR_READERROR;

    if (fseek(fp, 0, SEEK_END) != 0)
    {
        fclose(fp);
        return CKBITMAPERROR_READERROR;
    }
    const long fileSize = ftell(fp);
    if (fileSize <= 0 || fileSize > INT_MAX)
    {
        fclose(fp);
        return (fileSize == 0) ? CKBITMAPERROR_FILECORRUPTED : CKBITMAPERROR_READERROR;
    }
    if (fseek(fp, 0, SEEK_SET) != 0)
    {
        fclose(fp);
        return CKBITMAPERROR_READERROR;
    }

    XArray<CKBYTE> fileData;
    fileData.Resize((int)fileSize);
    if (fread(fileData.Begin(), 1, (size_t)fileSize, fp) != (size_t)fileSize)
    {
        fclose(fp);
        return CKBITMAPERROR_READERROR;
    }
    fclose(fp);

    return ReadMemory(fileData.Begin(), fileData.Size(), bp);
}

int JpgReader::ReadMemory(void *memory, int size, CKBitmapProperties **bp)
{
    if (!bp)
        return CKBITMAPERROR_GENERIC;

    *bp = &m_Properties;

    if (!memory || size < 2)
        return CKBITMAPERROR_FILECORRUPTED;

    const CKBYTE *bytes = static_cast<const CKBYTE *>(memory);
    if (bytes[0] != 0xFF || bytes[1] != 0xD8)
        return CKBITMAPERROR_UNSUPPORTEDFILE;

    int width = 0;
    int height = 0;
    int channels = 0;
    CKBYTE *decoded = ImageReaderStbDecodeRGBA(bytes, size, &width, &height, &channels);
    if (!decoded || width <= 0 || height <= 0)
    {
        ImageReaderStbFree(decoded);
        return CKBITMAPERROR_FILECORRUPTED;
    }

    const uint64_t stride64 = (uint64_t)width * 4ULL;
    const uint64_t total64 = stride64 * (uint64_t)height;
    if (stride64 > (uint64_t)INT_MAX || total64 > (uint64_t)SIZE_MAX)
    {
        ImageReaderStbFree(decoded);
        return CKBITMAPERROR_FILECORRUPTED;
    }

    CKBYTE *dst = new CKBYTE[(size_t)total64];
    if (!dst)
    {
        ImageReaderStbFree(decoded);
        return CKBITMAPERROR_GENERIC;
    }

    // Swizzle RGBA -> BGRA32 (matching Virtools R/G/B/A masks)
    const size_t pixelCount = (size_t)width * (size_t)height;
    for (size_t i = 0; i < pixelCount; ++i)
    {
        const size_t off = i * 4;
        dst[off + 0] = decoded[off + 2];
        dst[off + 1] = decoded[off + 1];
        dst[off + 2] = decoded[off + 0];
        dst[off + 3] = 0xFF;
    }
    ImageReaderStbFree(decoded);

    FreeBitmapData(&m_Properties);
    FillFormatBGRA32(m_Properties.m_Format, width, height, (int)stride64, dst);
    m_Properties.m_Data = dst;
    return 0;
}

int JpgReader::EncodeToBuffer(CKBitmapProperties *bp, XArray<CKBYTE> &encoded)
{
    if (!bp || bp->m_Format.Width <= 0 || bp->m_Format.Height <= 0)
        return 0;

    float compressionLevel = m_DefaultProperties.m_CompressionLevel;
    CKDWORD options = m_DefaultProperties.m_Options;
    if (bp->m_Size >= (int)sizeof(JpgBitmapProperties))
    {
        const JpgBitmapProperties *jpgProps = static_cast<const JpgBitmapProperties *>(bp);
        compressionLevel = jpgProps->m_CompressionLevel;
        options = jpgProps->m_Options;
    }

    XArray<CKBYTE> converted;
    CKDWORD srcStride = 0;
    CKBYTE *srcPixels = GetSavePixels(bp, converted, srcStride);
    if (!srcPixels)
        return 0;

    const int width = bp->m_Format.Width;
    const int height = bp->m_Format.Height;
    const CKBOOL grayscale = (options & JPG_OPTION_GRAYSCALE) ? TRUE : FALSE;
    const int comp = grayscale ? 1 : 3;

    const uint64_t packedSize64 = (uint64_t)width * (uint64_t)height * (uint64_t)comp;
    if (packedSize64 > (uint64_t)INT_MAX)
        return 0;

    XArray<CKBYTE> packed;
    packed.Resize((int)packedSize64);
    CKBYTE *dst = packed.Begin();

    for (int y = 0; y < height; ++y)
    {
        const CKBYTE *srcRow = srcPixels + (size_t)y * srcStride;
        if (grayscale)
        {
            CKBYTE *dstRow = dst + (size_t)y * (size_t)width;
            for (int x = 0; x < width; ++x)
            {
                dstRow[x] = ToGray(srcRow[x * 4 + 0], srcRow[x * 4 + 1], srcRow[x * 4 + 2]);
            }
        }
        else
        {
            CKBYTE *dstRow = dst + (size_t)y * (size_t)width * 3;
            for (int x = 0; x < width; ++x)
            {
                dstRow[x * 3 + 0] = srcRow[x * 4 + 2];
                dstRow[x * 3 + 1] = srcRow[x * 4 + 1];
                dstRow[x * 3 + 2] = srcRow[x * 4 + 0];
            }
        }
    }

    const int quality = ClampJpegQuality(compressionLevel);
    if (!ImageReaderStbEncodeJpg(packed.Begin(), width, height, comp, quality, encoded))
        return 0;

    return encoded.Size();
}

int JpgReader::SaveFile(CKSTRING filename, CKBitmapProperties *bp)
{
    if (!filename || !bp)
        return 0;

    XArray<CKBYTE> encoded;
    const int encodedSize = EncodeToBuffer(bp, encoded);
    if (encodedSize <= 0)
        return 0;

    FILE *fp = fopen(filename, "wb");
    if (!fp)
        return 0;

    const size_t written = fwrite(encoded.Begin(), 1, (size_t)encodedSize, fp);
    const int closed = fclose(fp);
    if (written != (size_t)encodedSize || closed != 0)
        return 0;

    return encodedSize;
}

int JpgReader::SaveMemory(void **memory, CKBitmapProperties *bp)
{
    if (!memory || !bp)
        return 0;

    *memory = NULL;
    XArray<CKBYTE> encoded;
    const int encodedSize = EncodeToBuffer(bp, encoded);
    if (encodedSize <= 0)
        return 0;

    CKBYTE *buffer = new CKBYTE[encodedSize];
    if (!buffer)
        return 0;

    memcpy(buffer, encoded.Begin(), (size_t)encodedSize);
    *memory = buffer;
    return encodedSize;
}
