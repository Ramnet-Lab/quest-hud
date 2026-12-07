#include "radio/protobuf_wire.h"

namespace hud::pb {

void Writer::raw(uint64_t v) {
  while (v >= 0x80) {
    out_.push_back(static_cast<char>((v & 0x7F) | 0x80));
    v >>= 7;
  }
  out_.push_back(static_cast<char>(v));
}

void Writer::varint(int field, uint64_t v) {
  raw(static_cast<uint64_t>(field) << 3);
  raw(v);
}

void Writer::bytes(int field, std::string_view v) {
  raw((static_cast<uint64_t>(field) << 3) | 2);
  raw(v.size());
  out_.append(v);
}

bool Reader::readVarint(uint64_t& v) {
  v = 0;
  for (int shift = 0; shift < 64; shift += 7) {
    if (pos_ >= data_.size()) return false;
    const auto b = static_cast<uint8_t>(data_[pos_++]);
    v |= static_cast<uint64_t>(b & 0x7F) << shift;
    if (!(b & 0x80)) return true;
  }
  return false;
}

std::optional<Field> Reader::next() {
  if (failed_ || pos_ >= data_.size()) return std::nullopt;
  uint64_t key;
  if (!readVarint(key)) {
    failed_ = true;
    return std::nullopt;
  }
  Field f;
  f.number = static_cast<int>(key >> 3);
  f.wireType = static_cast<int>(key & 7);
  switch (f.wireType) {
    case 0:
      if (!readVarint(f.value)) failed_ = true;
      break;
    case 1:
    case 5: {
      const size_t n = f.wireType == 1 ? 8 : 4;
      if (pos_ + n > data_.size()) {
        failed_ = true;
        break;
      }
      for (size_t i = 0; i < n; ++i) f.value |= static_cast<uint64_t>(static_cast<uint8_t>(data_[pos_ + i])) << (8 * i);
      pos_ += n;
      break;
    }
    case 2: {
      uint64_t len;
      if (!readVarint(len) || len > data_.size() - pos_) {
        failed_ = true;
        break;
      }
      f.bytes = data_.substr(pos_, len);
      pos_ += len;
      break;
    }
    default:
      failed_ = true;
  }
  if (failed_) return std::nullopt;
  return f;
}

}  // namespace hud::pb
