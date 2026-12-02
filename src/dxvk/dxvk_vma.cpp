#include "dxvk_device.h"
#include "dxvk_memory.h"

#define VMA_STATIC_VULKAN_FUNCTIONS 0
#define VMA_DYNAMIC_VULKAN_FUNCTIONS 1
#define VMA_IMPLEMENTATION
#include <vma/vk_mem_alloc.h>

namespace dxvk {

  void DxvkMemoryAllocator::initVma() {
    auto adapter = m_device->adapter();
    auto vki = adapter->vki();

    VmaVulkanFunctions functions = { };
    functions.vkGetInstanceProcAddr = vki->getLoaderProc();
    functions.vkGetDeviceProcAddr = reinterpret_cast<PFN_vkGetDeviceProcAddr>(
      vki->sym("vkGetDeviceProcAddr"));

    if (!functions.vkGetInstanceProcAddr || !functions.vkGetDeviceProcAddr) {
      Logger::warn("DXVK VMA: Vulkan function pointers unavailable");
      return;
    }

    VmaDeviceMemoryCallbacks callbacks = { };
    callbacks.pfnAllocate = &onVmaAllocate;
    callbacks.pfnFree = &onVmaFree;
    callbacks.pUserData = this;

    VmaAllocatorCreateInfo info = { };
    info.physicalDevice = adapter->handle();
    info.device = m_device->vkd()->device();
    info.instance = vki->instance();
    info.vulkanApiVersion = VK_API_VERSION_1_3;
    info.preferredLargeHeapBlockSize = 64ull << 20;
    info.pVulkanFunctions = &functions;
    info.pDeviceMemoryCallbacks = &callbacks;

    VkResult result = vmaCreateAllocator(&info, &m_vma);
    if (result != VK_SUCCESS) {
      m_vma = nullptr;
      Logger::warn(str::format("DXVK VMA: allocator initialization failed (", result, ")"));
      return;
    }

    Logger::info("DXVK VMA: enabled for sampled D3D11 textures");
  }


  // VMA invokes callbacks synchronously during calls guarded by m_mutex,
  // or during allocator initialization and destruction.
  void VKAPI_PTR DxvkMemoryAllocator::onVmaAllocate(
    VmaAllocator_T*, uint32_t typeIndex, VkDeviceMemory, VkDeviceSize size, void* user) {
    auto* allocator = static_cast<DxvkMemoryAllocator*>(user);
    auto& type = allocator->m_memTypes[typeIndex];
    type.heap->stats.memoryAllocated += size;
    allocator->m_device->notifyMemoryAlloc(type.heapId, size);
  }


  void VKAPI_PTR DxvkMemoryAllocator::onVmaFree(
    VmaAllocator_T*, uint32_t typeIndex, VkDeviceMemory, VkDeviceSize size, void* user) {
    auto* allocator = static_cast<DxvkMemoryAllocator*>(user);
    auto& type = allocator->m_memTypes[typeIndex];
    type.heap->stats.memoryAllocated -= size;
    allocator->m_device->notifyMemoryAlloc(type.heapId, -size);
  }

}
