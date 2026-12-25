// Cp1251.h
// The Windows Cyrillic code page. 7-Zip's own conversion knows it only on Windows, where it also
// replaces letters the code page lacks with similar ones (u for ü) without reporting it.

#ifndef ZIP7_INC_XDB_CP1251_H
#define ZIP7_INC_XDB_CP1251_H

#include "Common/MyString.h"

namespace NArchive {
namespace NXdb {

UString Cp1251ToUnicode(const AString &s);

// Fails if (s) has a character that CP1251 lacks.
bool UnicodeToCp1251(const UString &s, AString &res);

} // namespace NXdb
} // namespace NArchive

#endif
