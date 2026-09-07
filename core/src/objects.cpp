#include "quendor/objects.hpp"

#include <stdexcept>

namespace quendor {

Address ObjectTable::defaults_base() const {
  return hdr_->object_table;
}

int ObjectTable::max_default_props() const {
  return (static_cast<int>(hdr_->version) <= 3) ? 31 : 63;
}

int ObjectTable::object_entry_size() const {
  return (static_cast<int>(hdr_->version) <= 3) ? 9 : 14;
}

Address ObjectTable::objects_base() const {
  return defaults_base() + static_cast<Address>(max_default_props()) * 2;
}

Address ObjectTable::object_addr(Word obj) const {
  if (obj == 0) {
    throw std::runtime_error("object 0 has no entry");
  }
  return objects_base() + static_cast<Address>(obj - 1) * static_cast<Address>(object_entry_size());
}

Word ObjectTable::parent(Word obj) const {
  if (obj == 0) {
    return 0;
  }
  const Address a = object_addr(obj);
  if (object_entry_size() == 9) {
    return mem_->read8(a + 4);
  }
  return mem_->read16(a + 6);
}

Word ObjectTable::sibling(Word obj) const {
  if (obj == 0) {
    return 0;
  }
  const Address a = object_addr(obj);
  if (object_entry_size() == 9) {
    return mem_->read8(a + 5);
  }
  return mem_->read16(a + 8);
}

Word ObjectTable::child(Word obj) const {
  if (obj == 0) {
    return 0;
  }
  const Address a = object_addr(obj);
  if (object_entry_size() == 9) {
    return mem_->read8(a + 6);
  }
  return mem_->read16(a + 10);
}

void ObjectTable::set_parent(Word obj, Word value) {
  const Address a = object_addr(obj);
  if (object_entry_size() == 9) {
    mem_->write8(a + 4, static_cast<Byte>(value));
  } else {
    mem_->write16(a + 6, value);
  }
}

void ObjectTable::set_sibling(Word obj, Word value) {
  const Address a = object_addr(obj);
  if (object_entry_size() == 9) {
    mem_->write8(a + 5, static_cast<Byte>(value));
  } else {
    mem_->write16(a + 8, value);
  }
}

void ObjectTable::set_child(Word obj, Word value) {
  const Address a = object_addr(obj);
  if (object_entry_size() == 9) {
    mem_->write8(a + 6, static_cast<Byte>(value));
  } else {
    mem_->write16(a + 10, value);
  }
}

bool ObjectTable::attr(Word obj, int attr_num) const {
  if (obj == 0) {
    return false;
  }
  const Address a = object_addr(obj);
  const int byte_index = attr_num / 8;
  const int bit = 7 - (attr_num % 8);
  const Byte b = mem_->read8(a + static_cast<Address>(byte_index));
  return (b & (1u << bit)) != 0;
}

void ObjectTable::set_attr(Word obj, int attr_num) {
  const Address a = object_addr(obj);
  const int byte_index = attr_num / 8;
  const int bit = 7 - (attr_num % 8);
  const Address ba = a + static_cast<Address>(byte_index);
  mem_->write8(ba, static_cast<Byte>(mem_->read8(ba) | (1u << bit)));
}

void ObjectTable::clear_attr(Word obj, int attr_num) {
  const Address a = object_addr(obj);
  const int byte_index = attr_num / 8;
  const int bit = 7 - (attr_num % 8);
  const Address ba = a + static_cast<Address>(byte_index);
  mem_->write8(ba, static_cast<Byte>(mem_->read8(ba) & ~(1u << bit)));
}

Address ObjectTable::properties_addr(Word obj) const {
  const Address a = object_addr(obj);
  if (object_entry_size() == 9) {
    return mem_->read16(a + 7);
  }
  return mem_->read16(a + 12);
}

Address ObjectTable::short_name_addr(Word obj) const {
  const Address prop = properties_addr(obj);
  return prop + 1;
}

Address ObjectTable::prop_data_addr(Word obj, Word prop_num, int* length_out) const {
  Address p = properties_addr(obj);
  const Byte text_words = mem_->read8(p);
  p += 1 + static_cast<Address>(text_words) * 2;

  if (object_entry_size() == 9) {
    while (true) {
      const Byte size = mem_->read8(p);
      if (size == 0) {
        break;
      }
      const Word num = size & 0x1F;
      const int len = (size >> 5) + 1;
      const Address data = p + 1;
      if (num == prop_num) {
        if (length_out) {
          *length_out = len;
        }
        return data;
      }
      p = data + static_cast<Address>(len);
    }
  } else {
    while (true) {
      const Byte first = mem_->read8(p);
      if (first == 0) {
        break;
      }
      const Word num = first & 0x3F;
      int len = 0;
      Address data = 0;
      if (first & 0x80) {
        const Byte second = mem_->read8(p + 1);
        len = second & 0x3F;
        if (len == 0) {
          len = 64;
        }
        data = p + 2;
      } else {
        len = (first & 0x40) ? 2 : 1;
        data = p + 1;
      }
      if (num == prop_num) {
        if (length_out) {
          *length_out = len;
        }
        return data;
      }
      p = data + static_cast<Address>(len);
    }
  }
  if (length_out) {
    *length_out = 0;
  }
  return 0;
}

Word ObjectTable::get_prop(Word obj, Word prop_num) const {
  int len = 0;
  const Address data = prop_data_addr(obj, prop_num, &len);
  if (data == 0) {
    if (prop_num == 0 || prop_num > static_cast<Word>(max_default_props())) {
      return 0;
    }
    return mem_->read16(defaults_base() + static_cast<Address>(prop_num - 1) * 2);
  }
  if (len == 1) {
    return mem_->read8(data);
  }
  if (len == 2) {
    return mem_->read16(data);
  }
  throw std::runtime_error("get_prop: property length not 1 or 2 (Q-ERR-3)");
}

void ObjectTable::put_prop(Word obj, Word prop_num, Word value) {
  int len = 0;
  const Address data = prop_data_addr(obj, prop_num, &len);
  if (data == 0) {
    throw std::runtime_error("put_prop: property does not exist");
  }
  if (len == 1) {
    mem_->write8(data, static_cast<Byte>(value & 0xFF));
  } else if (len == 2) {
    mem_->write16(data, value);
  } else {
    throw std::runtime_error("put_prop: property length not 1 or 2 (Q-ERR-3)");
  }
}

Word ObjectTable::get_prop_len(Address data_addr) const {
  if (data_addr == 0) {
    return 0;
  }
  if (object_entry_size() == 9) {
    const Byte size = mem_->read8(data_addr - 1);
    return static_cast<Word>((size >> 5) + 1);
  }
  const Byte maybe = mem_->read8(data_addr - 1);
  if (maybe & 0x80) {
    const Byte second = maybe;
    int len = second & 0x3F;
    if (len == 0) {
      len = 64;
    }
    return static_cast<Word>(len);
  }
  const Byte first = mem_->read8(data_addr - 1);
  if (first & 0x80) {
    int len = first & 0x3F;
    if (len == 0) {
      len = 64;
    }
    return static_cast<Word>(len);
  }
  return (first & 0x40) ? 2 : 1;
}

Word ObjectTable::get_prop_addr(Word obj, Word prop_num) const {
  return static_cast<Word>(prop_data_addr(obj, prop_num, nullptr));
}

Word ObjectTable::get_next_prop(Word obj, Word prop_num) const {
  Address p = properties_addr(obj);
  const Byte text_words = mem_->read8(p);
  p += 1 + static_cast<Address>(text_words) * 2;

  Word found_after = 0xFFFF;
  bool take_next = (prop_num == 0);

  if (object_entry_size() == 9) {
    while (true) {
      const Byte size = mem_->read8(p);
      if (size == 0) {
        break;
      }
      const Word num = size & 0x1F;
      const int len = (size >> 5) + 1;
      if (take_next) {
        return num;
      }
      if (num == prop_num) {
        take_next = true;
      }
      p += 1 + static_cast<Address>(len);
    }
  } else {
    while (true) {
      const Byte first = mem_->read8(p);
      if (first == 0) {
        break;
      }
      const Word num = first & 0x3F;
      int len = 0;
      Address data = 0;
      if (first & 0x80) {
        const Byte second = mem_->read8(p + 1);
        len = second & 0x3F;
        if (len == 0) {
          len = 64;
        }
        data = p + 2;
      } else {
        len = (first & 0x40) ? 2 : 1;
        data = p + 1;
      }
      if (take_next) {
        return num;
      }
      if (num == prop_num) {
        take_next = true;
      }
      p = data + static_cast<Address>(len);
    }
  }
  (void)found_after;
  return 0;
}

void ObjectTable::remove_obj(Word obj) {
  if (obj == 0) {
    return;
  }
  const Word p = parent(obj);
  if (p == 0) {
    set_sibling(obj, 0);
    return;
  }
  const Word sib = sibling(obj);
  Word c = child(p);
  if (c == obj) {
    set_child(p, sib);
  } else {
    while (c != 0) {
      const Word next = sibling(c);
      if (next == obj) {
        set_sibling(c, sib);
        break;
      }
      c = next;
    }
  }
  set_parent(obj, 0);
  set_sibling(obj, 0);
}

void ObjectTable::insert_obj(Word obj, Word destination) {
  if (obj == 0) {
    return;
  }
  remove_obj(obj);
  if (destination == 0) {
    return;
  }
  const Word old_child = child(destination);
  set_parent(obj, destination);
  set_sibling(obj, old_child);
  set_child(destination, obj);
}

}  // namespace quendor
