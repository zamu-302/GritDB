#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "filesystem.h"
#include "status.h"

namespace gritdb {

inline constexpr std::string_view kStateMagic = "GRITCUR1";
inline constexpr size_t kStateFixedSize = 40;

struct DBState {
  uint64_t wal_number = 0;
  uint64_t next_file_number = 1;
  uint64_t last_sequence = 0;
  std::vector<uint64_t> tables;
};

void EncodeState(const DBState &state, std::string *dst);
Status DecodeState(std::string_view data, DBState *out);
Status WriteState(FileSystem *fs, const std::string &dir, const DBState &state);
Status ReadState(FileSystem *fs, const std::string &dir, DBState *out);

} // namespace gritdb
