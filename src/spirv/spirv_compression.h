#pragma once

#include <array>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

#include "spirv_code_buffer.h"
#include "spirv_module.h"

namespace dxvk {

  /**
   * \brief Compressed SPIR-V code buffer
   *
   * Implements a fast in-memory compression
   * to keep memory footprint low.
   */
  class SpirvCompressedBuffer {

  public:

    SpirvCompressedBuffer();

    SpirvCompressedBuffer(const SpirvCodeBuffer& code);
    
    ~SpirvCompressedBuffer();
    
    SpirvCodeBuffer decompress() const;

  private:

    size_t                m_size;
    std::vector<uint32_t> m_code;

    void encodeDword(uint32_t dw);

    uint32_t decodeDword(size_t& offset) const;

  };

  // Immutable raw code is readable even while another thread compresses it.
  // All pointers are published under a short lock; expensive work is outside it.
  class SpirvCodeStorage {
  public:
    void initialize(SpirvCodeBuffer&& code, bool defer) {
      if (defer)
        m_raw = std::make_shared<const SpirvCodeBuffer>(std::move(code));
      else
        m_immediate.emplace(code);
    }

    void initializeDeferred(SpirvCodeBuffer&& header, SpirvCodeBuffer&& body, bool compress) {
      m_raw = std::make_shared<const SpirvCodeBuffer>(std::move(header));
      m_body.emplace(std::move(body));
      m_shouldCompress = compress;
    }

    size_t claimCompression() {
      if (m_immediate)
        return 0;
      std::lock_guard<dxvk::mutex> lock(m_mutex);
      if (!m_raw || m_claimed)
        return 0;
      m_claimed = true;
      return m_raw->size() + (m_body ? m_body->size() : 0);
    }

    void compress() {
      std::shared_ptr<const SpirvCodeBuffer> raw;
      {
        std::lock_guard<dxvk::mutex> lock(m_mutex);
        finalizeLocked();
        raw = m_raw;
      }
      if (!raw || !m_shouldCompress)
        return;

      auto compressed = std::make_shared<const SpirvCompressedBuffer>(*raw);
      {
        std::lock_guard<dxvk::mutex> lock(m_mutex);
        m_compressed = std::move(compressed);
        m_raw.reset();
      }
    }

    SpirvCodeBuffer read() const {
      if (m_immediate)
        return m_immediate->decompress();
      std::shared_ptr<const SpirvCodeBuffer> raw;
      std::shared_ptr<const SpirvCompressedBuffer> compressed;
      {
        std::lock_guard<dxvk::mutex> lock(m_mutex);
        finalizeLocked();
        raw = m_raw;
        compressed = m_compressed;
      }
      return raw ? *raw : compressed->decompress();
    }

  private:
    // Written only at construction and never changed after publication.
    std::optional<SpirvCompressedBuffer> m_immediate;
    mutable dxvk::mutex m_mutex;
    mutable std::shared_ptr<const SpirvCodeBuffer> m_raw;
    mutable std::optional<SpirvCodeBuffer> m_body;
    bool m_shouldCompress = true;

    // Called only with m_mutex held. First use may do the work if the
    // compiler worker has not reached this shader yet. Publish atomically.
    void finalizeLocked() const {
      if (!m_body)
        return;
      auto code = std::make_shared<SpirvCodeBuffer>(*m_raw);
      SpirvModule::appendFunctionCode(*code, *m_body);
      m_raw = std::move(code);
      m_body.reset();
    }
    std::shared_ptr<const SpirvCompressedBuffer> m_compressed;
    bool m_claimed = false;
  };

}