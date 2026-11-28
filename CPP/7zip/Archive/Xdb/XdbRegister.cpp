// XdbRegister.cpp

#include "StdAfx.h"

#include "Windows/PropVariant.h"

#include "7zip/Common/RegisterArc.h"

#include "XdbHandler.h"

namespace NArchive {
namespace NXdb {

IMP_CreateArcIn
IMP_CreateArcOut

static const char k_Exts[] =
    "db0 db1 db2 db3 db4 db5 db6 db7 db8 db9 dba dbb dbc dbd dbe dbf db "
    "xdb0 xdb1 xdb2 xdb3 xdb4 xdb5 xdb6 xdb7 xdb8 xdb9 xdba xdbb xdbc xdbd xdbe xdbf xdb";

API_FUNC_static_IsArc IsArc_Xdb(const Byte *p, size_t size)
{
  return CheckArchiveStart(p, size);
}
}

/*
  Files with one of these extensions are opened as xdb first. Any other file is offered to the
  format only if IsArc_Xdb() accepts its start, so mods' archives with names such as
  gamedata.db_base_meshes1, and renamed ones, open too. There are no signatures: the chunk ids
  are too short to search for, and 7-Zip would look for them in the middle of other files.
*/
REGISTER_ARC_R(
    "xdb", k_Exts, NULL, 0xB0,
    0, NULL,  // no signature
    0,
    0,
    0,
    CreateArc, CreateArcOut,
    IsArc_Xdb)

/*
  Describes the properties of SetProperties() for the Tosox/7zip fork, which
  shows them as controls in the "Add to Archive" dialog. See DOC/format-options.md
  in https://github.com/Tosox/7zip. Stock 7-Zip never calls this.
*/
static const char k_FormatOptions[] =
    "version=1\n"
    // The Add dialog's settings that SetProperties() accepts but doesn't use, and splitting,
    // as the games can't read split archives.
    "ignore=level|threads|memory|volumes\n"
    "[dbver]\n"
    "type=enum\n"
    "values=auto|xdb|2947ww|2947ru|2945|2215|11xx\n"
    "labels=Keep existing|xdb (Clear Sky, Call of Pripyat)|2947ww (Shadow of Chernobyl)"
        "|2947ru (Shadow of Chernobyl, Russian)|2945|2215|11xx\n"
    // What auto means for a new archive, so the fork's dialog can show that instead.
    "new_values=xdb|2947ww|2947ru|2945|2215|11xx\n"
    "new_default=xdb\n"
    "label=DB version\n"
    "[compress]\n"
    "type=enum\n"
    "values=auto|on|off\n"
    "labels=Keep existing|Compress|Store\n"
    "new_values=on|off\n"
    "new_default=on\n"
    "label=Compression\n"
    "[xdb_ud]\n"
    "type=file\n"
    "label=Userdata file\n"
    "filter=LTX files|*.ltx\n"
    "tip=Its contents become the userdata block of an xdb archive\n"
    "[gen_xdb_ud]\n"
    "type=bool\n"
    "default=on\n"
    "label=Generate userdata for new xdb archives\n";

} // namespace NXdb
} // namespace NArchive

STDAPI GetFormatOptions(UInt32 formatIndex, PROPVARIANT *value)
{
  NWindows::NCOM::CPropVariant prop;
  if (formatIndex == 0)
    prop = NArchive::NXdb::k_FormatOptions;
  prop.Detach(value);
  return S_OK;
}
