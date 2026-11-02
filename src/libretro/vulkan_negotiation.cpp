// SPDX-License-Identifier: BSD-3-Clause
#include "gpu.h"
#include "libretro_vulkan.h"
#include <vector>
#include <cstring>
#include <exception>
#include <algorithm>
namespace sm2::libretro {
namespace {
retro_log_printf_t logger = nullptr;
VkDevice negotiated_device = VK_NULL_HANDLE;
float negotiated_anisotropy = 1.0F;
uint32_t negotiated_api_version = VK_API_VERSION_1_0;
struct ExtensionFeatures {
    VkPhysicalDeviceDynamicRenderingFeaturesKHR                 dynamic_rendering{};
    VkPhysicalDeviceSynchronization2FeaturesKHR                 synchronization2{};
    VkPhysicalDeviceShaderDemoteToHelperInvocationFeaturesEXT   demote{};
    VkPhysicalDeviceExtendedDynamicStateFeaturesEXT             dynamic_state{};

    /// Chain the four, ahead of `next`, and return the head.
    void* chain(void* next)
    {
        dynamic_rendering.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES_KHR;
        synchronization2.sType  = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SYNCHRONIZATION_2_FEATURES_KHR;
        demote.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_DEMOTE_TO_HELPER_INVOCATION_FEATURES_EXT;
        dynamic_state.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_FEATURES_EXT;
        dynamic_state.pNext     = next;
        demote.pNext            = &dynamic_state;
        synchronization2.pNext  = &demote;
        dynamic_rendering.pNext = &synchronization2;
        return &dynamic_rendering;
    }

    [[nodiscard]] bool all() const
    {
        return dynamic_rendering.dynamicRendering == VK_TRUE
            && synchronization2.synchronization2 == VK_TRUE
            && demote.shaderDemoteToHelperInvocation == VK_TRUE
            && dynamic_state.extendedDynamicState == VK_TRUE;
    }
};

const VkApplicationInfo* application_info()
{
    static const VkApplicationInfo info{VK_STRUCTURE_TYPE_APPLICATION_INFO, nullptr,
        "SM2-Emu Libretro", 1, nullptr, 0, VK_API_VERSION_1_3};
    return &info;
}
bool create_device(retro_vulkan_context* context, VkInstance instance,
                   VkPhysicalDevice gpu, VkSurfaceKHR surface,
                   PFN_vkGetInstanceProcAddr proc,
                   retro_vulkan_create_device_wrapper_t create, void* opaque)
{
    try {
#define INSTANCE(name) const auto name = reinterpret_cast<PFN_##name>(proc(instance, #name)); if (!name) return false
        INSTANCE(vkEnumeratePhysicalDevices);
        INSTANCE(vkGetPhysicalDeviceProperties);
        auto vkGetPhysicalDeviceFeatures2 = reinterpret_cast<PFN_vkGetPhysicalDeviceFeatures2>(proc(instance, "vkGetPhysicalDeviceFeatures2"));
        if (!vkGetPhysicalDeviceFeatures2)
            vkGetPhysicalDeviceFeatures2 = reinterpret_cast<PFN_vkGetPhysicalDeviceFeatures2>(proc(instance, "vkGetPhysicalDeviceFeatures2KHR"));
        if (!vkGetPhysicalDeviceFeatures2) return false;
        INSTANCE(vkGetPhysicalDeviceQueueFamilyProperties);
        INSTANCE(vkEnumerateDeviceExtensionProperties);
        INSTANCE(vkGetDeviceProcAddr);
#undef INSTANCE
        const auto present = reinterpret_cast<PFN_vkGetPhysicalDeviceSurfaceSupportKHR>(
            proc(instance, "vkGetPhysicalDeviceSurfaceSupportKHR"));
        if (surface && !present) return false;
        std::vector<VkPhysicalDevice> candidates;
        if (gpu) candidates.push_back(gpu);
        else {
            uint32_t count = 0;
            if (vkEnumeratePhysicalDevices(instance, &count, nullptr) != VK_SUCCESS) return false;
            candidates.resize(count);
            if (vkEnumeratePhysicalDevices(instance, &count, candidates.data()) != VK_SUCCESS) return false;
        }
        for (auto candidate : candidates) {
            VkPhysicalDeviceProperties properties{};
            vkGetPhysicalDeviceProperties(candidate, &properties);
            const uint32_t api = std::min(properties.apiVersion, uint32_t(VK_API_VERSION_1_3));
            const bool core13 = api >= VK_API_VERSION_1_3;
            uint32_t extension_count = 0;
            if (vkEnumerateDeviceExtensionProperties(candidate, nullptr, &extension_count, nullptr) != VK_SUCCESS) continue;
            std::vector<VkExtensionProperties> props(extension_count);
            if (vkEnumerateDeviceExtensionProperties(candidate, nullptr, &extension_count, props.data()) != VK_SUCCESS) continue;
            const auto has_extension = [&](const char* name) {
                return std::any_of(props.begin(), props.end(), [&](const auto& p) { return std::strcmp(p.extensionName, name) == 0; });
            };
            std::vector<const char*> extensions;
            if (!core13) {
                bool all_extensions = true;
                for (const char* name : {VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME, VK_KHR_SYNCHRONIZATION_2_EXTENSION_NAME,
                         VK_EXT_SHADER_DEMOTE_TO_HELPER_INVOCATION_EXTENSION_NAME, VK_EXT_EXTENDED_DYNAMIC_STATE_EXTENSION_NAME}) {
                    if (!has_extension(name)) { all_extensions = false; break; }
                    extensions.push_back(name);
                }
                if (!all_extensions) continue;
                // Same optional dependency handling as upstream (Turnip may omit multiview).
                if (api < VK_API_VERSION_1_2)
                    for (const char* name : {VK_KHR_DEPTH_STENCIL_RESOLVE_EXTENSION_NAME, VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME})
                        if (has_extension(name)) extensions.push_back(name);
                if (api < VK_API_VERSION_1_1)
                    for (const char* name : {VK_KHR_MULTIVIEW_EXTENSION_NAME, VK_KHR_MAINTENANCE_2_EXTENSION_NAME})
                        if (has_extension(name)) extensions.push_back(name);
            }
            ExtensionFeatures extension_features;
            VkPhysicalDeviceVulkan13Features available{};
            available.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
            VkPhysicalDeviceFeatures2 features{};
            features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
            features.pNext = core13 ? static_cast<void*>(&available) : extension_features.chain(nullptr);
            vkGetPhysicalDeviceFeatures2(candidate, &features);
            if (core13 ? (!available.dynamicRendering || !available.synchronization2 ||
                !available.shaderDemoteToHelperInvocation) : !extension_features.all()) continue;
            uint32_t count = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(candidate, &count, nullptr);
            std::vector<VkQueueFamilyProperties> queues(count);
            vkGetPhysicalDeviceQueueFamilyProperties(candidate, &count, queues.data());
            uint32_t graphics = UINT32_MAX, presentation = UINT32_MAX;
            for (uint32_t i = 0; i < count; ++i) {
                if (!queues[i].queueCount) continue;
                VkBool32 supported = VK_TRUE;
                if (surface && present(candidate, i, surface, &supported) != VK_SUCCESS) continue;
                if (supported && presentation == UINT32_MAX) presentation = i;
                if ((queues[i].queueFlags & (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT)) ==
                    (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT)) {
                    if (graphics == UINT32_MAX) graphics = i;
                    if (supported) { graphics = presentation = i; break; }
                }
            }
            if (graphics == UINT32_MAX || presentation == UINT32_MAX) continue;
            if (!surface) presentation = graphics;
            const float priority = 1.f;
            std::vector<VkDeviceQueueCreateInfo> queue_infos;
            for (auto index : {graphics, presentation}) {
                if (!queue_infos.empty() && index == graphics) continue;
                VkDeviceQueueCreateInfo info{};
                info.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
                info.queueFamilyIndex = index; info.queueCount = 1; info.pQueuePriorities = &priority;
                queue_infos.push_back(info);
            }
            VkPhysicalDeviceVulkan13Features enabled{};
            enabled.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
            enabled.dynamicRendering = VK_TRUE;
            enabled.synchronization2 = VK_TRUE;
            enabled.shaderDemoteToHelperInvocation = VK_TRUE;
            if (has_extension("VK_KHR_portability_subset")) extensions.push_back("VK_KHR_portability_subset");
            VkDeviceCreateInfo info{};
            info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
            extension_features.dynamic_rendering.dynamicRendering = VK_TRUE;
            extension_features.synchronization2.synchronization2 = VK_TRUE;
            extension_features.demote.shaderDemoteToHelperInvocation = VK_TRUE;
            extension_features.dynamic_state.extendedDynamicState = VK_TRUE;
            info.pNext = core13 ? static_cast<void*>(&enabled) : extension_features.chain(nullptr);
            VkPhysicalDeviceFeatures optional{};
            optional.samplerAnisotropy = features.features.samplerAnisotropy;
            info.pEnabledFeatures = &optional;
            info.queueCreateInfoCount = static_cast<uint32_t>(queue_infos.size());
            info.pQueueCreateInfos = queue_infos.data();
            info.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
            info.ppEnabledExtensionNames = extensions.data();
            const VkDevice device = create(candidate, opaque, &info);
            if (!device) continue;
            const auto get_queue = reinterpret_cast<PFN_vkGetDeviceQueue>(vkGetDeviceProcAddr(device, "vkGetDeviceQueue"));
            // vkGetDeviceQueue is mandatory on every successfully created device.
            negotiated_device = device;
            negotiated_api_version = api;
            negotiated_anisotropy = optional.samplerAnisotropy
                ? properties.limits.maxSamplerAnisotropy : 1.0F;
            context->gpu = candidate; context->device = device;
            context->queue_family_index = graphics;
            context->presentation_queue_family_index = presentation;
            get_queue(device, graphics, 0, &context->queue);
            get_queue(device, presentation, 0, &context->presentation_queue);
            if (logger) logger(RETRO_LOG_INFO, "[SM2 GPU] Negotiated Vulkan %u.%u: %s\n", VK_VERSION_MAJOR(api), VK_VERSION_MINOR(api), properties.deviceName);
            return true;
        }
    } catch (const std::exception& e) {
        if (logger) logger(RETRO_LOG_ERROR, "[SM2 GPU] Device negotiation: %s\n", e.what());
    }
    if (logger) logger(RETRO_LOG_ERROR, "[SM2 GPU] Vulkan dynamic rendering, synchronization2 and shader demote (plus extended dynamic state below 1.3) are required.\n");
    return false;
}
}
bool validate_vulkan_device(VkDevice device) { return device && device == negotiated_device; }
uint32_t vulkan_device_api_version(VkDevice device)
{
    return validate_vulkan_device(device) ? negotiated_api_version : VK_API_VERSION_1_0;
}
float vulkan_device_anisotropy(VkDevice device)
{
    return validate_vulkan_device(device) ? negotiated_anisotropy : 1.0F;
}
bool request_vulkan(retro_environment_t env, retro_hw_context_reset_t reset,
                    retro_hw_context_reset_t destroy, retro_log_printf_t log)
{
    logger = log;
    negotiated_device = VK_NULL_HANDLE;
    retro_hw_render_context_negotiation_interface support{
        RETRO_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_VULKAN, 2};
    if (!env(RETRO_ENVIRONMENT_GET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_SUPPORT, &support)
        || support.interface_version < 2) return false;
    static retro_hw_render_callback hw{};
    hw = {}; hw.context_type = RETRO_HW_CONTEXT_VULKAN;
    hw.context_reset = reset; hw.context_destroy = destroy;
    hw.version_major = 1; hw.version_minor = 0; hw.cache_context = false;
    if (!env(RETRO_ENVIRONMENT_SET_HW_RENDER, &hw)) return false;
    static retro_hw_render_context_negotiation_interface_vulkan negotiation{};
    negotiation.interface_type = RETRO_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_VULKAN;
    negotiation.interface_version = 2;
    negotiation.get_application_info = application_info;
    // RetroArch 1.21 gates even the v2 callback on a non-null v1 callback.
    // We require negotiation v2 above; reject an unexpected legacy invocation.
    negotiation.create_device = [](retro_vulkan_context*, VkInstance, VkPhysicalDevice,
        VkSurfaceKHR, PFN_vkGetInstanceProcAddr, const char**, unsigned, const char**,
        unsigned, const VkPhysicalDeviceFeatures*) { return false; };
    // All owned resources are released by context_destroy. RetroArch can
    // destroy its VkDevice after dlclose(core), so do not retain a callback
    // into this library for a device whose lifetime belongs to the frontend.
    negotiation.destroy_device = nullptr;
    negotiation.create_device2 = create_device;
    return env(RETRO_ENVIRONMENT_SET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE, &negotiation);
}
}
