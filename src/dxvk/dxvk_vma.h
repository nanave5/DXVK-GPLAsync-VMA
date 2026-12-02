#pragma once

#define VMA_STATIC_VULKAN_FUNCTIONS 0
#define VMA_DYNAMIC_VULKAN_FUNCTIONS 1

// DXVK Native exposes Win32 Vulkan types through compatibility headers,
// but only Windows builds have the Win32 handle APIs used inside VMA.
#ifndef _WIN32
#define VMA_EXTERNAL_MEMORY_WIN32 0
#endif

#include <vma/vk_mem_alloc.h>
