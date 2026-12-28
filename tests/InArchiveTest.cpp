#include <gtest/gtest.h>

#include "CpuArch.h"

#include "Archive/IArchive.h"

#include "XdbIn.h"

#include "TestArchive.h"

using namespace NArchive::NXdb;
using namespace NXdbTest;

namespace {

const EVersion kAllVersions[] =
{
  kVersion_11xx, kVersion_2215, kVersion_2945, kVersion_2947ru, kVersion_2947ww, kVersion_Xdb
};

HRESULT Open(CInArchive &arc, const CBytes &bytes)
{
  return arc.Open(MakeInStream(bytes), nullptr);
}

TEST(InArchive, DetectsEveryVersion)
{
  for (EVersion version : kAllVersions)
  {
    SCOPED_TRACE(GetVersionInfo(version).Name);
    const CBytes bytes = BuildArchive(version, MakeSampleFiles());
    const std::vector<CTestFile> files = ExpectedFiles(version, MakeSampleFiles());
    CInArchive arc;
    ASSERT_EQ(Open(arc, bytes), S_OK);
    EXPECT_FALSE(arc.HeadersError);
    EXPECT_EQ(arc.Version, version);
    EXPECT_EQ(arc.PhySize, bytes.size());
    ASSERT_EQ(arc.Items.Size(), files.size());
    for (unsigned i = 0; i < files.size(); i++)
    {
      EXPECT_STREQ(arc.Items[i].Name, files[i].Name.c_str());
      EXPECT_EQ(arc.Items[i].IsDir, files[i].IsDir);
      // 11xx sizes of compressed files come from their LZHUF streams.
      EXPECT_EQ(arc.Items[i].Size, files[i].Data.size());
    }
  }
}

TEST(InArchive, DetectsVersionWithHeaderChunkFirst)
{
  for (EVersion version : kAllVersions)
  {
    SCOPED_TRACE(GetVersionInfo(version).Name);
    CArchiveOptions options;
    options.HeaderFirst = true;
    CInArchive arc;
    ASSERT_EQ(Open(arc, BuildArchive(version, MakeSampleFiles(), options)), S_OK);
    EXPECT_FALSE(arc.HeadersError);
    EXPECT_EQ(arc.Version, version);
    EXPECT_EQ(arc.Items.Size(), ExpectedFiles(version, MakeSampleFiles()).size());
  }
}

TEST(InArchive, DetectsUncompressedHeaders)
{
  for (EVersion version : { kVersion_11xx, kVersion_2215, kVersion_2945, kVersion_Xdb })
  {
    SCOPED_TRACE(GetVersionInfo(version).Name);
    CArchiveOptions options;
    options.CompressHeader = false;
    CInArchive arc;
    ASSERT_EQ(Open(arc, BuildArchive(version, MakeSampleFiles(), options)), S_OK);
    EXPECT_FALSE(arc.HeadersError);
    EXPECT_EQ(arc.Version, version);
  }
}

TEST(InArchive, ReadsUserData)
{
  const CBytes userData = MakeTextBytes(100);
  CArchiveOptions options;
  options.UserData = &userData;
  CInArchive arc;
  ASSERT_EQ(Open(arc, BuildArchive(kVersion_Xdb, MakeSampleFiles(), options)), S_OK);
  ASSERT_TRUE(arc.UserDataDefined);
  EXPECT_EQ(ToBytes(arc.UserData), userData);
}

TEST(InArchive, EmptyArchiveIsXdb)
{
  CInArchive arc;
  ASSERT_EQ(Open(arc, BuildArchive(kVersion_2215, {})), S_OK);
  EXPECT_FALSE(arc.HeadersError);
  EXPECT_EQ(arc.Version, kVersion_Xdb);
  EXPECT_EQ(arc.Items.Size(), 0u);
}

TEST(InArchive, RejectsWhatIsNotAnArchive)
{
  CInArchive arc;
  EXPECT_EQ(Open(arc, CBytes()), S_FALSE);
  EXPECT_EQ(Open(arc, MakeRandomBytes(1000)), S_FALSE);
  EXPECT_EQ(Open(arc, CBytes(1 << 16, 0)), S_FALSE); // a chain of empty data chunks

  CBytes onlyData;
  AppendChunk(onlyData, NChunkId::kData, MakeTextBytes(100));
  EXPECT_EQ(Open(arc, onlyData), S_FALSE);

  CBytes truncated = BuildArchive(kVersion_Xdb, MakeSampleFiles());
  truncated.pop_back();
  EXPECT_EQ(Open(arc, truncated), S_FALSE);

  // Empty data and header chunks, as zero bytes inside other files look.
  CBytes empty;
  AppendChunk(empty, NChunkId::kData, CBytes());
  AppendChunk(empty, NChunkId::kHeader, CBytes());
  EXPECT_EQ(Open(arc, empty), S_FALSE);
}

UInt32 CheckStart(const CBytes &bytes)
{
  return CheckArchiveStart(bytes.data(), bytes.size());
}

CBytes Bytes(const char *s, size_t size)
{
  return CBytes((const Byte *)s, (const Byte *)s + size);
}

// The quick check 7-Zip runs on files with other names (IsArc).
TEST(ArchiveStart, AcceptsEveryVersionAndLayout)
{
  CBytes userData = MakeTextBytes(200, 4);
  for (EVersion version : kAllVersions)
  {
    SCOPED_TRACE(GetVersionInfo(version).Name);
    EXPECT_EQ(CheckStart(BuildArchive(version, MakeSampleFiles())), (UInt32)k_IsArc_Res_YES);
    CArchiveOptions headerFirst;
    headerFirst.HeaderFirst = true;
    EXPECT_EQ(CheckStart(BuildArchive(version, MakeSampleFiles(), headerFirst)), (UInt32)k_IsArc_Res_YES);
    CArchiveOptions plainHeader;
    plainHeader.CompressHeader = false;
    EXPECT_EQ(CheckStart(BuildArchive(version, MakeSampleFiles(), plainHeader)), (UInt32)k_IsArc_Res_YES);
  }
  CArchiveOptions withUserData;
  withUserData.UserData = &userData;
  EXPECT_EQ(CheckStart(BuildArchive(kVersion_Xdb, MakeSampleFiles(), withUserData)), (UInt32)k_IsArc_Res_YES);
}

TEST(ArchiveStart, AsksForMoreWhenTheChunksGoOn)
{
  // 7-Zip passes at most 1 MiB; a larger archive continues past it. If what it passed is the
  // whole file, 7-Zip takes NEED_MORE as "no".
  const CBytes bytes = BuildArchive(kVersion_Xdb, MakeSampleFiles());
  for (size_t cut : { (size_t)1, (size_t)8, (size_t)9, bytes.size() / 2, bytes.size() - 1 })
  {
    SCOPED_TRACE(cut);
    EXPECT_EQ(CheckArchiveStart(bytes.data(), cut), (UInt32)k_IsArc_Res_NEED_MORE);
  }
  CBytes userDataOnly;
  AppendChunk(userDataOnly, NChunkId::kUserData, MakeTextBytes(50));
  EXPECT_EQ(CheckStart(userDataOnly), (UInt32)k_IsArc_Res_NEED_MORE);
}

TEST(ArchiveStart, RejectsOtherFiles)
{
  EXPECT_EQ(CheckStart(CBytes(1 << 16, 0)), (UInt32)k_IsArc_Res_NO);                // zeros
  EXPECT_EQ(CheckStart(MakeRandomBytes(4096, 7)), (UInt32)k_IsArc_Res_NO);
  EXPECT_EQ(CheckStart(Bytes("SQLite format 3\0\x10\0\x01\x01", 20)), (UInt32)k_IsArc_Res_NO);
  EXPECT_EQ(CheckStart(Bytes("\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1\0\0\0\0", 12)), (UInt32)k_IsArc_Res_NO); // Thumbs.db
  EXPECT_EQ(CheckStart(Bytes("PK\x03\x04\x14\0\0\0\x08\0", 10)), (UInt32)k_IsArc_Res_NO);
  EXPECT_EQ(CheckStart(Bytes("MZ\x90\0\x03\0\0\0\x04\0\0\0", 12)), (UInt32)k_IsArc_Res_NO);

  // Each chunk id only once, as writers put them.
  CBytes twoData;
  AppendChunk(twoData, NChunkId::kData, MakeTextBytes(10));
  AppendChunk(twoData, NChunkId::kData, MakeTextBytes(10));
  EXPECT_EQ(CheckStart(twoData), (UInt32)k_IsArc_Res_NO);

  // An implausibly large userdata block.
  CBytes bigUserData(8, 0);
  SetUi32(bigUserData.data(), NChunkId::kUserData);
  SetUi32(bigUserData.data() + 4, 0x7FFFFFFF);
  EXPECT_EQ(CheckStart(bigUserData), (UInt32)k_IsArc_Res_NO);
}

TEST(InArchive, ReportsCorruptHeader)
{
  CBytes bytes;
  AppendChunk(bytes, NChunkId::kData, MakeTextBytes(100));
  AppendChunk(bytes, NChunkId::kHeader | NChunkId::kCompressedFlag, MakeRandomBytes(300));
  CInArchive arc;
  ASSERT_EQ(Open(arc, bytes), S_OK);
  EXPECT_TRUE(arc.HeadersError);
  EXPECT_EQ(arc.Items.Size(), 0u);
}

TEST(InArchive, RejectsOffsetsOutsideTheDataChunk)
{
  // A valid xdb header whose data chunk was cut short.
  CBytes bytes;
  AppendChunk(bytes, NChunkId::kData, MakeTextBytes(10));
  CObjectVector<CItem> items;
  CItem &item = items.AddNew();
  item.Name = "a.ltx";
  item.Offset = 8;
  item.Size = item.PackSize = 100;
  CByteBuffer table;
  WriteHeader(kVersion_Xdb, items, table);
  AppendChunk(bytes, NChunkId::kHeader, ToBytes(table));

  CInArchive arc;
  EXPECT_EQ(Open(arc, bytes), S_FALSE);
}

TEST(InArchive, RejectsOtherChunkedFiles)
{
  // Like level.hom: a version in chunk 0 and plain data in chunk 1.
  CBytes bytes;
  AppendChunk(bytes, NChunkId::kData, CBytes(4, 0));
  AppendChunk(bytes, NChunkId::kHeader, MakeRandomBytes(300));
  CInArchive arc;
  EXPECT_EQ(Open(arc, bytes), S_FALSE);
}

TEST(InArchive, RemoveDuplicateNamesKeepsLastAtFirstPosition)
{
  CObjectVector<CItem> items;
  const char *names[] = { "a", "B", "c", "b", "A" };
  for (unsigned i = 0; i < 5; i++)
  {
    CItem &item = items.AddNew();
    item.Name = names[i];
    item.Size = i;
  }
  RemoveDuplicateNames(items);
  ASSERT_EQ(items.Size(), 3u);
  EXPECT_STREQ(items[0].Name, "A");
  EXPECT_EQ(items[0].Size, 4u);
  EXPECT_STREQ(items[1].Name, "b");
  EXPECT_EQ(items[1].Size, 3u);
  EXPECT_STREQ(items[2].Name, "c");
}

} // namespace
