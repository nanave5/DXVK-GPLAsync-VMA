#include "../../src/spirv/spirv_compression.h"
#include "../../src/dxvk/dxvk_prewarm.h"
#include "../../src/dxvk/dxvk_shader_history.h"
#include "../../src/dxvk/dxvk_descriptor.h"
#include <atomic>
#include <cassert>
#include <thread>
#include <vector>
#include <random>
#include <iostream>

using namespace dxvk;
int main() {
  struct Key { unsigned id; bool eq(const Key& k) const { return id == k.id; } };
  DxvkShaderHistory<Key> history;
  uint32_t words[] = { 1, 2, 3, 4 };
  history.remember({1}, words, sizeof(words));
  words[0] = 99;
  assert(history.recent()[0]->words[0] == 1);
  history.remember({2}, words, sizeof(words));
  history.remember({1}, words, sizeof(words));
  assert(history.recent()[0]->key.id == 1);
  assert(history.recent()[0]->words[0] == 1);
  history.remember({3}, words, 3);
  assert(history.recent().size() == 2);
  std::vector<uint32_t> large(history.MaxShaderBytes / 4, 7);
  for (unsigned i = 4; i < 40; ++i)
    history.remember({i}, large.data(), large.size() * 4);
  auto records = history.recent(1000);
  assert(records.size() == history.MaxBytes / history.MaxShaderBytes);
  assert(records.front()->key.id == 39);
  assert(history.recent().size() == history.WarmCount);
  auto snapshot = records.back();
  for (unsigned i = 40; i < 70; ++i)
    history.remember({i}, large.data(), large.size() * 4);
  assert(snapshot->words[0] == 7);
  std::cout << "Opt7 Async4 owned shader history and bounds tests passed\n";
  std::mt19937 random(7);
  for (unsigned count : {0u, 1u, 2u, 31u, 32u, 33u, 1024u, 262144u}) {
    SpirvCodeBuffer input(count);
    for (unsigned i = 0; i < count; i++) {
      const unsigned bits = (i % 4 + 1) * 8;
      input.data()[i] = random() & (0xffffffffu >> (32 - bits));
    }
    auto check = [&](SpirvCodeStorage& storage) {
      auto copy = storage.read();
      assert(copy.dwords() == input.dwords());
      for (unsigned i = 0; i < count; i++) assert(copy.data()[i] == input.data()[i]);
    };
    SpirvCodeStorage immediate;
    immediate.initialize(SpirvCodeBuffer(input), false);
    check(immediate);
    assert(immediate.claimCompression() == 0);
    if (!count) continue;
    SpirvCodeStorage deferred;
    deferred.initialize(SpirvCodeBuffer(input), true);
    assert(deferred.claimCompression() == input.size());
    assert(deferred.claimCompression() == 0);
    check(deferred);
    std::atomic<bool> go{false};
    std::vector<std::thread> readers;
    for (unsigned i = 0; i < 4; ++i) readers.emplace_back([&] {
      while (!go.load()) std::this_thread::yield();
      for (unsigned n = 0; n < 50; ++n) check(deferred);
    });
    std::thread worker([&] { while (!go.load()) std::this_thread::yield(); deferred.compress(); });
    go.store(true);
    worker.join();
    for (auto& reader : readers) reader.join();
    check(deferred);
    assert(deferred.claimCompression() == 0);
  }
  // Exercise CFG cleanup on a header/body split, including a dead block.
  SpirvCodeBuffer header, body, expected;
  header.putHeader(0x00010300, 10);
  body.putIns(spv::OpFunction, 5);
  body.putWord(1); body.putWord(2); body.putWord(0); body.putWord(3);
  body.putIns(spv::OpLabel, 2); body.putWord(4);
  body.putIns(spv::OpBranch, 2); body.putWord(6);
  body.putIns(spv::OpLabel, 2); body.putWord(5);
  body.putIns(spv::OpReturn, 1);
  body.putIns(spv::OpLabel, 2); body.putWord(6);
  body.putIns(spv::OpReturn, 1);
  body.putIns(spv::OpFunctionEnd, 1);
  expected = header;
  SpirvModule::appendFunctionCode(expected, body);
  assert(expected.dwords() == header.dwords() + body.dwords() - 3);
  for (bool compress : {false, true}) {
    SpirvCodeStorage storage;
    storage.initializeDeferred(SpirvCodeBuffer(header), SpirvCodeBuffer(body), compress);
    assert(storage.claimCompression() == header.size() + body.size());
    auto verify = [&] {
      for (unsigned n = 0; n < 200; ++n) {
        auto actual = storage.read();
        assert(actual.dwords() == expected.dwords());
        assert(std::equal(actual.data(), actual.data() + actual.dwords(), expected.data()));
      }
    };
    std::thread worker([&] { storage.compress(); });
    std::thread reader(verify);
    verify(); worker.join(); reader.join();
  }
  // A speculative task must be bounded, and stop must join the active task.
  DxvkPrewarmWorker prewarm;
  std::atomic<bool> started{false}, release{false}, finished{false};
  assert(prewarm.request([&] {
    started = true;
    while (!release.load()) std::this_thread::yield();
    finished = true;
  }));
  while (!started.load()) std::this_thread::yield();
  assert(!prewarm.request([] {}));
  release = true;
  prewarm.stop();
  assert(finished.load());
  assert(!prewarm.request([] {}));
  DxvkPrewarmWorker neverStarted;
  neverStarted.stop();
  assert(!neverStarted.request([] {}));

  // Exercise the actual descriptor list used by the recording context.
  DxvkDescriptorSetList list;
  VkDescriptorSet handles[8];
  for (uint32_t i = 0; i < 8; i++)
    handles[i] = (VkDescriptorSet)(uintptr_t)(i + 1);
  assert(list.alloc() == VK_NULL_HANDLE);
  list.addSet(handles[0]); // already returned by the synchronous allocation
  list.addUnusedSets(handles + 1, 4);
  assert(list.alloc() == handles[1]);
  list.addUnusedSets(handles + 5, 3); // preserve the existing read cursor
  for (uint32_t i = 2; i < 8; i++)
    assert(list.alloc() == handles[i]);
  assert(list.alloc() == VK_NULL_HANDLE);
  list.reset();
  for (auto handle : handles)
    assert(list.alloc() == handle);
  assert(list.alloc() == VK_NULL_HANDLE);
  std::cout << "Opt7 Async3 descriptor list handoff and reuse tests passed\n";
  std::cout << "Opt7 deferred CFG finalization and prewarm tests passed\n";
  std::cout << "Opt7 SPIR-V storage round-trip and concurrent read tests passed\n";
}
