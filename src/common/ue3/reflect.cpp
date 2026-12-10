#include "common/ue3/reflect.h"

#include <chrono>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include <rex/memory/utils.h>

#include "common/memory.h"
#include "common/ue3/engine.h"

namespace ao2::ue3
{
  namespace
  {
    using mem::IsObjectPointer;
    using mem::LoadU32;

    constexpr uint32_t kPropertyOffset = 0x64;
    constexpr uint32_t kBoolMask = 0x80; // UBoolProperty::BitMask
    constexpr uint64_t kRetryMs = 5000;

    // One page query per object made a lookup take minutes (the game thread
    // stalled at a level start): regions found readable during one scan are
    // remembered for that scan only, as memory may be freed between scans.
    thread_local std::vector<std::pair<const uint8_t *, const uint8_t *>> t_readable;

    struct Scan
    {
      Scan() { t_readable.clear(); }
      ~Scan() { t_readable.clear(); }
    };

    bool Readable(const uint8_t *base, uint32_t address, uint32_t size)
    {
      const uint8_t *begin = base + address;
      const uint8_t *end = begin + size;
      for (const auto &[lo, hi] : t_readable)
      {
        if (begin >= lo && end <= hi)
        {
          return true;
        }
      }
      const auto page_mask = ~(uintptr_t(rex::memory::page_size()) - 1);
      const auto *page = reinterpret_cast<const uint8_t *>(uintptr_t(begin) & page_mask);
      size_t length = 1;
      rex::memory::PageAccess access = rex::memory::PageAccess::kNoAccess;
      if (!rex::memory::QueryProtect(const_cast<uint8_t *>(page), length, access) ||
          access == rex::memory::PageAccess::kNoAccess)
      {
        return false;
      }
      if (t_readable.size() < 4096)
      {
        t_readable.emplace_back(page, page + length);
      }
      return end <= page + length;
    }

    std::string NameString(const uint8_t *base, uint32_t index)
    {
      const uint32_t names = LoadU32(base, kGNames);
      if (index >= 0x100000 || !names)
      {
        return {};
      }
      const uint32_t entry = LoadU32(base, names + index * 4);
      if (!IsObjectPointer(entry) || !Readable(base, entry + 16, 64))
      {
        return {};
      }
      const char *s = reinterpret_cast<const char *>(base + entry + 16);
      const size_t n = strnlen(s, 64);
      for (size_t i = 0; i < n; ++i)
      {
        if (s[i] < 32 || s[i] > 126)
        {
          return {};
        }
      }
      return std::string(s, n);
    }

    bool NameIs(const uint8_t *base, uint32_t object, const char *name)
    {
      return IsObjectPointer(object) && Readable(base, object, 56) &&
             NameString(base, LoadU32(base, object + kObjName)) == name;
    }

    uint32_t ObjectAt(const uint8_t *base, uint32_t index)
    {
      const uint32_t data = LoadU32(base, kGObjObjects);
      return data ? LoadU32(base, data + index * 4) : 0;
    }

    uint32_t ObjectCount(const uint8_t *base)
    {
      return LoadU32(base, kGObjObjects + 4);
    }

    std::mutex g_mutex;
    std::map<std::string, std::pair<uint32_t, uint64_t>> g_classes; // class, when looked for
    std::map<std::string, Field> g_fields;                      // offset, bool mask
  } // namespace

  uint32_t FindClass(const uint8_t *base, const char *name)
  {
    std::lock_guard lock(g_mutex);
    const uint64_t now = uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
                                      std::chrono::steady_clock::now().time_since_epoch())
                                      .count());
    if (auto it = g_classes.find(name);
        it != g_classes.end() && (it->second.first || now - it->second.second < kRetryMs))
    {
      return it->second.first;
    }
    Scan scan;
    uint32_t found = 0;
    for (uint32_t i = 0, n = ObjectCount(base); i < n && !found; ++i)
    {
      const uint32_t o = ObjectAt(base, i);
      if (!NameIs(base, o, name))
      {
        continue;
      }
      const uint32_t cls = LoadU32(base, o + kObjClass);
      if (NameIs(base, cls, "Class") || NameIs(base, cls, "ScriptStruct"))
      {
        found = o;
      }
    }
    g_classes[name] = {found, now};
    return found;
  }

  Field FindField(const uint8_t *base, const char *cls, const char *prop)
  {
    const std::string key = std::string(cls) + "." + prop;
    {
      std::lock_guard lock(g_mutex);
      if (auto it = g_fields.find(key); it != g_fields.end())
      {
        return it->second;
      }
    }
    const uint32_t owner = FindClass(base, cls);
    if (!owner)
    {
      return {}; // not loaded yet: looked up again later
    }
    Scan scan;
    Field field;
    for (uint32_t i = 0, n = ObjectCount(base); i < n && field.offset < 0; ++i)
    {
      const uint32_t o = ObjectAt(base, i);
      if (!NameIs(base, o, prop) || LoadU32(base, o + kObjOuter) != owner)
      {
        continue;
      }
      const uint32_t pc = LoadU32(base, o + kObjClass);
      const std::string type = IsObjectPointer(pc) && Readable(base, pc, 56)
                                   ? NameString(base, LoadU32(base, pc + kObjName))
                                   : "";
      if (type.size() > 8 && type.ends_with("Property"))
      {
        field.offset = int32_t(LoadU32(base, o + kPropertyOffset));
        field.mask = type == "BoolProperty" ? LoadU32(base, o + kBoolMask) : 0;
      }
    }
    std::lock_guard lock(g_mutex);
    g_fields[key] = field;
    return field;
  }

  int32_t PropertyOffset(const uint8_t *base, const char *cls, const char *prop)
  {
    return FindField(base, cls, prop).offset;
  }

  bool ReadBool(const uint8_t *base, uint32_t object, const Field &field)
  {
    return field.IsBool() && (LoadU32(base, object + uint32_t(field.offset)) & field.mask) != 0;
  }
} // namespace ao2::ue3
