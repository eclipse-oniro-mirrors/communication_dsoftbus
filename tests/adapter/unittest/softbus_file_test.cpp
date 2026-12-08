/*
 * Copyright (c) 2022 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include "gtest/gtest.h"
#include <securec.h>

#include "softbus_adapter_errcode.h"
#include "softbus_adapter_file.h"
#include "softbus_def.h"
#include "softbus_error_code.h"

#define TEST_PATH_MAX 8

using namespace std;
using namespace testing::ext;

namespace OHOS {
const int32_t DEFAULT_NEW_PATH_AUTHORITY = 750;

const char *UT_DIR_PATH_A = "/data/local/tmp/dsoftbus_ut_dir_a";
const char *UT_DIR_PATH_C = "/data/local/tmp/dsoftbus_ut_dir_c";
const char *UT_DIR_PATH_MISSING = "/data/local/tmp/dsoftbus_ut_missing/sub";
const char *UT_FILE_IN_DIR = "/data/local/tmp/dsoftbus_ut_dir_a/sub.txt";
const char *UT_FILE_BLOCK = "/data/local/tmp/dsoftbus_ut_block";
const char *UT_FILE_CHILD_OF_BLOCK = "/data/local/tmp/dsoftbus_ut_block/child.txt";
const char *UT_FILE_MKDIR_FAIL = "/data/local/tmp/dsoftbus_ut_block/sub/child.txt";
const char *UT_FILE_EMPTY = "/data/local/tmp/dsoftbus_ut_empty.txt";
const char *UT_FILE_OVER_MAX = "/data/local/tmp/dsoftbus_ut_over_max.txt";
const char *UT_FILE_DATA = "/data/local/tmp/dsoftbus_ut_data.txt";
const char *UT_FILE_ABSENT = "/data/local/tmp/dsoftbus_ut_absent.txt";
const char *UT_FILE_DEV_FULL = "/dev/full";
const char *UT_DIR_TMP = "/data/local/tmp";
const int32_t UT_FILE_ERR_FD = 1 << 20;

class AdaptorDsoftbusFileTest : public testing::Test {
protected:
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp();
    void TearDown();
};
void AdaptorDsoftbusFileTest::SetUpTestCase(void) { }
void AdaptorDsoftbusFileTest::TearDownTestCase(void) { }
void AdaptorDsoftbusFileTest::SetUp() { }
void AdaptorDsoftbusFileTest::TearDown() { }

/*
 * @tc.name: SoftBusAdapter_ReadFileTest_001
 * @tc.desc: test SoftBusAdapter_ReadFile
 *           read file test
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusReadFileTest001, TestSize.Level1)
{
    int32_t fd = 0;
    uint32_t value = 0;
    int32_t ret;
    ret = SoftBusOpenFile(nullptr, SOFTBUS_O_RDONLY);
    EXPECT_EQ(SOFTBUS_INVALID_FD, ret);
    ret = SoftBusOpenFile("/data", SOFTBUS_O_RDONLY);
    EXPECT_NE(SOFTBUS_INVALID_FD, ret);
    fd = SoftBusOpenFile("/dev/urandom", SOFTBUS_O_RDONLY);
    EXPECT_NE(SOFTBUS_INVALID_FD, fd);
    ret = SoftBusReadFile(fd, nullptr, sizeof(uint32_t));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = SoftBusReadFile(fd, &value, sizeof(uint32_t));
    EXPECT_NE(SOFTBUS_ERR, ret);
    SoftBusCloseFile(SOFTBUS_INVALID_FD);
    SoftBusCloseFile(fd);
}

/*
 * @tc.name: SoftBusAdapter_OpenFileWithPermsTest_001
 * @tc.desc: test SoftBusAdapter_OpenFileWithPerms
 *           softbus open file with perms test
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusOpenFileWithPermsTest001, TestSize.Level1)
{
    int32_t fd = 0;
    int32_t ret =
        SoftBusOpenFileWithPerms(nullptr, SOFTBUS_O_WRONLY | SOFTBUS_O_CREATE, SOFTBUS_S_IRUSR | SOFTBUS_S_IWUSR);
    EXPECT_EQ(SOFTBUS_INVALID_FD, ret);
    fd = SoftBusOpenFileWithPerms(
        "/dev/urandom", SOFTBUS_O_WRONLY | SOFTBUS_O_CREATE, SOFTBUS_S_IRUSR | SOFTBUS_S_IWUSR);
    EXPECT_NE(SOFTBUS_INVALID_FD, fd);
    SoftBusCloseFile(fd);
}

/*
 * @tc.name: SoftBusAdapter_PreadFileTest_001
 * @tc.desc: test SoftBusAdapter_PreadFile
 *           pread file test
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusPreadFileTest001, TestSize.Level1)
{
    int32_t fd = 0;
    uint32_t value = 0;
    uint64_t readBytes = 4;
    uint64_t offset = 1;
    int64_t ret;
    fd = SoftBusOpenFile("/dev/urandom", SOFTBUS_O_RDONLY);
    EXPECT_NE(SOFTBUS_INVALID_FD, fd);
    ret = SoftBusPreadFile(fd, nullptr, readBytes, offset);
    EXPECT_EQ(SOFTBUS_ERR, ret);
    ret = SoftBusPreadFile(fd, &value, readBytes, offset);
    EXPECT_NE(SOFTBUS_ERR, ret);
    ret = SoftBusPwriteFile(fd, nullptr, readBytes, offset);
    EXPECT_EQ(SOFTBUS_ERR, ret);
    SoftBusCloseFile(fd);
}

/*
 * @tc.name: SoftBusAdapter_MakeDirTest_001
 * @tc.desc: test SoftBusAdapter_MakeDir
 *           make dir test
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusMakeDirTest001, TestSize.Level1)
{
    int32_t ret = SoftBusMakeDir(nullptr, DEFAULT_NEW_PATH_AUTHORITY);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/*
 * @tc.name: SoftBusAdapter_GetFileSizeTest_001
 * @tc.desc: test SoftBusAdapter_GetFileSize
 *           make dir test
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusGetFileSize001, TestSize.Level1)
{
    uint64_t fileSize = 0;
    int32_t ret = SoftBusGetFileSize(nullptr, &fileSize);
    EXPECT_EQ(SOFTBUS_ERR, ret);
    ret = SoftBusGetFileSize("/data", &fileSize);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = SoftBusGetFileSize("/dev/test", &fileSize);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/*
 * @tc.name: SoftBusAdapter_SoftBusWriteFileFd_001
 * @tc.desc: test SoftBusAdapter_SoftBusWriteFileFd
 *           SoftBusWriteFileFd will return SOFTBUS_FILE_ERR when given invalid param
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusWriteFileFd001, TestSize.Level1)
{
    int32_t fd = 1;
    string buff = "0123456";
    uint32_t len = buff.length();
    int32_t ret = SoftBusWriteFileFd(fd, buff.c_str(), 0);
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);
    ret = SoftBusWriteFileFd(fd, nullptr, len);
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);
    ret = SoftBusWriteFileFd(fd, nullptr, 0);
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);
}

/*
 * @tc.name: SoftBusAdapter_SoftBusAccessFile_001
 * @tc.desc: test SoftBusAdapter_SoftBusAccessFile
 *           SoftBusAccessFile will return SOFTBUS_ERR when given invalid param
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusAccessFile, TestSize.Level1)
{
    int32_t ret = SoftBusAccessFile(nullptr, F_OK);
    SoftBusRemoveFile(nullptr);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/*
 * @tc.name: SoftBusAdapter_SoftBusRealPath_001
 * @tc.desc: test SoftBusAdapter_SoftBusRealPath
 *           SoftBusRealPath will return NULL when given invalid param
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusRealPath, TestSize.Level1)
{
    string path = "./path";
    char absPath[TEST_PATH_MAX] = { 0 };
    char* ret = SoftBusRealPath(path.c_str(), nullptr);
    EXPECT_EQ(nullptr, ret);
    ret = SoftBusRealPath(nullptr, nullptr);
    EXPECT_EQ(nullptr, ret);
    ret = SoftBusRealPath(nullptr, absPath);
    EXPECT_EQ(nullptr, ret);
}

/*
 * @tc.name: SoftBusReadFileInvalidFdUt002
 * @tc.desc: SoftBusReadFile will return negative value when fd is invalid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusReadFileInvalidFdUt002, TestSize.Level1)
{
    uint32_t value = 0;
    int32_t ret = SoftBusReadFile(SOFTBUS_INVALID_FD, &value, sizeof(uint32_t));
    EXPECT_LT(ret, 0);
}

/*
 * @tc.name: SoftBusOpenFileNotExistUt002
 * @tc.desc: SoftBusOpenFile will return SOFTBUS_INVALID_FD when file do not exist
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusOpenFileNotExistUt002, TestSize.Level1)
{
    SoftBusRemoveFile(UT_FILE_ABSENT);
    int32_t ret = SoftBusOpenFile(UT_FILE_ABSENT, SOFTBUS_O_RDONLY);
    EXPECT_EQ(SOFTBUS_INVALID_FD, ret);
}

/*
 * @tc.name: SoftBusOpenFileWithPermsNotExistUt002
 * @tc.desc: SoftBusOpenFileWithPerms will return SOFTBUS_INVALID_FD when file do not exist
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusOpenFileWithPermsNotExistUt002, TestSize.Level1)
{
    SoftBusRemoveFile(UT_FILE_ABSENT);
    int32_t ret = SoftBusOpenFileWithPerms(UT_FILE_ABSENT, SOFTBUS_O_RDONLY, SOFTBUS_S_IRUSR);
    EXPECT_EQ(SOFTBUS_INVALID_FD, ret);
}

/*
 * @tc.name: SoftBusCloseFileInvalidFdUt002
 * @tc.desc: SoftBusCloseFile do nothing when close failed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusCloseFileInvalidFdUt002, TestSize.Level1)
{
    SoftBusCloseFile(UT_FILE_ERR_FD);
    EXPECT_EQ(SOFTBUS_INVALID_FD, SoftBusOpenFile(UT_FILE_ABSENT, SOFTBUS_O_RDONLY));
}

/*
 * @tc.name: SoftBusWriteFileFdInvalidFdUt002
 * @tc.desc: SoftBusWriteFileFd will return negative value when fd is invalid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusWriteFileFdInvalidFdUt002, TestSize.Level1)
{
    string buff = "0123456";
    uint32_t len = buff.length();
    int32_t ret = SoftBusWriteFileFd(SOFTBUS_INVALID_FD, buff.c_str(), len);
    EXPECT_LT(ret, 0);
    EXPECT_NE(static_cast<int32_t>(len), ret);
}

/*
 * @tc.name: SoftBusWriteFileFdSuccessUt003
 * @tc.desc: SoftBusWriteFileFd will return the length of data written when succeeded
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusWriteFileFdSuccessUt003, TestSize.Level1)
{
    string buff = "0123456";
    uint32_t len = buff.length();
    SoftBusRemoveFile(UT_FILE_DATA);
    int32_t fd = SoftBusOpenFileWithPerms(UT_FILE_DATA, SOFTBUS_O_RDWR | SOFTBUS_O_CREATE,
        SOFTBUS_S_IRUSR | SOFTBUS_S_IWUSR);
    EXPECT_NE(SOFTBUS_INVALID_FD, fd);
    int32_t ret = SoftBusWriteFileFd(fd, buff.c_str(), len);
    EXPECT_EQ(static_cast<int32_t>(len), ret);
    SoftBusCloseFile(fd);
    SoftBusRemoveFile(UT_FILE_DATA);
}

/*
 * @tc.name: SoftBusWriteFileWithDirUt002
 * @tc.desc: SoftBusWriteFile can create the directory of the file when it do not exist
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusWriteFileWithDirUt002, TestSize.Level1)
{
    char readBuf[16] = { 0 };
    SoftBusRemoveFile(UT_FILE_IN_DIR);
    SoftBusRemoveFile(UT_DIR_PATH_A);
    int32_t ret = SoftBusWriteFile(UT_FILE_IN_DIR, "abcd", 4);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = SoftBusReadFullFile(UT_FILE_IN_DIR, readBuf, sizeof(readBuf));
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_STREQ("abcd", readBuf);
    SoftBusRemoveFile(UT_FILE_IN_DIR);
    SoftBusRemoveFile(UT_DIR_PATH_A);
}

/*
 * @tc.name: SoftBusWriteFileMkdirFailUt003
 * @tc.desc: SoftBusWriteFile will return SOFTBUS_FILE_ERR when create directory failed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusWriteFileMkdirFailUt003, TestSize.Level1)
{
    SoftBusRemoveFile(UT_FILE_BLOCK);
    int32_t ret = SoftBusWriteFile(UT_FILE_BLOCK, "abcd", 4);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = SoftBusWriteFile(UT_FILE_MKDIR_FAIL, "abcd", 4);
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);
    SoftBusRemoveFile(UT_FILE_BLOCK);
}

/*
 * @tc.name: SoftBusWriteFileOpenFailUt004
 * @tc.desc: SoftBusWriteFile will return SOFTBUS_FILE_ERR when open file failed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusWriteFileOpenFailUt004, TestSize.Level1)
{
    SoftBusRemoveFile(UT_FILE_BLOCK);
    int32_t ret = SoftBusWriteFile(UT_FILE_BLOCK, "abcd", 4);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = SoftBusWriteFile(UT_FILE_CHILD_OF_BLOCK, "abcd", 4);
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);
    SoftBusRemoveFile(UT_FILE_BLOCK);
}

/*
 * @tc.name: SoftBusWriteFileDirPathUt005
 * @tc.desc: SoftBusWriteFile will return SOFTBUS_FILE_ERR when fileName is a directory
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusWriteFileDirPathUt005, TestSize.Level1)
{
    SoftBusRemoveFile(UT_DIR_PATH_C);
    int32_t ret = SoftBusMakeDir(UT_DIR_PATH_C, DEFAULT_NEW_PATH_AUTHORITY);
    EXPECT_EQ(SOFTBUS_ADAPTER_OK, ret);
    ret = SoftBusWriteFile(UT_DIR_PATH_C, "abcd", 4);
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);
    SoftBusRemoveFile(UT_DIR_PATH_C);
}

/*
 * @tc.name: SoftBusWriteFileWriteFailUt006
 * @tc.desc: SoftBusWriteFile will return SOFTBUS_FILE_ERR when write failed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusWriteFileWriteFailUt006, TestSize.Level1)
{
    int32_t ret = SoftBusWriteFile(UT_FILE_DEV_FULL, "abcd", 4);
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);
}

/*
 * @tc.name: SoftBusRealPathNotExistUt003
 * @tc.desc: SoftBusRealPath returns null when the path do not exist
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusRealPathNotExistUt003, TestSize.Level1)
{
    char absPath[SOFTBUS_MAX_PATH_LEN] = { 0 };
    SoftBusRemoveFile(UT_FILE_ABSENT);
    char* ret = SoftBusRealPath(UT_FILE_ABSENT, absPath);
    EXPECT_EQ(nullptr, ret);
}

/*
 * @tc.name: SoftBusReadFullFileNotExistUt002
 * @tc.desc: SoftBusReadFullFile will return SOFTBUS_FILE_ERR when file do not exist
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusReadFullFileNotExistUt002, TestSize.Level1)
{
    char readBuf[16] = { 0 };
    SoftBusRemoveFile(UT_FILE_ABSENT);
    int32_t ret = SoftBusReadFullFile(UT_FILE_ABSENT, readBuf, sizeof(readBuf));
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);
}

/*
 * @tc.name: SoftBusReadFullFileEmptyUt003
 * @tc.desc: SoftBusReadFullFile will return SOFTBUS_FILE_ERR when file length is zero
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusReadFullFileEmptyUt003, TestSize.Level1)
{
    char readBuf[16] = { 0 };
    SoftBusRemoveFile(UT_FILE_EMPTY);
    int32_t fd = SoftBusOpenFileWithPerms(UT_FILE_EMPTY, SOFTBUS_O_RDWR | SOFTBUS_O_CREATE | SOFTBUS_O_TRUNC,
        SOFTBUS_S_IRUSR | SOFTBUS_S_IWUSR);
    EXPECT_NE(SOFTBUS_INVALID_FD, fd);
    SoftBusCloseFile(fd);
    int32_t ret = SoftBusReadFullFile(UT_FILE_EMPTY, readBuf, sizeof(readBuf));
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);
    SoftBusRemoveFile(UT_FILE_EMPTY);
}

/*
 * @tc.name: SoftBusReadFullFileOverMaxUt004
 * @tc.desc: SoftBusReadFullFile will return SOFTBUS_FILE_ERR when file length is larger than maxLen
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusReadFullFileOverMaxUt004, TestSize.Level1)
{
    char readBuf[16] = { 0 };
    SoftBusRemoveFile(UT_FILE_OVER_MAX);
    int32_t ret = SoftBusWriteFile(UT_FILE_OVER_MAX, "0123456789abcdef", 16);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = SoftBusReadFullFile(UT_FILE_OVER_MAX, readBuf, 8);
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);
    SoftBusRemoveFile(UT_FILE_OVER_MAX);
}

/*
 * @tc.name: SoftBusReadFullFileDirUt005
 * @tc.desc: SoftBusReadFullFile will return SOFTBUS_FILE_ERR when fileName is a directory
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusReadFullFileDirUt005, TestSize.Level1)
{
    char readBuf[16] = { 0 };
    int32_t ret = SoftBusReadFullFile(UT_DIR_TMP, readBuf, sizeof(readBuf));
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);
}

/*
 * @tc.name: SoftBusReadFullFileAndSizeUt006
 * @tc.desc: SoftBusReadFullFileAndSize return the size of the file which is read
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusReadFullFileAndSizeUt006, TestSize.Level1)
{
    char readBuf[16] = { 0 };
    int32_t size = 0;
    SoftBusRemoveFile(UT_FILE_DATA);
    int32_t ret = SoftBusReadFullFileAndSize(UT_FILE_DATA, readBuf, sizeof(readBuf), nullptr);
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);
    ret = SoftBusWriteFile(UT_FILE_DATA, "abcdef", 6);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = SoftBusReadFullFileAndSize(UT_FILE_DATA, readBuf, sizeof(readBuf), &size);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(6, size);
    EXPECT_STREQ("abcdef", readBuf);
    SoftBusRemoveFile(UT_FILE_DATA);
}

/*
 * @tc.name: SoftBusRemoveFileNotExistUt002
 * @tc.desc: SoftBusRemoveFile do nothing when file do not exist
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusRemoveFileNotExistUt002, TestSize.Level1)
{
    SoftBusRemoveFile(UT_FILE_ABSENT);
    int32_t ret = SoftBusAccessFile(UT_FILE_ABSENT, SOFTBUS_F_OK);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/*
 * @tc.name: SoftBusMakeDirBranchesUt002
 * @tc.desc: SoftBusMakeDir returns exist/ok/err for different path
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusMakeDirBranchesUt002, TestSize.Level1)
{
    int32_t ret = SoftBusMakeDir(UT_DIR_TMP, DEFAULT_NEW_PATH_AUTHORITY);
    EXPECT_EQ(SOFTBUS_ADAPTER_FILE_EXIST, ret);
    SoftBusRemoveFile(UT_DIR_PATH_C);
    ret = SoftBusMakeDir(UT_DIR_PATH_C, DEFAULT_NEW_PATH_AUTHORITY);
    EXPECT_EQ(SOFTBUS_ADAPTER_OK, ret);
    ret = SoftBusMakeDir(UT_DIR_PATH_C, DEFAULT_NEW_PATH_AUTHORITY);
    EXPECT_EQ(SOFTBUS_ADAPTER_FILE_EXIST, ret);
    ret = SoftBusMakeDir(UT_DIR_PATH_MISSING, DEFAULT_NEW_PATH_AUTHORITY);
    EXPECT_EQ(SOFTBUS_ADAPTER_ERR, ret);
    SoftBusRemoveFile(UT_DIR_PATH_C);
}

/*
 * @tc.name: SoftBusGetFileSizeNullSizeUt002
 * @tc.desc: SoftBusGetFileSize will return SOFTBUS_ERR when fileSize is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusGetFileSizeNullSizeUt002, TestSize.Level1)
{
    int32_t ret = SoftBusGetFileSize(UT_DIR_TMP, nullptr);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/*
 * @tc.name: SoftBusRealPathSuccessUt002
 * @tc.desc: SoftBusRealPath returns the absolute path when realpath succeeded
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusRealPathSuccessUt002, TestSize.Level1)
{
    char absPath[SOFTBUS_MAX_PATH_LEN] = { 0 };
    char* ret = SoftBusRealPath(UT_DIR_TMP, absPath);
    EXPECT_NE(nullptr, ret);
    EXPECT_EQ(absPath, ret);
}

/*
 * @tc.name: SoftBusAccessFileBranchesUt002
 * @tc.desc: SoftBusAccessFile returns ok for existing path and err for absent path
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusAccessFileBranchesUt002, TestSize.Level1)
{
    SoftBusRemoveFile(UT_FILE_ABSENT);
    int32_t ret = SoftBusAccessFile(UT_DIR_TMP, SOFTBUS_F_OK);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = SoftBusAccessFile(UT_FILE_ABSENT, SOFTBUS_F_OK);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/*
 * @tc.name: SoftBusPreadPwriteFileInvalidFdUt002
 * @tc.desc: SoftBusPreadFile and SoftBusPwriteFile return negative value when fd is invalid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusPreadPwriteFileInvalidFdUt002, TestSize.Level1)
{
    uint32_t value = 0;
    int64_t ret = SoftBusPreadFile(SOFTBUS_INVALID_FD, &value, sizeof(uint32_t), 0);
    EXPECT_LT(ret, 0);
    ret = SoftBusPwriteFile(SOFTBUS_INVALID_FD, &value, sizeof(uint32_t), 0);
    EXPECT_LT(ret, 0);
}

/*
 * @tc.name: SoftBusPreadPwriteFileSuccessUt003
 * @tc.desc: SoftBusPreadFile and SoftBusPwriteFile return the length of data when succeeded
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AdaptorDsoftbusFileTest, SoftBusPreadPwriteFileSuccessUt003, TestSize.Level1)
{
    uint32_t writeValue = 0x12345678;
    uint32_t readValue = 0;
    SoftBusRemoveFile(UT_FILE_DATA);
    int32_t fd = SoftBusOpenFileWithPerms(UT_FILE_DATA, SOFTBUS_O_RDWR | SOFTBUS_O_CREATE | SOFTBUS_O_TRUNC,
        SOFTBUS_S_IRUSR | SOFTBUS_S_IWUSR);
    EXPECT_NE(SOFTBUS_INVALID_FD, fd);
    int64_t ret = SoftBusPwriteFile(fd, &writeValue, sizeof(uint32_t), 0);
    EXPECT_EQ(static_cast<int64_t>(sizeof(uint32_t)), ret);
    ret = SoftBusPreadFile(fd, &readValue, sizeof(uint32_t), 0);
    EXPECT_EQ(static_cast<int64_t>(sizeof(uint32_t)), ret);
    EXPECT_EQ(writeValue, readValue);
    SoftBusCloseFile(fd);
    SoftBusRemoveFile(UT_FILE_DATA);
}
} // namespace OHOS
