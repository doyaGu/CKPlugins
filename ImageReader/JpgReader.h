#ifndef JPGREADER_H
#define JPGREADER_H

#include "ImageReader.h"

// JPEG Reader GUID (matches Virtools 2.1 JpgLoader.dll)
#define JPGREADER_GUID CKGUID(0x4AE51AC4, 0x04587D76)

class JpgReader : public ImageReader
{
public:
    JpgReader();
    virtual ~JpgReader();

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

    JpgBitmapProperties m_Properties;
    JpgBitmapProperties m_DefaultProperties;
};

#endif // JPGREADER_H
