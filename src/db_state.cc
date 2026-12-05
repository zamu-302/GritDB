#include "db_state.h"

#include <cstdint>
#include <memory>
#include <string_view>

#include "coding.h"
#include "crc32c.h"
#include "filename.h"
#include "status.h"

namespace gritdb {

void EncodeState(const DBState &state, std::string *dst) {
  dst->append(kStateMagic);
  PutFixed64(dst, state.wal_number);
  PutFixed64(dst, state.next_file_number);
  PutFixed64(dst, state.last_sequence);
  PutFixed32(dst, static_cast<uint32_t>(state.tables.size()));
  auto val = crc32c::Value(dst->data(), dst->size());
  PutFixed32(dst, val);
}

Status DecodeState(std::string_view data, DBState *out) {
  if (data.size() < kStateFixedSize) {
    return Status::Corruption("size bigger than state fixed size.");
  }

  std::string_view magic = data.substr(8);
  if (magic.compare(kStateMagic) != 0) {
    return Status::Corruption("State Magic doesn't match datas state magic.");
  }
  data.remove_prefix(8);
  uint64_t wal_number;
  uint64_t next_file_number;
  uint64_t last_sequence;
  uint32_t count;
  uint32_t crc;
  GetFixed64(&data, &wal_number);
  GetFixed64(&data, &next_file_number);
  GetFixed64(&data, &last_sequence);
  GetFixed32(&data, &count);
  GetFixed32(&data, &crc);
  if (crc != crc32c::Value(data.data(), data.size())) {
    Status::Corruption("crc miss match.");
  }
  out->wal_number = wal_number;
  out->next_file_number = next_file_number;
  out->last_sequence = last_sequence;
  out->tables.reserve(count);
  for (int i = 0; i < count; i++) {
    out->tables.push_back(value_type && x);
  }
}

} // namespace gritdb
