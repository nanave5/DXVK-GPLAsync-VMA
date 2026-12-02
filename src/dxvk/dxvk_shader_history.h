#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <deque>
#include <memory>
#include <iterator>
#include <mutex>
#include <vector>

namespace dxvk {
  // Process-local history of already accepted bytecode. Never reads files or
  // retains pointers into application memory. All limits refer to source data.
  template<typename Key>
  class DxvkShaderHistory {
  public:
    static constexpr size_t MaxBytes = 4u << 20;
    static constexpr size_t MaxShaderBytes = 256u << 10;
    static constexpr size_t MaxRecords = 64;
    static constexpr size_t WarmCount = 8;

    struct Record {
      Key key;
      std::vector<uint32_t> words;
      size_t size() const { return words.size() * sizeof(uint32_t); }
    };
    using Entry = std::shared_ptr<const Record>;

    void remember(const Key& key, const void* bytes, size_t size) {
      if (!bytes || !size || size > MaxShaderBytes || size % sizeof(uint32_t))
        return;
      std::lock_guard<std::mutex> lock(m_mutex);
      auto found = std::find_if(m_entries.begin(), m_entries.end(),
        [&](const Entry& e) { return e->key.eq(key); });
      if (found != m_entries.end()) {
        // Move to the newest position without copying the bytecode.
        std::rotate(found, std::next(found), m_entries.end());
        return;
      }
      auto entry = std::make_shared<Record>(Record{key, std::vector<uint32_t>(size / 4)});
      std::memcpy(entry->words.data(), bytes, size);
      while (!m_entries.empty() && (m_bytes + size > MaxBytes || m_entries.size() >= MaxRecords)) {
        m_bytes -= m_entries.front()->size();
        m_entries.pop_front();
      }
      m_entries.push_back(std::move(entry));
      m_bytes += size;
    }

    std::vector<Entry> recent(size_t count = WarmCount) {
      std::lock_guard<std::mutex> lock(m_mutex);
      count = std::min(count, m_entries.size());
      return std::vector<Entry>(m_entries.rbegin(), m_entries.rbegin() + count);
    }

  private:
    std::mutex m_mutex;
    std::deque<Entry> m_entries;
    size_t m_bytes = 0;
  };
}
