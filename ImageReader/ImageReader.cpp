#include "CKAll.h"

#include "BmpReader.h"
#include "TgaReader.h"
#include "PcxReader.h"
#include "JpgReader.h"
#include "PngReader.h"

#ifdef CK_LIB
#define RegisterBehaviorDeclarations    Register_ImageReader_BehaviorDeclarations
#define InitInstance                    _ImageReader_InitInstance
#define ExitInstance                    _ImageReader_ExitInstance
#define CKGetPluginInfoCount            CKGet_ImageReader_PluginInfoCount
#define CKGetPluginInfo                 CKGet_ImageReader_PluginInfo
#define g_PluginInfo                    g_ImageReader_PluginInfo
#define CKGetReader                     CKGet_ImageReader_Reader
#else
#define RegisterBehaviorDeclarations    RegisterBehaviorDeclarations
#define InitInstance                    InitInstance
#define ExitInstance                    ExitInstance
#define CKGetPluginInfoCount            CKGetPluginInfoCount
#define CKGetPluginInfo                 CKGetPluginInfo
#define g_PluginInfo                    g_PluginInfo
#define CKGetReader                     CKGetReader
#endif

CKPluginInfo g_PluginInfo[READER_COUNT];

#define READER_VERSION 0x00000001

PLUGIN_EXPORT CKDataReader *CKGetReader(int pos)
{
    // Return the appropriate reader based on index
    switch (pos)
    {
    case READER_INDEX_BMP:
        return new BmpReader;
    case READER_INDEX_TGA:
        return new TgaReader;
    case READER_INDEX_PCX:
        return new PcxReader;
    case READER_INDEX_JPG:
        return new JpgReader;
    case READER_INDEX_PNG:
        return new PngReader;
    default:
        return NULL;
    }
}

PLUGIN_EXPORT int CKGetPluginInfoCount()
{
    return READER_COUNT;
}

PLUGIN_EXPORT CKPluginInfo *CKGetPluginInfo(int index)
{
    if (index < 0 || index >= READER_COUNT)
        return NULL;

    g_PluginInfo[READER_INDEX_BMP].m_GUID = BMPREADER_GUID;
    g_PluginInfo[READER_INDEX_BMP].m_Version = READER_VERSION;
    g_PluginInfo[READER_INDEX_BMP].m_Description = "Windows Bitmap";
    g_PluginInfo[READER_INDEX_BMP].m_Summary = "Windows Bitmap";
    g_PluginInfo[READER_INDEX_BMP].m_Extension = "Bmp";
    g_PluginInfo[READER_INDEX_BMP].m_Author = "Virtools";
    g_PluginInfo[READER_INDEX_BMP].m_InitInstanceFct = NULL;
    g_PluginInfo[READER_INDEX_BMP].m_ExitInstanceFct = NULL;
    g_PluginInfo[READER_INDEX_BMP].m_Type = CKPLUGIN_BITMAP_READER;

    g_PluginInfo[READER_INDEX_TGA].m_GUID = TGAREADER_GUID;
    g_PluginInfo[READER_INDEX_TGA].m_Version = READER_VERSION;
    g_PluginInfo[READER_INDEX_TGA].m_Description = "Truevision Targa";
    g_PluginInfo[READER_INDEX_TGA].m_Summary = "Targa";
    g_PluginInfo[READER_INDEX_TGA].m_Extension = "Tga";
    g_PluginInfo[READER_INDEX_TGA].m_Author = "Virtools";
    g_PluginInfo[READER_INDEX_TGA].m_InitInstanceFct = NULL;
    g_PluginInfo[READER_INDEX_TGA].m_ExitInstanceFct = NULL;
    g_PluginInfo[READER_INDEX_TGA].m_Type = CKPLUGIN_BITMAP_READER;

    g_PluginInfo[READER_INDEX_PCX].m_GUID = PCXREADER_GUID;
    g_PluginInfo[READER_INDEX_PCX].m_Version = READER_VERSION;
    g_PluginInfo[READER_INDEX_PCX].m_Description = "ZSoft PCX";
    g_PluginInfo[READER_INDEX_PCX].m_Summary = "PCX";
    g_PluginInfo[READER_INDEX_PCX].m_Extension = "Pcx";
    g_PluginInfo[READER_INDEX_PCX].m_Author = "Virtools";
    g_PluginInfo[READER_INDEX_PCX].m_InitInstanceFct = NULL;
    g_PluginInfo[READER_INDEX_PCX].m_ExitInstanceFct = NULL;
    g_PluginInfo[READER_INDEX_PCX].m_Type = CKPLUGIN_BITMAP_READER;

    g_PluginInfo[READER_INDEX_JPG].m_GUID = JPGREADER_GUID;
    g_PluginInfo[READER_INDEX_JPG].m_Version = READER_VERSION;
    g_PluginInfo[READER_INDEX_JPG].m_Description = "Joint Photographic Experts Group";
    g_PluginInfo[READER_INDEX_JPG].m_Summary = "JPEG";
    g_PluginInfo[READER_INDEX_JPG].m_Extension = "Jpg";
    g_PluginInfo[READER_INDEX_JPG].m_Author = "Virtools";
    g_PluginInfo[READER_INDEX_JPG].m_InitInstanceFct = NULL;
    g_PluginInfo[READER_INDEX_JPG].m_ExitInstanceFct = NULL;
    g_PluginInfo[READER_INDEX_JPG].m_Type = CKPLUGIN_BITMAP_READER;

    g_PluginInfo[READER_INDEX_PNG].m_GUID = PNGREADER_GUID;
    g_PluginInfo[READER_INDEX_PNG].m_Version = READER_VERSION;
    g_PluginInfo[READER_INDEX_PNG].m_Description = "Portable Network Graphics";
    g_PluginInfo[READER_INDEX_PNG].m_Summary = "PNG";
    g_PluginInfo[READER_INDEX_PNG].m_Extension = "Png";
    g_PluginInfo[READER_INDEX_PNG].m_Author = "Virtools";
    g_PluginInfo[READER_INDEX_PNG].m_InitInstanceFct = NULL;
    g_PluginInfo[READER_INDEX_PNG].m_ExitInstanceFct = NULL;
    g_PluginInfo[READER_INDEX_PNG].m_Type = CKPLUGIN_BITMAP_READER;

    return &g_PluginInfo[index];
}
