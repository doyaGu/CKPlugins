#ifndef PNGREADER_H
#define PNGREADER_H

#include "ImageReader.h"

// PNG Reader GUID (matches Virtools 2.1 PngLoader.dll)
#define PNGREADER_GUID CKGUID(0x02D45C7B, 0x4AAC16EC)

class PngReader : public ImageReader
{
public:
    PngReader();
    virtual ~PngReader();

    virtual CKPluginInfo *GetReaderInfo();
    virtual int GetOptionsCount();
    virtual CKSTRING GetOptionDescription(int i);
    virtual CKBOOL IsAlphaSaved(CKBitmapProperties *bp);

    virtual int ReadFile(CKSTRING filename, CKBitmapProperties **bp);
    virtual int ReadMemory(void *memory, int size, CKBitmapProperties **bp);
    virtual int SaveFile(CKSTRING filename, CKBitmapProperties *bp);
    virtual int SaveMemory(void **memory, CKBitmapProperties *bp);
    virtual void GetBitmapDefaultProperties(CKBitmapProperties **bp);
    virtual void SetBitmapDefaultProperties(CKBitmapProperties *bp);

private:
    int EncodeToBuffer(CKBitmapProperties *bp, XArray<CKBYTE> &encoded);

    PngBitmapProperties m_Properties;
    PngBitmapProperties m_DefaultProperties;
};

#endif // PNGREADER_H
