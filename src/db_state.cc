#include "db_state.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

#include "coding.h"
#include "crc32c.h"
#include "filename.h"
#include "filesystem.h"
#include "status.h"

namespace gritdb {

void EncodeState(const DBState &state, std::string *dst) {
  dst->append(kStateMagic);
  PutFixed64(dst, state.wal_number);
  PutFixed64(dst, state.next_file_number);
  PutFixed64(dst, state.last_sequence);
  PutFixed32(dst, static_cast<uint32_t>(state.tables.size()));
  for (const auto table : state.tables) {
    PutFixed64(dst, table);
  }
  auto val = crc32c::Value(dst->data(), dst->size());
  PutFixed32(dst, val);
}

Status DecodeState(std::string_view data, DBState *out) {
  if (data.size() < kStateFixedSize) {
    return Status::Corruption("size is smaller than state fixed size.");
  }

  if (!data.starts_with(kStateMagic)) {
    return Status::Corruption("State Magic doesn't match datas state magic.");
  }
  uint64_t wal_number;
  uint64_t next_file_number;
  uint64_t last_sequence;
  uint32_t count;
  uint32_t curr_crc;
  uint32_t crc;
  std::vector<uint64_t> tables;

  crc = crc32c::Value(data.data(), data.size() - 4);
  curr_crc = DecodeFixed32(data.data() + data.size() - 4);

  if (crc != curr_crc) {
    return Status::Corruption("crc miss match.");
  }

  data.remove_prefix(8);
  GetFixed64(&data, &wal_number);
  GetFixed64(&data, &next_file_number);
  GetFixed64(&data, &last_sequence);
  GetFixed32(&data, &count);

  const size_t table_bytes = data.size() - 4;
  if (table_bytes % 8 != 0 || table_bytes / 8 != count) {
    return Status::Corruption("table count does not match state size.");
  }
  tables.reserve(count);
  for (uint32_t i = 0; i < count; i++) {
    uint64_t curr_table;
    GetFixed64(&data, &curr_table);
    tables.push_back(curr_table);
  }

  out->wal_number = wal_number;
  out->next_file_number = next_file_number;
  out->last_sequence = last_sequence;
  out->tables = std::move(tables);
  return Status::OK();
}

Status WriteState(FileSystem *fs, const std::string &dir,
                  const DBState &state) {

  std::string bytes;
  EncodeState(state, &bytes);

  std::string tmp_path = TempFileName(dir);
  std::string curr_path = CurrentFileName(dir);
  std::unique_ptr<WritableFile> file;
  Status s = fs->NewWritableFile(tmp_path, &file);
  if (!s.ok()) {
    return s;
  }
  s = file->Append(bytes);
  if (!s.ok()) {
    (void)fs->DeleteFile(tmp_path);
    return s;
  }
  s = file->Flush();
  if (!s.ok()) {
    return s;
  }
  s = file->Sync();
  if (!s.ok()) {
    return s;
  }
  s = file->Close();
  if (!s.ok()) {
    return s;
  }

  s = fs->RenameFile(tmp_path, curr_path);
  if (!s.ok()) {
    return s;
  }
  return fs->SyncDir(dir);
}
Status ReadState(FileSystem *fs, const std::string &dir, DBState *out) {
  std::string bytes;
  Status s = ReadFileToString(fs, CurrentFileName(dir), &bytes);
  if (!s.ok()) {
    return s;
  }
  return DecodeState(bytes, out);
}

} // namespace gritdb
