#include "dxvk_device.h"
#include "dxvk_memory.h"

#define VMA_STATIC_VULKAN_FUNCTIONS 0
#define VMA_DYNAMIC_VULKAN_FUNCTIONS 1
#define VMA_IMPLEMENTATION
#include <vma/vk_mem_alloc.h>

namespace dxvk {

  static VmaAllocationCreateInfo vmaAllocationInfo(
    VkMemoryPropertyFlags flags, DxvkMemoryFlags hints) {
    VmaAllocationCreateInfo info = { };
    info.requiredFlags = flags;

    if (flags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)
      info.flags |= VMA_ALLOCATION_CREATE_MAPPED_BIT;

    if (hints.test(DxvkMemoryFlag::GpuWritable))
      info.priority = 1.0f;
    else if (hints.test(DxvkMemoryFlag::GpuReadable))
      info.priority = 0.5f;

    return info;
  }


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

    const auto& features = m_device->features();

    if (features.vk12.bufferDeviceAddress)
      info.flags |= VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT;

    if (features.extMemoryPriority.memoryPriority)
      info.flags |= VMA_ALLOCATOR_CREATE_EXT_MEMORY_PRIORITY_BIT;

    if (features.extMemoryBudget)
      info.flags |= VMA_ALLOCATOR_CREATE_EXT_MEMORY_BUDGET_BIT;

    VkResult result = vmaCreateAllocator(&info, &m_vma);
    if (result != VK_SUCCESS) {
      m_vma = nullptr;
      Logger::warn(str::format("DXVK VMA: allocator initialization failed (", result, ")"));
      return;
    }

    Logger::info("DXVK VMA: enabled for DXVK-owned Vulkan memory");
  }


  DxvkMemory DxvkMemoryAllocator::bindVmaResource(
    VkBuffer buffer, VkImage image, VkMemoryPropertyFlags flags, DxvkMemoryFlags hints) {
    if (!m_vma)
      return DxvkMemory();

    std::lock_guard<dxvk::mutex> lock(m_mutex);
    auto createInfo = vmaAllocationInfo(flags, hints);
    VmaAllocation allocation = nullptr;
    VmaAllocationInfo info = { };

    VkResult status = buffer
      ? vmaAllocateMemoryForBuffer(m_vma, buffer, &createInfo, &allocation, &info)
      : vmaAllocateMemoryForImage(m_vma, image, &createInfo, &allocation, &info);

    if (status == VK_SUCCESS) {
      status = buffer
        ? vmaBindBufferMemory(m_vma, allocation, buffer)
        : vmaBindImageMemory(m_vma, allocation, image);

      if (status != VK_SUCCESS)
        vmaFreeMemory(m_vma, allocation);
    }

    return finishVmaAllocation(status, allocation, info);
  }


  DxvkMemory DxvkMemoryAllocator::createVmaSharedImage(
    const VkImageCreateInfo& createInfo, const DxvkSharedHandleInfo& sharing,
    VkMemoryPropertyFlags flags, DxvkMemoryFlags hints, VkImage& image) {
    if (!m_vma)
      return DxvkMemory();

    VkExportMemoryAllocateInfo exportInfo = { VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO };
    exportInfo.handleTypes = sharing.type;

    VkImportMemoryWin32HandleInfoKHR importInfo = { VK_STRUCTURE_TYPE_IMPORT_MEMORY_WIN32_HANDLE_INFO_KHR };
    importInfo.handleType = sharing.type;
    importInfo.handle = sharing.handle;

    void* allocationNext = sharing.mode == DxvkSharedHandleMode::Export
      ? static_cast<void*>(&exportInfo)
      : static_cast<void*>(&importInfo);

    std::lock_guard<dxvk::mutex> lock(m_mutex);
    auto allocInfo = vmaAllocationInfo(flags, hints);
    VmaAllocation allocation = nullptr;
    VmaAllocationInfo info = { };

    VkResult status = vmaCreateDedicatedImage(m_vma, &createInfo, &allocInfo,
      allocationNext, &image, &allocation, &info);
    return finishVmaAllocation(status, allocation, info);
  }


  DxvkMemory DxvkMemoryAllocator::allocSparse(
    const DxvkMemoryRequirements& req, const DxvkMemoryProperties& properties,
    DxvkMemoryFlags hints) {
    if (m_vma) {
      std::lock_guard<dxvk::mutex> lock(m_mutex);
      auto createInfo = vmaAllocationInfo(properties.flags, hints);
      VmaAllocation allocation = nullptr;
      VmaAllocationInfo info = { };

      VkResult status = vmaAllocateMemory(m_vma, &req.core.memoryRequirements,
        &createInfo, &allocation, &info);
      DxvkMemory memory = finishVmaAllocation(status, allocation, info);

      if (memory)
        return memory;
    }

    return alloc(req, properties, hints);
  }


  DxvkMemory DxvkMemoryAllocator::finishVmaAllocation(
    VkResult status, VmaAllocation allocation, const VmaAllocationInfo& info) {
    if (status != VK_SUCCESS) {
      if (++m_vmaFallbacks == 1)
        Logger::warn(str::format("DXVK VMA: allocation or bind failed (",
          status, "), falling back to the DXVK allocator"));

      return DxvkMemory();
    }

    auto* type = &m_memTypes[info.memoryType];
    DxvkMemory memory(this, nullptr, type, VK_NULL_HANDLE,
      info.deviceMemory, info.offset, info.size, info.pMappedData);
    memory.m_vmaAllocation = allocation;
    type->heap->stats.memoryUsed += info.size;
    m_device->notifyMemoryUse(type->heapId, info.size);
    m_vmaAllocations += 1;
    return memory;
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
