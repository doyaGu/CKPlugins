#include "StbImageCodec.h"

#include "VxMutex.h"

#include <climits>
#include <cstring>

// Compile stb_image (JPEG + PNG) and stb_image_write once with internal linkage
// inside ImageReader.
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "stb_image.h"

#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "stb_image_write.h"

namespace
{

VxMutex g_PngWriteMutex;

void StbWriteToXArray(void *context, void *data, int size)
{
    if (!context || !data || size <= 0)
        return;

    XArray<CKBYTE> *buffer = static_cast<XArray<CKBYTE> *>(context);
    const int oldSize = buffer->Size();
    if (size > INT_MAX - oldSize)
        return;

    buffer->Expand(size);
    memcpy(buffer->Begin() + oldSize, data, (size_t)size);
}

} // namespace

CKBYTE *ImageReaderStbDecodeRGBA(const CKBYTE *data, int size, int *width, int *height, int *channels)
{
    if (!data || size <= 0 || !width || !height || !channels)
        return NULL;

    return static_cast<CKBYTE *>(stbi_load_from_memory(data, size, width, height, channels, 4));
}

void ImageReaderStbFree(CKBYTE *pixels)
{
    if (pixels)
        stbi_image_free(pixels);
}

CKBOOL ImageReaderStbEncodeJpg(const CKBYTE *pixels, int width, int height, int comp, int quality,
                               XArray<CKBYTE> &encoded)
{
    if (!pixels || width <= 0 || height <= 0 || comp <= 0)
        return FALSE;

    encoded.Resize(0);
    return stbi_write_jpg_to_func(StbWriteToXArray, &encoded, width, height, comp, pixels, quality) ? TRUE : FALSE;
}

CKBOOL ImageReaderStbEncodePng(const CKBYTE *pixels, int width, int height, int comp, int strideBytes,
                               int compressionLevel, int filterMethod, XArray<CKBYTE> &encoded)
{
    if (!pixels || width <= 0 || height <= 0 || comp <= 0 || strideBytes <= 0)
        return FALSE;

    encoded.Resize(0);

    VxMutexLock lock(g_PngWriteMutex);
    const int prevLevel = stbi_write_png_compression_level;
    const int prevFilter = stbi_write_force_png_filter;
    stbi_write_png_compression_level = compressionLevel;
    stbi_write_force_png_filter = filterMethod;
    const int ok = stbi_write_png_to_func(StbWriteToXArray, &encoded, width, height, comp, pixels, strideBytes);
    stbi_write_png_compression_level = prevLevel;
    stbi_write_force_png_filter = prevFilter;
    return ok ? TRUE : FALSE;
}
