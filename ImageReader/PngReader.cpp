#include "PngReader.h"

#include "StbImageCodec.h"

#include <cstdio>

namespace
{

int MapPngFilter(CKDWORD filterMethod)
{
    switch (filterMethod)
    {
    case PNG_FILTER_NONE:
        return 0;
    case PNG_FILTER_SUB:
        return 1;
    case PNG_FILTER_UP:
        return 2;
    case PNG_FILTER_AVERAGE:
        return 3;
    case PNG_FILTER_PAETH:
        return 4;
    default:
        return -1; // Auto-select best filter per scanline when multiple flags are combined
    }
}

} // namespace

//=============================================================================
// PngReader Implementation
//=============================================================================

PngReader::PngReader() : ImageReader()
{
    m_Properties.Init(PNGREADER_GUID, "png");
    m_DefaultProperties.Init(PNGREADER_GUID, "png");
}

PngReader::~PngReader()
{
    FreeBitmapData(&m_Properties);
}

CKPluginInfo *PngReader::GetReaderInfo()
{
    return &g_PluginInfo[READER_INDEX_PNG];
}

int PngReader::GetOptionsCount()
{
    return 4;
}

CKSTRING PngReader::GetOptionDescription(int i)
{
    switch (i)
    {
    case 0:
        return "Enum:Compression Level:0 (No Compression)=0,1=1,2=2,3=3,4=4,5=5,6=6,7=7,8=8,9 (Max Compression)=9";
    case 1:
        return "Flags:Filter Method:None=0,Sub=1,Up=2,Average=4,Paeth=8";
    case 2:
        return "Enum:Bit Depth:1=1,2=2,4=4,8=8,24=24";
    case 3:
        return "Flags:Options:Grayscale=1,Alpha Channel=2";
    default:
        return "";
    }
}

CKBOOL PngReader::IsAlphaSaved(CKBitmapProperties *bp)
{
    if (!bp || bp->m_Size < (int)sizeof(PngBitmapProperties))
        return FALSE;
    return (static_cast<PngBitmapProperties *>(bp)->m_Options & PNG_OPTION_ALPHA) ? TRUE : FALSE;
}

void PngReader::GetBitmapDefaultProperties(CKBitmapProperties **bp)
{
    if (bp)
        *bp = &m_DefaultProperties;
}

void PngReader::SetBitmapDefaultProperties(CKBitmapProperties *bp)
{
    if (bp && bp->m_Size >= (int)sizeof(PngBitmapProperties))
    {
        const PngBitmapProperties *src = static_cast<const PngBitmapProperties *>(bp);
        m_DefaultProperties.m_CompressionLevel = src->m_CompressionLevel;
        m_DefaultProperties.m_FilterMethod = src->m_FilterMethod;
        m_DefaultProperties.m_BitDepth = src->m_BitDepth;
        m_DefaultProperties.m_Options = src->m_Options;
        m_DefaultProperties.m_Reserved = src->m_Reserved;
    }
}

int PngReader::ReadFile(CKSTRING filename, CKBitmapProperties **bp)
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

int PngReader::ReadMemory(void *memory, int size, CKBitmapProperties **bp)
{
    if (!bp)
        return CKBITMAPERROR_GENERIC;

    *bp = &m_Properties;

    if (!memory || size < 8)
        return CKBITMAPERROR_FILECORRUPTED;

    static const CKBYTE kPngSignature[8] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
    const CKBYTE *bytes = static_cast<const CKBYTE *>(memory);
    if (memcmp(bytes, kPngSignature, sizeof(kPngSignature)) != 0)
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

    // Swizzle RGBA -> BGRA32 preserving alpha (matching Virtools R/G/B/A masks)
    const size_t pixelCount = (size_t)width * (size_t)height;
    for (size_t i = 0; i < pixelCount; ++i)
    {
        const size_t off = i * 4;
        dst[off + 0] = decoded[off + 2];
        dst[off + 1] = decoded[off + 1];
        dst[off + 2] = decoded[off + 0];
        dst[off + 3] = decoded[off + 3];
    }
    ImageReaderStbFree(decoded);

    FreeBitmapData(&m_Properties);
    FillFormatBGRA32(m_Properties.m_Format, width, height, (int)stride64, dst);
    m_Properties.m_Data = dst;
    return 0;
}

int PngReader::EncodeToBuffer(CKBitmapProperties *bp, XArray<CKBYTE> &encoded)
{
    if (!bp || bp->m_Format.Width <= 0 || bp->m_Format.Height <= 0)
        return 0;

    CKDWORD compressionLevel = m_DefaultProperties.m_CompressionLevel;
    CKDWORD filterMethod = m_DefaultProperties.m_FilterMethod;
    CKDWORD options = m_DefaultProperties.m_Options;
    if (bp->m_Size >= (int)sizeof(PngBitmapProperties))
    {
        const PngBitmapProperties *pngProps = static_cast<const PngBitmapProperties *>(bp);
        compressionLevel = pngProps->m_CompressionLevel;
        filterMethod = pngProps->m_FilterMethod;
        options = pngProps->m_Options;
    }

    XArray<CKBYTE> converted;
    CKDWORD srcStride = 0;
    CKBYTE *srcPixels = GetSavePixels(bp, converted, srcStride);
    if (!srcPixels)
        return 0;

    const int width = bp->m_Format.Width;
    const int height = bp->m_Format.Height;
    const CKBOOL grayscale = (options & PNG_OPTION_GRAYSCALE) ? TRUE : FALSE;
    const CKBOOL saveAlpha = (options & PNG_OPTION_ALPHA) ? TRUE : FALSE;
    const int comp = grayscale ? (saveAlpha ? 2 : 1) : (saveAlpha ? 4 : 3);

    const uint64_t rowBytes64 = (uint64_t)width * (uint64_t)comp;
    const uint64_t packedSize64 = rowBytes64 * (uint64_t)height;
    if (rowBytes64 > (uint64_t)INT_MAX || packedSize64 > (uint64_t)INT_MAX)
        return 0;

    XArray<CKBYTE> packed;
    packed.Resize((int)packedSize64);
    CKBYTE *dst = packed.Begin();

    for (int y = 0; y < height; ++y)
    {
        const CKBYTE *srcRow = srcPixels + (size_t)y * srcStride;
        CKBYTE *dstRow = dst + (size_t)y * (size_t)rowBytes64;

        if (grayscale && !saveAlpha)
        {
            for (int x = 0; x < width; ++x)
            {
                dstRow[x] = ToGray(srcRow[x * 4 + 0], srcRow[x * 4 + 1], srcRow[x * 4 + 2]);
            }
        }
        else if (grayscale && saveAlpha)
        {
            for (int x = 0; x < width; ++x)
            {
                dstRow[x * 2 + 0] = ToGray(srcRow[x * 4 + 0], srcRow[x * 4 + 1], srcRow[x * 4 + 2]);
                dstRow[x * 2 + 1] = srcRow[x * 4 + 3];
            }
        }
        else if (!saveAlpha)
        {
            for (int x = 0; x < width; ++x)
            {
                dstRow[x * 3 + 0] = srcRow[x * 4 + 2];
                dstRow[x * 3 + 1] = srcRow[x * 4 + 1];
                dstRow[x * 3 + 2] = srcRow[x * 4 + 0];
            }
        }
        else
        {
            for (int x = 0; x < width; ++x)
            {
                dstRow[x * 4 + 0] = srcRow[x * 4 + 2];
                dstRow[x * 4 + 1] = srcRow[x * 4 + 1];
                dstRow[x * 4 + 2] = srcRow[x * 4 + 0];
                dstRow[x * 4 + 3] = srcRow[x * 4 + 3];
            }
        }
    }

    int level = (int)compressionLevel;
    if (level < 0)
        level = 0;
    else if (level > 9)
        level = 9;

    if (!ImageReaderStbEncodePng(packed.Begin(), width, height, comp, (int)rowBytes64,
                                 level, MapPngFilter(filterMethod), encoded))
        return 0;

    return encoded.Size();
}

int PngReader::SaveFile(CKSTRING filename, CKBitmapProperties *bp)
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

int PngReader::SaveMemory(void **memory, CKBitmapProperties *bp)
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
