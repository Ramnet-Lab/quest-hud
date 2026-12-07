#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace hud::pb {

// Just enough of the protobuf wire format for Mumble's control messages:
// varint and length-delimited fields, written and read field by field.

class Writer {
 public:
  void varint(int field, uint64_t v);
  void boolean(int field, bool v) { varint(field, v ? 1 : 0); }
  void bytes(int field, std::string_view v);
  const std::string& data() const { return out_; }

 private:
  void raw(uint64_t v);
  std::string out_;
};

struct Field {
  int number = 0;
  int wireType = 0;        // 0 varint, 1 fixed64, 2 bytes, 5 fixed32
  uint64_t value = 0;      // varint and fixed values
  std::string_view bytes;  // wire type 2
};

class Reader {
 public:
  explicit Reader(std::string_view data) : data_(data) {}
  // The next field, or nullopt at the end or on malformed input.
  std::optional<Field> next();
  bool failed() const { return failed_; }

 private:
  bool readVarint(uint64_t& v);
  std::string_view data_;
  size_t pos_ = 0;
  bool failed_ = false;
};

}  // namespace hud::pb
