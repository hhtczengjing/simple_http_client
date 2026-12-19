#include <gtest/gtest.h>
#include "internal/file_util.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

namespace simple_http_client {
namespace {

class FileUtilTest : public ::testing::Test {
protected:
    void SetUp() override {
        const auto unique = std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count());
        root_ = std::filesystem::temp_directory_path() /
            ("simple_http_client_file_util_" + unique);
        std::filesystem::remove_all(root_);
        std::filesystem::create_directories(root_);
    }

    void TearDown() override {
        std::error_code error;
        std::filesystem::remove_all(root_, error);
    }

    std::filesystem::path root_;
};

TEST_F(FileUtilTest, FileExistsDistinguishesFilesAndMissingPaths) {
    const auto file = root_ / "exists.txt";
    EXPECT_FALSE(internal::FileExists(file.string()));

    std::ofstream output(file, std::ios::binary);
    output << "data";
    output.close();

    EXPECT_TRUE(internal::FileExists(file.string()));
    EXPECT_TRUE(internal::FileExists(root_.string()));
}

TEST_F(FileUtilTest, CreatesNestedDirectoriesAndSucceedsForExistingDirectory) {
    const auto nested = root_ / "a" / "b" / "c";
    EXPECT_TRUE(internal::CreateDirectory(nested.string()));
    EXPECT_TRUE(std::filesystem::is_directory(nested));
    EXPECT_TRUE(internal::CreateDirectory(nested.string()));
}

TEST_F(FileUtilTest, CreateDirectoryReturnsFalseWhenParentIsAFile) {
    const auto blocker = root_ / "blocker";
    std::ofstream output(blocker, std::ios::binary);
    output << "x";
    output.close();

    EXPECT_FALSE(internal::CreateDirectory((blocker / "child").string()));
}

TEST_F(FileUtilTest, DeletesFilesAndReportsMissingOrNonEmptyTargets) {
    const auto file = root_ / "delete.txt";
    {
        std::ofstream output(file, std::ios::binary);
        output << "data";
    }

    EXPECT_TRUE(internal::DeleteFile(file.string()));
    EXPECT_FALSE(internal::DeleteFile(file.string()));
    EXPECT_FALSE(internal::DeleteFile((root_ / "missing").string()));

    const auto non_empty = root_ / "non-empty";
    std::filesystem::create_directories(non_empty);
    std::ofstream output(non_empty / "child.txt", std::ios::binary);
    output << "child";
    output.close();
    EXPECT_FALSE(internal::DeleteFile(non_empty.string()));

    const auto empty = root_ / "empty";
    std::filesystem::create_directories(empty);
    EXPECT_TRUE(internal::DeleteFile(empty.string()));
}

}  // namespace
}  // namespace simple_http_client
