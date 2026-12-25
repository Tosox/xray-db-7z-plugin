cmake_minimum_required(VERSION 3.21)
project(xdb_plugin VERSION 1.0.0 LANGUAGES C CXX)

option(XDB_BUILD_TESTS "Build the unit tests" ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Static CRT, so users don't need the Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# The sources below are compiled once, for the plugin and the tests.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(Z7_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/third_party/7zip)
set(LZOKAY_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lzokay)
set(XRAY_RE_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/third_party/xray_re-tools)
set(XDB_DIR ${CMAKE_CURRENT_SOURCE_DIR}/CPP/7zip/Archive/Xdb)

foreach(dep "${Z7_ROOT}/CPP/7zip/Archive/IArchive.h" "${LZOKAY_ROOT}/lzokay.hpp")
  if(NOT EXISTS "${dep}")
    message(FATAL_ERROR "Submodules are missing. Run:\n  git submodule update --init --recursive")
  endif()
endforeach()

# --- Plugin sources ---------------------------------------------------------

set(XDB_SOURCES
  ${XDB_DIR}/Cp1251.cpp
  ${XDB_DIR}/XdbCodec.cpp
  ${XDB_DIR}/XdbFormat.cpp
  ${XDB_DIR}/XdbHandler.cpp
  ${XDB_DIR}/XdbHandlerOut.cpp
  ${XDB_DIR}/XdbHeader.cpp
  ${XDB_DIR}/XdbIn.cpp
  ${XDB_DIR}/XdbLzhuf.cpp
  ${XDB_DIR}/XdbOut.cpp
  ${XDB_DIR}/XdbScrambler.cpp
  ${XDB_DIR}/XdbUpdate.cpp
)

# --- 7-Zip sources the handler needs ----------------------------------------

set(Z7_SOURCES
  ${Z7_ROOT}/CPP/7zip/Archive/Common/CoderMixer2.cpp
  ${Z7_ROOT}/CPP/7zip/Archive/Common/HandlerOut.cpp
  ${Z7_ROOT}/CPP/7zip/Archive/Common/InStreamWithCRC.cpp
  ${Z7_ROOT}/CPP/7zip/Archive/Common/ItemNameUtils.cpp
  ${Z7_ROOT}/CPP/7zip/Archive/Common/OutStreamWithCRC.cpp
  ${Z7_ROOT}/CPP/7zip/Archive/Common/ParseProperties.cpp

  ${Z7_ROOT}/CPP/7zip/Common/CreateCoder.cpp
  ${Z7_ROOT}/CPP/7zip/Common/CWrappers.cpp
  ${Z7_ROOT}/CPP/7zip/Common/FilterCoder.cpp
  ${Z7_ROOT}/CPP/7zip/Common/InBuffer.cpp
  ${Z7_ROOT}/CPP/7zip/Common/InOutTempBuffer.cpp
  ${Z7_ROOT}/CPP/7zip/Common/LimitedStreams.cpp
  ${Z7_ROOT}/CPP/7zip/Common/MethodId.cpp
  ${Z7_ROOT}/CPP/7zip/Common/MethodProps.cpp
  ${Z7_ROOT}/CPP/7zip/Common/OutBuffer.cpp
  ${Z7_ROOT}/CPP/7zip/Common/ProgressUtils.cpp
  ${Z7_ROOT}/CPP/7zip/Common/PropId.cpp
  ${Z7_ROOT}/CPP/7zip/Common/StreamBinder.cpp
  ${Z7_ROOT}/CPP/7zip/Common/StreamObjects.cpp
  ${Z7_ROOT}/CPP/7zip/Common/StreamUtils.cpp
  ${Z7_ROOT}/CPP/7zip/Common/UniqBlocks.cpp
  ${Z7_ROOT}/CPP/7zip/Common/VirtThread.cpp

  ${Z7_ROOT}/CPP/7zip/Compress/CopyCoder.cpp

  ${Z7_ROOT}/CPP/Common/CRC.cpp
  ${Z7_ROOT}/CPP/Common/IntToString.cpp
  ${Z7_ROOT}/CPP/Common/LzFindPrepare.cpp
  ${Z7_ROOT}/CPP/Common/MyString.cpp
  ${Z7_ROOT}/CPP/Common/MyVector.cpp
  ${Z7_ROOT}/CPP/Common/NewHandler.cpp
  ${Z7_ROOT}/CPP/Common/StdInStream.cpp
  ${Z7_ROOT}/CPP/Common/StdOutStream.cpp
  ${Z7_ROOT}/CPP/Common/StringConvert.cpp
  ${Z7_ROOT}/CPP/Common/StringToInt.cpp
  ${Z7_ROOT}/CPP/Common/UTFConvert.cpp
  ${Z7_ROOT}/CPP/Common/Wildcard.cpp

  ${Z7_ROOT}/CPP/Windows/FileDir.cpp
  ${Z7_ROOT}/CPP/Windows/FileFind.cpp
  ${Z7_ROOT}/CPP/Windows/FileIO.cpp
  ${Z7_ROOT}/CPP/Windows/FileName.cpp
  ${Z7_ROOT}/CPP/Windows/PropVariant.cpp
  ${Z7_ROOT}/CPP/Windows/Synchronization.cpp
  ${Z7_ROOT}/CPP/Windows/System.cpp
  ${Z7_ROOT}/CPP/Windows/TimeUtils.cpp

  ${Z7_ROOT}/C/7zCrc.c
  ${Z7_ROOT}/C/7zCrcOpt.c
  ${Z7_ROOT}/C/Alloc.c
  ${Z7_ROOT}/C/CpuArch.c
  ${Z7_ROOT}/C/LzFind.c
  ${Z7_ROOT}/C/Threads.c
)

if(NOT WIN32)
  # The Windows functions that 7-Zip uses, such as those for BSTR and PROPVARIANT.
  list(APPEND Z7_SOURCES ${Z7_ROOT}/CPP/Common/MyWindows.cpp)
endif()

# --- Core: everything except the DLL entry points ---------------------------
# An OBJECT library (not STATIC), so that self-registering objects such as the
# CRC table initializer in CRC.cpp are never dropped by the linker.

add_library(xdb_core OBJECT
  ${XDB_SOURCES}
  ${Z7_SOURCES}
  ${LZOKAY_ROOT}/lzokay.cpp
)

target_include_directories(xdb_core PUBLIC
  ${XDB_DIR}
  ${LZOKAY_ROOT}
  ${Z7_ROOT}/CPP
  ${Z7_ROOT}/CPP/7zip
  ${Z7_ROOT}/C
)

if(WIN32)
  target_compile_definitions(xdb_core PUBLIC
    _WIN32_WINNT=0x0601
    UNICODE
    _UNICODE
    _CRT_SECURE_NO_WARNINGS
  )
else()
  find_package(Threads REQUIRED)
  target_link_libraries(xdb_core PUBLIC Threads::Threads)
  # As in 7-Zip's makefiles (7zip_gcc.mak).
  target_compile_definitions(xdb_core PUBLIC _REENTRANT _FILE_OFFSET_BITS=64)
endif()

if(MSVC)
  target_compile_options(xdb_core PUBLIC /utf-8 $<$<COMPILE_LANGUAGE:CXX>:/EHsc>)
  # Our own code is held to a stricter standard than the third-party sources.
  set_source_files_properties(${XDB_SOURCES} ${XDB_DIR}/XdbRegister.cpp ${XDB_DIR}/XdbExports.cpp PROPERTIES COMPILE_OPTIONS "/W4;/WX")
else()
  set_source_files_properties(${XDB_SOURCES} ${XDB_DIR}/XdbRegister.cpp ${XDB_DIR}/XdbExports.cpp PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra")
endif()

# --- Plugin (.dll or .so) ---------------------------------------------------

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
  set(XDB_DLL_NAME XDB_x64)
else()
  set(XDB_DLL_NAME XDB_x86)
endif()

add_library(Xdb SHARED
  ${XDB_DIR}/XdbRegister.cpp
  ${XDB_DIR}/XdbExports.cpp
  ${Z7_ROOT}/CPP/7zip/Archive/ArchiveExports.cpp
)
target_link_libraries(Xdb PRIVATE xdb_core)
target_compile_definitions(Xdb PRIVATE
  XDB_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
  XDB_VERSION_MINOR=${PROJECT_VERSION_MINOR}
)

if(WIN32)
  configure_file(${XDB_DIR}/Xdb.rc.in ${CMAKE_BINARY_DIR}/Xdb.rc @ONLY)
  target_sources(Xdb PRIVATE ${XDB_DIR}/Xdb.def ${CMAKE_BINARY_DIR}/Xdb.rc)
else()
  target_link_options(Xdb PRIVATE "LINKER:--version-script=${XDB_DIR}/Xdb.map" "LINKER:--no-undefined")
  set_target_properties(Xdb PROPERTIES LINK_DEPENDS ${XDB_DIR}/Xdb.map)
endif()

set_target_properties(Xdb PROPERTIES
  PREFIX ""
  OUTPUT_NAME ${XDB_DLL_NAME}
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

# --- Tests ------------------------------------------------------------------

if(XDB_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
