#include "dxvk_device.h"
#include "dxvk_memory.h"

#define VMA_IMPLEMENTATION
#include "dxvk_vma.h"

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
    // Allocation, binding and release already hold m_mutex for heap accounting.
    // Creation and destruction run outside the allocator's shared lifetime.
    info.flags = VMA_ALLOCATOR_CREATE_EXTERNALLY_SYNCHRONIZED_BIT;
    info.physicalDevice = adapter->handle();
    info.device = m_device->vkd()->device();
    info.instance = vki->instance();
    info.vulkanApiVersion = VK_API_VERSION_1_3;
    const int32_t configuredBlockSize = m_device->config().vmaBlockSizeMiB;
    const uint32_t blockSizeMiB = configuredBlockSize > 0
      ? uint32_t(std::clamp(configuredBlockSize, 8, 256))
      : m_device->isMobileAdreno() ? 32u : 64u;
    info.preferredLargeHeapBlockSize = VkDeviceSize(blockSizeMiB) << 20;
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

    Logger::info("DXVK VMA: enabled for DXVK-owned Vulkan memory (DXVK mutex)");
    Logger::info(str::format("DXVK VMA: preferred block size=", blockSizeMiB,
      " MiB, upload pool=", m_device->config().vmaUploadPool ? "on" : "off"));
  }


  bool DxvkMemoryAllocator::hasUploadMemoryPressure() {
    if (!m_vma || !m_device->features().extMemoryBudget)
      return false;

    std::lock_guard<dxvk::mutex> lock(m_mutex);
    return checkUploadMemoryPressure();
  }


  bool DxvkMemoryAllocator::checkUploadMemoryPressure() {
    if (!m_device->features().extMemoryBudget)
      return false;

    const auto now = std::chrono::steady_clock::now();
    if (now < m_nextUploadBudgetCheck)
      return m_uploadMemoryPressure;

    m_nextUploadBudgetCheck = now + std::chrono::milliseconds(250);
    m_uploadMemoryPressure = false;
    VkPhysicalDeviceMemoryBudgetPropertiesEXT budget = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT };
    VkPhysicalDeviceMemoryProperties2 properties = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2, &budget };
    auto adapter = m_device->adapter();
    adapter->vki()->vkGetPhysicalDeviceMemoryProperties2(adapter->handle(), &properties);

    for (uint32_t i = 0; i < m_memProps.memoryTypeCount; i++) {
      const auto flags = m_memProps.memoryTypes[i].propertyFlags;
      if ((flags & (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT))
                != (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT))
        continue;

      const uint32_t heap = m_memProps.memoryTypes[i].heapIndex;
      const VkDeviceSize heapBudget = budget.heapBudget[heap];
      const VkDeviceSize headroom = std::min<VkDeviceSize>(heapBudget / 8, 64ull << 20);
      m_uploadMemoryPressure |= heapBudget && budget.heapUsage[heap] >= heapBudget - headroom;
    }

    if (m_uploadMemoryPressure) {
      for (auto& pool : m_vmaUploadPools) {
        if (!pool)
          continue;

        VmaStatistics stats = { };
        vmaGetPoolStatistics(m_vma, pool, &stats);
        if (!stats.allocationCount) {
          vmaDestroyPool(m_vma, pool);
          pool = nullptr;
        }
      }
    }

    return m_uploadMemoryPressure;
  }


  DxvkMemory DxvkMemoryAllocator::bindVmaUploadBuffer(
          VkBuffer                 buffer,
    const VmaAllocationCreateInfo& createInfo) {
    constexpr VkDeviceSize MaxUploadSize = 4ull << 20;
    constexpr VkDeviceSize UploadBlockSize = 8ull << 20;

    VkMemoryDedicatedRequirements dedicated = { VK_STRUCTURE_TYPE_MEMORY_DEDICATED_REQUIREMENTS };
    VkMemoryRequirements2 requirements = { VK_STRUCTURE_TYPE_MEMORY_REQUIREMENTS_2, &dedicated };
    VkBufferMemoryRequirementsInfo2 query = { VK_STRUCTURE_TYPE_BUFFER_MEMORY_REQUIREMENTS_INFO_2 };
    query.buffer = buffer;
    const auto& vkd = m_device->vkd();
    vkd->vkGetBufferMemoryRequirements2(vkd->device(), &query, &requirements);

    const auto& req = requirements.memoryRequirements;
    if (dedicated.requiresDedicatedAllocation || dedicated.prefersDedicatedAllocation
     || req.size > MaxUploadSize || req.alignment > UploadBlockSize
     || checkUploadMemoryPressure())
      return DxvkMemory();

    uint32_t memoryType = 0;
    if (vmaFindMemoryTypeIndex(m_vma, req.memoryTypeBits, &createInfo, &memoryType) != VK_SUCCESS)
      return DxvkMemory();

    auto& pool = m_vmaUploadPools[memoryType];
    if (!pool) {
      VmaPoolCreateInfo poolInfo = { };
      poolInfo.memoryTypeIndex = memoryType;
      poolInfo.flags = VMA_POOL_CREATE_IGNORE_BUFFER_IMAGE_GRANULARITY_BIT;
      poolInfo.blockSize = UploadBlockSize;
      poolInfo.maxBlockCount = 2;
      poolInfo.priority = createInfo.priority;

      if (vmaCreatePool(m_vma, &poolInfo, &pool) != VK_SUCCESS)
        return DxvkMemory();
    }

    auto poolAllocation = createInfo;
    poolAllocation.pool = pool;
    VmaAllocation allocation = nullptr;
    VmaAllocationInfo info = { };
    VkResult status = vmaAllocateMemory(m_vma, &req, &poolAllocation, &allocation, &info);

    if (status != VK_SUCCESS)
      return DxvkMemory();

    status = vmaBindBufferMemory(m_vma, allocation, buffer);
    if (status != VK_SUCCESS) {
      vmaFreeMemory(m_vma, allocation);
      return DxvkMemory();
    }

#if defined(__arm64ec__) || defined(_M_ARM64EC)
    static const bool prewarmEnabled = env::getEnvVar("DXVK_OPT7_ASYNC_VMA") != "0";
    if (prewarmEnabled && !m_vmaPrewarmRequested && m_device->features().extMemoryBudget) {
      m_vmaPrewarmRequested = m_vmaPrewarmWorker.request([this, memoryType, alignment = req.alignment] {
        prewarmVmaUploadPool(memoryType, alignment);
      });
    }
#endif
    return finishVmaAllocation(status, allocation, info);
  }


  void DxvkMemoryAllocator::prewarmVmaUploadPool(uint32_t memoryType, VkDeviceSize alignment) {
    // VMA was created with EXTERNALLY_SYNCHRONIZED; never bypass m_mutex.
    std::lock_guard<dxvk::mutex> lock(m_mutex);
    if (!m_vma || checkUploadMemoryPressure())
      return;
    auto pool = m_vmaUploadPools[memoryType];
    if (!pool)
      return;
    VmaStatistics stats = { };
    vmaGetPoolStatistics(m_vma, pool, &stats);
    constexpr VkDeviceSize blockSize = 8ull << 20;
    if (stats.blockCount != 1 || !stats.allocationCount)
      return;
    VmaBudget budgets[VK_MAX_MEMORY_HEAPS] = { };
    vmaGetHeapBudgets(m_vma, budgets);
    const auto& budget = budgets[m_memTypes[memoryType].heapId];
    if (budget.budget <= budget.usage || budget.budget - budget.usage < (64ull << 20))
      return;
    // Reserve at most one extra block in the existing upload pool. VMA may
    // keep the empty block for reuse or release it according to its policy.
    VkMemoryRequirements req = { blockSize, alignment, 1u << memoryType };
    VmaAllocationCreateInfo info = { };
    info.pool = pool;
    info.flags = VMA_ALLOCATION_CREATE_WITHIN_BUDGET_BIT;
    VmaAllocation allocation = nullptr;
    if (vmaAllocateMemory(m_vma, &req, &info, &allocation, nullptr) == VK_SUCCESS) {
      vmaFreeMemory(m_vma, allocation);
      Logger::debug("DXVK Opt7: VMA upload pool prewarm completed");
    }
  }


  DxvkMemory DxvkMemoryAllocator::bindVmaResource(
    VkBuffer buffer, VkImage image, VkMemoryPropertyFlags flags, DxvkMemoryFlags hints) {
    if (!m_vma)
      return DxvkMemory();

    std::lock_guard<dxvk::mutex> lock(m_mutex);
    auto createInfo = vmaAllocationInfo(flags, hints);

    if (buffer && (flags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)
     && hints.test(DxvkMemoryFlag::Transient) && m_device->config().vmaUploadPool) {
      auto memory = bindVmaUploadBuffer(buffer, createInfo);
      if (memory)
        return memory;
    }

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
