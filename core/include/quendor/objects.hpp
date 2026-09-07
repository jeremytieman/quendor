#pragma once

#include "quendor/header.hpp"
#include "quendor/memory.hpp"

#include <cstdint>
#include <optional>

namespace quendor {

/// V1-3 object table helpers (9-byte entries, 32 attrs, 31 default props).
class ObjectTable {
 public:
  ObjectTable() = default;
  ObjectTable(Memory* mem, const StoryHeader* hdr) : mem_(mem), hdr_(hdr) {}

  void reset(Memory* mem, const StoryHeader* hdr) {
    mem_ = mem;
    hdr_ = hdr;
  }

  [[nodiscard]] Address object_addr(Word obj) const;
  [[nodiscard]] Word parent(Word obj) const;
  [[nodiscard]] Word sibling(Word obj) const;
  [[nodiscard]] Word child(Word obj) const;
  void set_parent(Word obj, Word value);
  void set_sibling(Word obj, Word value);
  void set_child(Word obj, Word value);

  [[nodiscard]] bool attr(Word obj, int attr_num) const;
  void set_attr(Word obj, int attr_num);
  void clear_attr(Word obj, int attr_num);

  [[nodiscard]] Address properties_addr(Word obj) const;
  [[nodiscard]] Address short_name_addr(Word obj) const;

  /// Property data address, or 0 if absent. Optional length out-param.
  [[nodiscard]] Address prop_data_addr(Word obj, Word prop_num, int* length_out = nullptr) const;

  [[nodiscard]] Word get_prop(Word obj, Word prop_num) const;
  void put_prop(Word obj, Word prop_num, Word value);

  [[nodiscard]] Word get_prop_len(Address data_addr) const;
  [[nodiscard]] Word get_prop_addr(Word obj, Word prop_num) const;
  [[nodiscard]] Word get_next_prop(Word obj, Word prop_num) const;

  void remove_obj(Word obj);
  void insert_obj(Word obj, Word destination);

 private:
  Memory* mem_ = nullptr;
  const StoryHeader* hdr_ = nullptr;

  [[nodiscard]] Address defaults_base() const;
  [[nodiscard]] Address objects_base() const;
  [[nodiscard]] int max_default_props() const;
  [[nodiscard]] int object_entry_size() const;
};

}  // namespace quendor
