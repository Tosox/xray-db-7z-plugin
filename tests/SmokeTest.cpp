// Checks that the build itself is sound: the CRC table is initialized and the
// plugin (.dll or .so) exports what 7-Zip expects, and nothing else.

#ifdef _WIN32
#include <windows.h>
#endif

#include <string>

#include <gtest/gtest.h>

#include "7zCrc.h"

#include "Common/MyWindows.h"
#include "Common/StringConvert.h"
#include "Windows/DLL.h"

#ifdef _WIN32
HINSTANCE g_hInstance; // 7-Zip's DLL.cpp wants one
#endif

namespace {

TEST(Smoke, CrcTableIsInitialized)
{
  // Standard CRC-32 check value.
  const char kInput[] = "123456789";
  EXPECT_EQ(CrcCalc(kInput, sizeof(kInput) - 1), 0xCBF43926u);
}

class PluginDll : public testing::Test
{
protected:
  void SetUp() override
  {
    ASSERT_TRUE(_library.Load(us2fs(MultiByteToUnicodeString(XDB_PLUGIN_PATH, CP_UTF8))))
        << "cannot load " << XDB_PLUGIN_PATH;
  }

  void *Get(const char *name) const { return (void *)GetProcAddress(_library.Get_HMODULE(), name); }

  NWindows::NDLL::CLibrary _library;
};

TEST_F(PluginDll, RegistersOneFormat)
{
  typedef HRESULT (WINAPI *Func_GetNumberOfFormats)(UInt32 *numFormats);
  const auto getNumberOfFormats = reinterpret_cast<Func_GetNumberOfFormats>(Get("GetNumberOfFormats"));
  ASSERT_NE(getNumberOfFormats, nullptr);

  UInt32 numFormats = 0;
  ASSERT_EQ(getNumberOfFormats(&numFormats), S_OK);
  EXPECT_EQ(numFormats, 1u);
}

TEST_F(PluginDll, ExportsArchiveEntryPoints)
{
  for (const char *name : { "CreateObject", "GetHandlerProperty2", "GetIsArc", "GetModuleProp" })
    EXPECT_NE(Get(name), nullptr) << name;
}

// 7-Zip's DllExports2.cpp would also add a "Copy" codec and a "CRC32" hasher to 7-Zip.
TEST_F(PluginDll, ExportsNoCodecsOrHashers)
{
  for (const char *name : { "GetNumberOfMethods", "GetMethodProperty", "CreateDecoder", "CreateEncoder",
           "GetHashers", "SetCodecs" })
    EXPECT_EQ(Get(name), nullptr) << name;
}

#ifdef _WIN32
// What Explorer shows in the DLL's properties, from Xdb.rc.in.
TEST(PluginFile, CarriesTheProjectVersion)
{
  DWORD handle = 0;
  const DWORD size = GetFileVersionInfoSizeA(XDB_PLUGIN_PATH, &handle);
  ASSERT_NE(size, 0u);
  std::string info(size, '\0');
  ASSERT_TRUE(GetFileVersionInfoA(XDB_PLUGIN_PATH, 0, size, &info[0]));

  const char *value = nullptr;
  UINT len = 0;
  ASSERT_TRUE(VerQueryValueA(&info[0], "\\StringFileInfo\\040904B0\\FileVersion", (void **)&value, &len));
  EXPECT_STREQ(value, XDB_VERSION);
  ASSERT_TRUE(VerQueryValueA(&info[0], "\\StringFileInfo\\040904B0\\ProductName", (void **)&value, &len));
  EXPECT_STREQ(value, "Xray DB 7z Plugin");
}
#endif

// Read by the Tosox/7zip fork; the name must be undecorated, also on Win32.
TEST_F(PluginDll, ExportsFormatOptions)
{
  typedef HRESULT (WINAPI *Func_GetFormatOptions)(UInt32 formatIndex, PROPVARIANT *value);
  const auto getFormatOptions = reinterpret_cast<Func_GetFormatOptions>(Get("GetFormatOptions"));
  ASSERT_NE(getFormatOptions, nullptr);

  PROPVARIANT value;
  value.vt = VT_EMPTY;
  ASSERT_EQ(getFormatOptions(0, &value), S_OK);
  ASSERT_EQ(value.vt, VT_BSTR);
  const std::wstring schema = value.bstrVal;
  SysFreeString(value.bstrVal);
  EXPECT_EQ(schema.rfind(L"version=1\n", 0), 0u);
  EXPECT_NE(schema.find(L"\nignore=level|threads|memory|volumes\n"), std::wstring::npos);
  // What auto does for a new archive (UpdateTest checks the plugin does it).
  EXPECT_NE(schema.find(L"\nnew_default=xdb\n"), std::wstring::npos);
  EXPECT_NE(schema.find(L"\nnew_default=on\n"), std::wstring::npos);
  for (const wchar_t *option : { L"[dbver]", L"[compress]", L"[xdb_ud]", L"[gen_xdb_ud]" })
    EXPECT_NE(schema.find(option), std::wstring::npos) << option;
}

} // namespace
