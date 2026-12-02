#pragma once

#include "../util/thread.h"

namespace dxvk {
  // One bounded, low-priority speculative task at a time. The owner must
  // stop the worker before destroying any state referenced by the task.
  class DxvkPrewarmWorker {
  public:
    ~DxvkPrewarmWorker() { stop(); }

    bool request(std::function<void()> job) {
      std::lock_guard<dxvk::mutex> lock(m_mutex);
      if (m_stopped || m_busy)
        return false;
      try {
        if (!m_thread.joinable()) {
          m_thread = dxvk::thread([this] { run(); });
          m_thread.set_priority(ThreadPriority::Lowest);
        }
      } catch (const std::system_error&) {
        return false;
      }
      m_job = std::move(job);
      m_busy = true;
      m_cond.notify_one();
      return true;
    }

    bool stopping() {
      std::lock_guard<dxvk::mutex> lock(m_mutex);
      return m_stopped;
    }

    void stop() {
      if (this_thread::isInModuleDetachment()) {
        // Windows has already stopped the other threads on process exit.
        if (m_thread.joinable())
          m_thread.detach();
        return;
      }
      {
        std::lock_guard<dxvk::mutex> lock(m_mutex);
        m_stopped = true;
        m_job = {};
      }
      m_cond.notify_one();
      if (m_thread.joinable())
        m_thread.join();
    }

  private:
    dxvk::mutex m_mutex;
    dxvk::condition_variable m_cond;
    dxvk::thread m_thread;
    std::function<void()> m_job;
    bool m_busy = false;
    bool m_stopped = false;

    void run() {
      for (;;) {
        std::function<void()> job;
        {
          std::unique_lock<dxvk::mutex> lock(m_mutex);
          m_cond.wait(lock, [this] { return m_stopped || bool(m_job); });
          if (m_stopped)
            return;
          job = std::move(m_job);
          m_job = {};
        }
        try { job(); } catch (...) { /* speculative work only */ }
        {
          std::lock_guard<dxvk::mutex> lock(m_mutex);
          m_busy = false;
        }
      }
    }
  };
}
