#ifndef IMAGEREADER_STBIMAGECODEC_H
#define IMAGEREADER_STBIMAGECODEC_H

#include "CKTypes.h"
#include "XArray.h"

// Single translation unit wrapper around stb_image (JPEG + PNG decode) and
// stb_image_write (JPEG + PNG encode). Symbols stay private to ImageReader so
// static builds linking AVIReader never collide with its stb_image copy.

CKBYTE *ImageReaderStbDecodeRGBA(const CKBYTE *data, int size, int *width, int *height, int *channels);
void ImageReaderStbFree(CKBYTE *pixels);

CKBOOL ImageReaderStbEncodeJpg(const CKBYTE *pixels, int width, int height, int comp, int quality,
                               XArray<CKBYTE> &encoded);

CKBOOL ImageReaderStbEncodePng(const CKBYTE *pixels, int width, int height, int comp, int strideBytes,
                               int compressionLevel, int filterMethod, XArray<CKBYTE> &encoded);

#endif // IMAGEREADER_STBIMAGECODEC_H
