#include "engine/file/game_files_test_util.h"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <ios>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "absl/log/check.h"
#include "absl/strings/str_cat.h"
#include "base/unaligned.h"
#include "engine/crypto/crc.h"
#include "engine/file/search_paths.h"
#include "gtest/gtest.h"

namespace engine::file {

TestGameFiles::~TestGameFiles() {
  if (!directory_.empty()) {
    SearchPaths::Clear();
    std::error_code ignored;
    std::filesystem::remove_all(directory_, ignored);
  }
}

void TestGameFiles::Write(const std::string_view name,
                          const std::string_view contents) {
  std::ofstream file(Path(name), std::ios::binary);
  file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
  CHECK(file.good()) << "could not write " << name;
}

std::filesystem::path TestGameFiles::Path(const std::string_view name) {
  return Directory() / name;
}

const std::filesystem::path& TestGameFiles::Directory() {
  if (directory_.empty()) {
    const testing::TestInfo* test =
        testing::UnitTest::GetInstance()->current_test_info();
    // The twin tests of the two games have the same name and ctest may run them
    // at the same time, so the source file is part of the name too.
    const std::size_t source_hash = std::hash<std::string_view>{}(test->file());
    directory_ =
        std::filesystem::temp_directory_path() /
        absl::StrCat("cnc_test_files_", test->test_suite_name(), "_",
                     test->name(), "_", absl::Hex(source_hash), ".dir");
    std::filesystem::remove_all(directory_);
    std::filesystem::create_directories(directory_);
    SearchPaths::Add(directory_.string());
  }
  return directory_;
}

std::string MixOf(
    const std::vector<std::pair<std::string_view, std::string>>& files) {
  struct Entry {
    int32_t crc;
    int32_t offset;
    int32_t size;
  };
  std::vector<Entry> index;
  std::string data;
  for (const auto& [name, contents] : files) {
    index.push_back({.crc = std::bit_cast<int32_t>(CrcEngine::Compute(name)),
                     .offset = static_cast<int32_t>(data.size()),
                     .size = static_cast<int32_t>(contents.size())});
    data += contents;
  }
  // The archive finds a file by a binary search for its name's CRC.
  std::ranges::sort(index, {}, &Entry::crc);
  std::vector<std::byte> header(6 + (index.size() * sizeof(Entry)));
  const std::span<std::byte> bytes(header);
  base::WriteUnaligned<int16_t>(bytes, static_cast<int16_t>(index.size()));
  base::WriteUnaligned<int32_t>(bytes.subspan(2),
                                static_cast<int32_t>(data.size()));
  for (size_t i = 0; i < index.size(); ++i) {
    base::WriteUnaligned(bytes.subspan(6 + (i * sizeof(Entry))), index.at(i));
  }
  std::string mix(header.size(), '\0');
  std::ranges::transform(header, mix.begin(), [](const std::byte b) {
    return static_cast<char>(b);
  });
  return mix + data;
}

}  // namespace engine::file
