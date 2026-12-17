#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

static int has_extension(const VkExtensionProperties *extensions,
                         uint32_t count, const char *name)
{
    for (uint32_t i = 0; i < count; ++i) {
        if (strcmp(extensions[i].extensionName, name) == 0)
            return 1;
    }
    return 0;
}

static const char *device_type_name(VkPhysicalDeviceType type)
{
    switch (type) {
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return "integrated GPU";
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:   return "discrete GPU";
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:    return "virtual GPU";
    case VK_PHYSICAL_DEVICE_TYPE_CPU:            return "CPU";
    default:                                     return "other";
    }
}

int main(void)
{
    VkApplicationInfo app = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "SVTVK-AV01 Vulkan probe",
        .applicationVersion = VK_MAKE_VERSION(0, 1, 0),
        .pEngineName = "SVTVK",
        .engineVersion = VK_MAKE_VERSION(0, 1, 0),
        .apiVersion = VK_API_VERSION_1_0
    };
    VkInstanceCreateInfo create = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app
    };
    VkInstance instance = VK_NULL_HANDLE;
    VkResult result = vkCreateInstance(&create, NULL, &instance);
    if (result != VK_SUCCESS) {
        fprintf(stderr, "vkCreateInstance failed: %d\n", result);
        return 1;
    }

    uint32_t count = 0;
    result = vkEnumeratePhysicalDevices(instance, &count, NULL);
    if (result != VK_SUCCESS || count == 0) {
        fprintf(stderr, "No Vulkan physical devices found (result %d).\n", result);
        vkDestroyInstance(instance, NULL);
        return 1;
    }

    VkPhysicalDevice *devices = calloc(count, sizeof(*devices));
    if (!devices) {
        fprintf(stderr, "Out of memory.\n");
        vkDestroyInstance(instance, NULL);
        return 1;
    }

    result = vkEnumeratePhysicalDevices(instance, &count, devices);
    if (result != VK_SUCCESS) {
        fprintf(stderr, "vkEnumeratePhysicalDevices failed: %d\n", result);
        free(devices);
        vkDestroyInstance(instance, NULL);
        return 1;
    }

    printf("Vulkan devices: %u\n", count);
    for (uint32_t d = 0; d < count; ++d) {
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(devices[d], &props);
        printf("\n[%u] %s (%s)\n", d, props.deviceName,
               device_type_name(props.deviceType));
        printf("    Vendor: 0x%04x  Device: 0x%04x  API: %u.%u.%u\n",
               props.vendorID, props.deviceID,
               VK_VERSION_MAJOR(props.apiVersion),
               VK_VERSION_MINOR(props.apiVersion),
               VK_VERSION_PATCH(props.apiVersion));

        uint32_t ext_count = 0;
        vkEnumerateDeviceExtensionProperties(devices[d], NULL, &ext_count, NULL);
        VkExtensionProperties *extensions =
            ext_count ? calloc(ext_count, sizeof(*extensions)) : NULL;
        if (ext_count && extensions)
            vkEnumerateDeviceExtensionProperties(devices[d], NULL,
                                                 &ext_count, extensions);

        printf("    VK_KHR_video_queue: %s\n",
               extensions && has_extension(extensions, ext_count,
                                            "VK_KHR_video_queue") ? "yes" : "no");
        printf("    VK_KHR_video_encode_queue: %s\n",
               extensions && has_extension(extensions, ext_count,
                                            "VK_KHR_video_encode_queue") ? "yes" : "no");
        printf("    VK_KHR_video_encode_av1: %s\n",
               extensions && has_extension(extensions, ext_count,
                                            "VK_KHR_video_encode_av1") ? "yes" : "no");
        free(extensions);

        uint32_t queue_count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(devices[d], &queue_count, NULL);
        VkQueueFamilyProperties *queues =
            queue_count ? calloc(queue_count, sizeof(*queues)) : NULL;
        if (queue_count && queues) {
            vkGetPhysicalDeviceQueueFamilyProperties(devices[d], &queue_count, queues);
            for (uint32_t q = 0; q < queue_count; ++q) {
                VkQueueFlags flags = queues[q].queueFlags;
                printf("    Queue %u: %s%s%s%s (count %u)\n", q,
                       (flags & VK_QUEUE_GRAPHICS_BIT) ? "graphics " : "",
                       (flags & VK_QUEUE_COMPUTE_BIT) ? "compute " : "",
                       (flags & VK_QUEUE_TRANSFER_BIT) ? "transfer " : "",
                       (flags & VK_QUEUE_VIDEO_ENCODE_BIT_KHR) ? "video-encode " : "",
                       queues[q].queueCount);
            }
        }
        free(queues);
    }

    free(devices);
    vkDestroyInstance(instance, NULL);
    return 0;
}
