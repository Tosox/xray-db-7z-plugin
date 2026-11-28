// XdbFormat.cpp

#include "StdAfx.h"

#include <string.h>

#include "CpuArch.h"

#include "Common/Defs.h"
#include "Common/StringConvert.h"

#include "Archive/Common/ItemNameUtils.h"
#include "Archive/IArchive.h"

#include "XdbFormat.h"

namespace NArchive {
namespace NXdb {

static const CVersionInfo kVersions[kNumVersions] =
{
  // Name      Layout        Scrambled  Key                FileMethod      Crc    UserData
  { "11xx",    kLayout_11xx, false,     kScramblerKey_RU, kMethod_Lzhuf, false, false },
  { "2215",    kLayout_2215, false,     kScramblerKey_RU, kMethod_Lzo,   false, false },
  { "2945",    kLayout_2945, false,     kScramblerKey_RU, kMethod_Lzo,   true,  false },
  { "2947ru",  kLayout_2947, true,      kScramblerKey_RU, kMethod_Lzo,   true,  false },
  { "2947ww",  kLayout_2947, true,      kScramblerKey_WW, kMethod_Lzo,   true,  false },
  { "xdb",     kLayout_2947, false,     kScramblerKey_RU, kMethod_Lzo,   true,  true  }
};

const CVersionInfo &GetVersionInfo(EVersion version)
{
  return kVersions[version];
}

bool FindVersion(const UString &name, EVersion &version)
{
  for (unsigned i = 0; i < kNumVersions; i++)
  {
    if (name.IsEqualTo_Ascii_NoCase(kVersions[i].Name))
    {
      version = (EVersion)i;
      return true;
    }
  }
  return false;
}

const char *GetMethodName(EMethod method)
{
  switch (method)
  {
    case kMethod_Lzo:   return "LZO";
    case kMethod_Lzhuf: return "LZHUF";
    case kMethod_Store: break;
  }
  return "Store";
}

UString CItem::GetPath() const
{
  UString path = MultiByteToUnicodeString(Name, kNameCodePage);
  path.Replace(L'\\', L'/');
  return NItemName::GetOsPath(path);
}

static bool IsSeparator(wchar_t c)
{
  return c == L'\\' || c == L'/';
}

HRESULT PathToItemName(const UString &path, AString &name)
{
  UString s = path;
  s.Replace(L'/', L'\\');
  while (!s.IsEmpty() && IsSeparator(s.Back()))
    s.DeleteBack();
  unsigned start = 0;
  while (start < s.Len() && IsSeparator(s[start]))
    start++;
  s.DeleteFrontal(start);
  if (s.IsEmpty() || s.Find(L"\\\\") >= 0)
    return k_hres_BadName;

  bool defaultCharUsed = false;
  name = UnicodeStringToMultiByte(s, kNameCodePage, '_', defaultCharUsed);
  // The round trip also catches Windows' "best fit" replacements, which change ü to u without
  // reporting it: a name must be stored exactly as given, or the game won't find the file.
  if (defaultCharUsed || MultiByteToUnicodeString(name, kNameCodePage) != s)
    return k_hres_NotInCodePage;
  // The engine looks names up in lowercase; only ASCII is folded, as in the original tools.
  name.MakeLower_Ascii();
  return S_OK;
}

static int CompareIndicesByName(const unsigned *a, const unsigned *b, void *param)
{
  const AStringVector &names = *(const AStringVector *)param;
  const int res = strcmp(names[*a], names[*b]);
  if (res != 0)
    return res;
  return MyCompare(*a, *b);
}

// Larger userdata than this is taken as a sign that the file isn't an archive.
static const UInt32 kMaxPlausibleUserDataSize = (UInt32)1 << 24;

UInt32 CheckArchiveStart(const Byte *p, size_t size)
{
  bool seenData = false, seenHeader = false, seenUserData = false;
  UInt64 pos = 0;
  while (pos < size)
  {
    if (size - pos < kChunkHeaderSize)
      return k_IsArc_Res_NEED_MORE;
    const UInt32 id = GetUi32(p + (size_t)pos);
    const UInt32 chunkSize = GetUi32(p + (size_t)pos + 4);
    bool *seen;
    if (id == NChunkId::kData)
      seen = &seenData;
    else if ((id & ~NChunkId::kCompressedFlag) == NChunkId::kHeader)
      seen = &seenHeader;
    else if (id == NChunkId::kUserData && chunkSize <= kMaxPlausibleUserDataSize)
      seen = &seenUserData;
    else
      return k_IsArc_Res_NO;
    // Writers put each chunk once; files that start with zeros look like data chunks in a row.
    if (*seen)
      return k_IsArc_Res_NO;
    *seen = true;
    pos += kChunkHeaderSize + (UInt64)chunkSize;
  }
  if (pos > size)
    return k_IsArc_Res_NEED_MORE;
  return seenHeader ? k_IsArc_Res_YES : k_IsArc_Res_NEED_MORE;
}

void FindDuplicateNames(const AStringVector &names, CIntVector &sources)
{
  AStringVector lowerNames;
  CUIntVector order;
  sources.Clear();
  FOR_VECTOR (i, names)
  {
    AString &name = lowerNames.AddNew();
    name = names[i];
    name.MakeLower_Ascii();
    order.Add(i);
    sources.Add((int)i);
  }
  order.Sort(CompareIndicesByName, &lowerNames);

  for (unsigned i = 0; i < order.Size();)
  {
    unsigned end = i + 1;
    while (end < order.Size() && lowerNames[order[end]] == lowerNames[order[i]])
      end++;
    if (end - i > 1)
    {
      sources[order[i]] = (int)order[end - 1];
      for (unsigned k = i + 1; k < end; k++)
        sources[order[k]] = -1;
    }
    i = end;
  }
}

} // namespace NXdb
} // namespace NArchive
