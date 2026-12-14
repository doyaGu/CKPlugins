/**
 * @file TestMain.cpp
 * @brief Main test driver for CKImageReader
 *
 * This file provides:
 * - Test runner that discovers and executes all registered tests
 * - Summary reporting with pass/fail/skip counts
 */

// Override VX_EXPORT to not use dllimport - we provide our own implementations
#define VX_EXPORT

#include "XBuffer.h"
#include "XText.h"
#include "XSortedArray.h"
#include "TestFramework.h"
#include <cstdio>
#include <ctime>
#include <cstring>
#include <cstdlib>

//=============================================================================
// Virtools memory function stubs for standalone testing
// The Virtools SDK uses mynew/mydelete for XString allocations
//=============================================================================

void* mynew(unsigned int size) {
    return malloc(size);
}

void mydelete(void* ptr) {
    free(ptr);
}

void* mynewrarray(unsigned int size) {
    return malloc(size);
}

void mydeletearray(void* ptr) {
    free(ptr);
}

void* VxNewAligned(size_t size, size_t align) {
#if defined(_WIN32)
    return _aligned_malloc(size, align);
#else
    void* ptr = nullptr;
    return posix_memalign(&ptr, align, size) == 0 ? ptr : nullptr;
#endif
}

void VxDeleteAligned(void* ptr) {
#if defined(_WIN32)
    _aligned_free(ptr);
#else
    free(ptr);
#endif
}

// Include the actual reader headers (they include Virtools SDK types)
#include "ImageReader.h"
#include "BmpReader.h"
#include "TgaReader.h"
#include "PcxReader.h"

//=============================================================================
// Global Test Paths
//=============================================================================

#ifndef TEST_IMAGES_DIR
#define TEST_IMAGES_DIR "tests/images"
#endif

#ifndef TEST_REFERENCE_DIR
#define TEST_REFERENCE_DIR "tests/reference"
#endif

#ifndef TEST_OUTPUT_DIR
#define TEST_OUTPUT_DIR "tests/output"
#endif

const char* g_TestImagesDir = TEST_IMAGES_DIR;
const char* g_TestReferenceDir = TEST_REFERENCE_DIR;
const char* g_TestOutputDir = TEST_OUTPUT_DIR;

//=============================================================================
// Test Runner
//=============================================================================

namespace TestFramework {

class TestRunner {
public:
    TestRunner() : passed_(0), failed_(0) {}

    int run(const XText& filter = "") {
        const XBuffer<TestCase>& tests = TestRegistry::instance().tests();

        printf("\n");
        printf("========================================\n");
        printf("  CKImageReader Test Suite\n");
        printf("========================================\n");
        printf("\n");
        printf("Test images: %s\n", g_TestImagesDir);
        printf("References:  %s\n", g_TestReferenceDir);
        printf("Output:      %s\n", g_TestOutputDir);
        printf("\n");

        if (tests.IsEmpty()) {
            printf("No tests registered!\n");
            return 1;
        }

        printf("Running %zu tests...\n\n", tests.Size());

        XBuffer<TestResult> results;
        results.Reserve(tests.Size());

        for (size_t i = 0; i < tests.Size(); ++i) {
            const TestCase& tc = tests[i];

            // Filter
            if (!filter.IsEmpty()) {
                XText fullName = tc.suite + "." + tc.name;
                if (fullName.Find(filter) == XText::NPos) {
                    continue;
                }
            }

            TestResult result;
            result.name = tc.suite + "." + tc.name;
            result.status = TestStatus::Passed;

            // Set up test context
            TestRegistry::instance().currentResult = &result;
            TestRegistry::instance().currentFailed = false;

            clock_t start = clock();

            // Run test
            try {
                tc.func();
            } catch (const std::exception& e) {
                result.status = TestStatus::Failed;
                result.message = XText("Exception: ") + e.what();
            } catch (...) {
                result.status = TestStatus::Failed;
                result.message = "Unknown exception";
            }

            clock_t end = clock();
            result.durationMs = 1000.0 * (end - start) / CLOCKS_PER_SEC;

            // Clear context
            TestRegistry::instance().currentResult = nullptr;

            // Report
            const char* statusStr = "?";
            const char* statusColor = "";
            switch (result.status) {
                case TestStatus::Passed:
                    statusStr = "PASS";
                    ++passed_;
                    break;
                case TestStatus::Failed:
                    statusStr = "FAIL";
                    ++failed_;
                    break;
            }

            printf("[%s] %s (%.1f ms)\n", statusStr, result.name.CStr(), result.durationMs);
            if (!result.message.IsEmpty() && result.status != TestStatus::Passed) {
                printf("       %s\n", result.message.CStr());
            }

            results.PushBack(result);
        }

        // Summary
        printf("\n");
        printf("========================================\n");
        printf("  Results: %d passed, %d failed\n", passed_, failed_);
        printf("========================================\n");

        // List failures
        if (failed_ > 0) {
            printf("\nFailed tests:\n");
            for (size_t i = 0; i < results.Size(); ++i) {
                if (results[i].status == TestStatus::Failed) {
                    printf("  - %s: %s\n", results[i].name.CStr(), results[i].message.CStr());
                }
            }
        }

        return (failed_ > 0) ? 1 : 0;
    }

private:
    int passed_;
    int failed_;
};

} // namespace TestFramework

//=============================================================================
// Reference CRC Generation Mode
//=============================================================================


// Global map to store generated CRCs - populated during --generate-refs mode
XSortedMap<XText, uint32_t> g_GeneratedCrcs;
bool g_GenerateRefsMode = false;

// Forward declarations for reader functions
struct ReaderTestResult {
    int errorCode;
    uint32_t crc;
    int width;
    int height;
};

template<typename ReaderType>
ReaderTestResult testReadFile(const XText& path) {
    ReaderTestResult result = {-1, 0, 0, 0};
    ReaderType reader;
    CKBitmapProperties* props = nullptr;

    result.errorCode = reader.ReadFile(const_cast<char*>(path.CStr()), &props);

    if (result.errorCode == 0 && props) {
        result.width = props->m_Format.Width;
        result.height = props->m_Format.Height;
        int bytesPerLine = props->m_Format.BytesPerLine;

        if (props->m_Format.Image && result.height > 0 && bytesPerLine > 0) {
            size_t imageSize = static_cast<size_t>(bytesPerLine) * result.height;
            result.crc = TestFramework::CRC32::compute(props->m_Format.Image, imageSize);
        }

        ImageReader::FreeBitmapData(props);
    }

    return result;
}

void generateReferenceFile(const XText& outputPath) {
    FILE* f = fopen(outputPath.CStr(), "w");
    if (!f) {
        printf("ERROR: Cannot create reference file: %s\n", outputPath.CStr());
        return;
    }

    fprintf(f, "# CKImageReader Reference CRCs\n");
    fprintf(f, "# Format: <filename>=<crc_hex>\n");
    fprintf(f, "# Generated automatically - do not edit manually\n\n");

    // BMP test images
    fprintf(f, "[bmp]\n");
    XText bmpDir = TestFramework::joinPath(g_TestImagesDir, "bmp/images");
    XBuffer<XText> bmpFiles = TestFramework::listDirectory(bmpDir);
    for (size_t i = 0; i < bmpFiles.Size(); ++i) {
        const XText& file = bmpFiles[i];
        XText ext = TestFramework::getExtension(file);
        XText extLower = TestFramework::toLower(ext);
        if (extLower == ".bmp") {
            XText path = TestFramework::joinPath(bmpDir, file);
            ReaderTestResult result = testReadFile<BmpReader>(path);
            if (result.errorCode == 0) {
                fprintf(f, "%s=%08x\n", file.CStr(), result.crc);
                g_GeneratedCrcs["bmp/" + file] = result.crc;
            }
        }
    }

    // TGA test images - testsuite
    fprintf(f, "\n[tga]\n");
    XText tgaTestsuiteDir = TestFramework::joinPath(g_TestImagesDir, "tga/testsuite");
    XBuffer<XText> tgaTestsuiteFiles = TestFramework::listDirectory(tgaTestsuiteDir);
    for (size_t i = 0; i < tgaTestsuiteFiles.Size(); ++i) {
        const XText& file = tgaTestsuiteFiles[i];
        XText ext = TestFramework::getExtension(file);
        XText extLower = TestFramework::toLower(ext);
        if (extLower == ".tga") {
            XText path = TestFramework::joinPath(tgaTestsuiteDir, file);
            ReaderTestResult result = testReadFile<TgaReader>(path);
            if (result.errorCode == 0) {
                fprintf(f, "testsuite/%s=%08x\n", file.CStr(), result.crc);
                g_GeneratedCrcs["tga/testsuite/" + file] = result.crc;
            }
        }
    }

    // TGA test images - encoding
    XText tgaEncodingDir = TestFramework::joinPath(g_TestImagesDir, "tga/encoding");
    XBuffer<XText> tgaEncodingFiles = TestFramework::listDirectory(tgaEncodingDir);
    for (size_t i = 0; i < tgaEncodingFiles.Size(); ++i) {
        const XText& file = tgaEncodingFiles[i];
        XText ext = TestFramework::getExtension(file);
        XText extLower = TestFramework::toLower(ext);
        if (extLower == ".tga") {
            XText path = TestFramework::joinPath(tgaEncodingDir, file);
            ReaderTestResult result = testReadFile<TgaReader>(path);
            if (result.errorCode == 0) {
                fprintf(f, "encoding/%s=%08x\n", file.CStr(), result.crc);
                g_GeneratedCrcs["tga/encoding/" + file] = result.crc;
            }
        }
    }

    // PCX test images
    fprintf(f, "\n[pcx]\n");
    XText pcxDir = TestFramework::joinPath(g_TestImagesDir, "pcx");
    if (TestFramework::directoryExists(pcxDir)) {
        XBuffer<XText> pcxFiles = TestFramework::listDirectory(pcxDir);
        for (size_t i = 0; i < pcxFiles.Size(); ++i) {
            const XText& file = pcxFiles[i];
            XText ext = TestFramework::getExtension(file);
            XText extLower = TestFramework::toLower(ext);
            if (extLower == ".pcx") {
                XText path = TestFramework::joinPath(pcxDir, file);
                ReaderTestResult result = testReadFile<PcxReader>(path);
                if (result.errorCode == 0) {
                    fprintf(f, "%s=%08x\n", file.CStr(), result.crc);
                    g_GeneratedCrcs["pcx/" + file] = result.crc;
                }
            }
        }
    }

    fclose(f);
    printf("Generated reference file: %s (%zu entries)\n", outputPath.CStr(), g_GeneratedCrcs.Size());
}

XSortedMap<XText, uint32_t> loadReferenceCrcs(const XText& path) {
    XSortedMap<XText, uint32_t> crcs;
    FILE* f = fopen(path.CStr(), "r");
    if (!f) return crcs;

    char line[1024];
    XText section;
    while (fgets(line, sizeof(line), f)) {
        // Strip newline
        size_t len = strlen(line);
        while (len > 0 && (line[len-1] == '\n' || line[len-1] == '\r')) {
            line[--len] = '\0';
        }

        // Skip comments and empty lines
        if (line[0] == '#' || line[0] == '\0') continue;

        // Section header
        if (line[0] == '[') {
            char* end = strchr(line, ']');
            if (end) {
                *end = '\0';
                section = line + 1;
            }
            continue;
        }

        // Key=value
        char* eq = strchr(line, '=');
        if (eq) {
            *eq = '\0';
            XText key = section + "/" + line;
            uint32_t crc = TestFramework::CRC32::fromHex(eq + 1);
            crcs[key] = crc;
        }
    }

    fclose(f);
    return crcs;
}

// Global reference CRCs loaded at startup
XSortedMap<XText, uint32_t> g_ReferenceCrcs;

bool getReferenceCrc(const XText& key, uint32_t& outCrc) {
    XSortedMap<XText, uint32_t>::ConstIterator it = g_ReferenceCrcs.Find(key);
    if (it != g_ReferenceCrcs.end()) {
        outCrc = it->second;
        return true;
    }
    return false;
}

//=============================================================================
// Main
//=============================================================================

#ifdef CK_LIB
#define CKGetPluginInfoCount CKGet_ImageReader_PluginInfoCount
#define CKGetPluginInfo CKGet_ImageReader_PluginInfo
#endif

// Forward declaration of plugin initialization function
PLUGIN_EXPORT CKPluginInfo* CKGetPluginInfo(int index);
PLUGIN_EXPORT int CKGetPluginInfoCount();

int main(int argc, char* argv[]) {
    // Initialize plugin info (normally done by Virtools runtime when loading DLL)
    int pluginCount = CKGetPluginInfoCount();
    for (int i = 0; i < pluginCount; ++i) {
        CKGetPluginInfo(i);
    }

    // Check for --generate-refs mode
    bool generateRefs = false;
    XText filter;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--generate-refs") == 0) {
            generateRefs = true;
        } else {
            filter = argv[i];
        }
    }

    // Generate reference file or load it
    XText refFilePath = TestFramework::joinPath(g_TestReferenceDir, "ckimagereader_crcs.txt");
    if (generateRefs) {
        g_GenerateRefsMode = true;
        generateReferenceFile(refFilePath);
        printf("\nReference CRCs generated successfully.\n");
        printf("Run tests without --generate-refs to use these references.\n");
        return 0;
    }

    // Load reference CRCs
    g_ReferenceCrcs = loadReferenceCrcs(refFilePath);
    if (g_ReferenceCrcs.IsEmpty()) {
        printf("NOTE: No CKImageReader reference CRCs found.\n");
        printf("      Run with --generate-refs to generate them.\n\n");
    } else {
        printf("Loaded %zu reference CRCs\n", g_ReferenceCrcs.Size());
    }

    if (!filter.IsEmpty()) {
        printf("Filter: %s\n", filter.CStr());
    }

    TestFramework::TestRunner runner;
    return runner.run(filter);
}
