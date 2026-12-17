#include <vulkan/vulkan.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define ITEM_COUNT 4096u
#define VK_TRY(call) do { VkResult r_ = (call); if (r_ != VK_SUCCESS) { \
    fprintf(stderr, #call " failed: %d\\n", (int)r_); return 1; } } while (0)

static uint32_t find_memory_type(VkPhysicalDevice physical, uint32_t bits,
                                 VkMemoryPropertyFlags wanted)
{
    VkPhysicalDeviceMemoryProperties mem;
    vkGetPhysicalDeviceMemoryProperties(physical, &mem);
    for (uint32_t i = 0; i < mem.memoryTypeCount; ++i)
        if ((bits & (1u << i)) &&
            (mem.memoryTypes[i].propertyFlags & wanted) == wanted)
            return i;
    return UINT32_MAX;
}

static unsigned char *read_spirv(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return NULL; }
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long n = ftell(f);
    if (n <= 0 || (n & 3) != 0 || fseek(f, 0, SEEK_SET) != 0) {
        fprintf(stderr, "Invalid SPIR-V file: %s\\n", path);
        fclose(f);
        return NULL;
    }
    unsigned char *data = malloc((size_t)n);
    if (!data || fread(data, 1, (size_t)n, f) != (size_t)n) {
        fprintf(stderr, "Could not read SPIR-V file.\\n");
        free(data);
        fclose(f);
        return NULL;
    }
    fclose(f);
    *size = (size_t)n;
    return data;
}

int main(int argc, char **argv)
{
    const char *shader_path = argc > 1 ? argv[1] : "build/vector.comp.spv";
    size_t code_size = 0;
    unsigned char *code = read_spirv(shader_path, &code_size);
    if (!code) return 1;

    VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "SVTVK compute test", .apiVersion = VK_API_VERSION_1_0 };
    VkInstanceCreateInfo ici = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app };
    VkInstance instance;
    VK_TRY(vkCreateInstance(&ici, NULL, &instance));

    uint32_t physical_count = 0;
    VK_TRY(vkEnumeratePhysicalDevices(instance, &physical_count, NULL));
    if (!physical_count) { fprintf(stderr, "No Vulkan GPU found.\\n"); return 1; }
    VkPhysicalDevice *physicals = calloc(physical_count, sizeof(*physicals));
    if (!physicals) return 1;
    VK_TRY(vkEnumeratePhysicalDevices(instance, &physical_count, physicals));

    VkPhysicalDevice physical = VK_NULL_HANDLE;
    uint32_t family = UINT32_MAX;
    for (uint32_t p = 0; p < physical_count && family == UINT32_MAX; ++p) {
        uint32_t n = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(physicals[p], &n, NULL);
        VkQueueFamilyProperties *q = calloc(n, sizeof(*q));
        if (!q) continue;
        vkGetPhysicalDeviceQueueFamilyProperties(physicals[p], &n, q);
        for (uint32_t i = 0; i < n; ++i) {
            if ((q[i].queueFlags & VK_QUEUE_COMPUTE_BIT) && q[i].queueCount) {
                physical = physicals[p];
                family = i;
                break;
            }
        }
        free(q);
    }
    free(physicals);
    if (family == UINT32_MAX) {
        fprintf(stderr, "No Vulkan compute queue found.\\n");
        return 1;
    }

    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(physical, &props);
    printf("Using Vulkan compute device: %s\\n", props.deviceName);

    float priority = 1.0f;
    VkDeviceQueueCreateInfo qci = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = family, .queueCount = 1, .pQueuePriorities = &priority };
    VkDeviceCreateInfo dci = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .queueCreateInfoCount = 1, .pQueueCreateInfos = &qci };
    VkDevice device;
    VK_TRY(vkCreateDevice(physical, &dci, NULL, &device));
    VkQueue queue;
    vkGetDeviceQueue(device, family, 0, &queue);

    VkBufferCreateInfo bci = { .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = ITEM_COUNT * sizeof(uint32_t), .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE };
    VkBuffer buffer;
    VK_TRY(vkCreateBuffer(device, &bci, NULL, &buffer));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(device, buffer, &req);
    uint32_t mt = find_memory_type(physical, req.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    if (mt == UINT32_MAX) {
        fprintf(stderr, "No host-visible coherent Vulkan memory type.\\n");
        return 1;
    }
    VkMemoryAllocateInfo mai = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = req.size, .memoryTypeIndex = mt };
    VkDeviceMemory memory;
    VK_TRY(vkAllocateMemory(device, &mai, NULL, &memory));
    VK_TRY(vkBindBufferMemory(device, buffer, memory, 0));

    void *mapped = NULL;
    VK_TRY(vkMapMemory(device, memory, 0, VK_WHOLE_SIZE, 0, &mapped));
    uint32_t *values = mapped;
    for (uint32_t i = 0; i < ITEM_COUNT; ++i) values[i] = i;
    vkUnmapMemory(device, memory);

    VkDescriptorSetLayoutBinding binding = { .binding = 0,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT };
    VkDescriptorSetLayoutCreateInfo dlci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 1, .pBindings = &binding };
    VkDescriptorSetLayout dsl;
    VK_TRY(vkCreateDescriptorSetLayout(device, &dlci, NULL, &dsl));

    VkDescriptorPoolSize pool_size = {
        .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 1 };
    VkDescriptorPoolCreateInfo dpci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &pool_size };
    VkDescriptorPool pool;
    VK_TRY(vkCreateDescriptorPool(device, &dpci, NULL, &pool));
    VkDescriptorSetAllocateInfo dsai = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = pool, .descriptorSetCount = 1, .pSetLayouts = &dsl };
    VkDescriptorSet set;
    VK_TRY(vkAllocateDescriptorSets(device, &dsai, &set));

    VkDescriptorBufferInfo dbi = { .buffer = buffer, .offset = 0,
        .range = ITEM_COUNT * sizeof(uint32_t) };
    VkWriteDescriptorSet write = { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = set, .dstBinding = 0, .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &dbi };
    vkUpdateDescriptorSets(device, 1, &write, 0, NULL);

    VkShaderModuleCreateInfo smci = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = code_size, .pCode = (const uint32_t *)code };
    VkShaderModule module;
    VK_TRY(vkCreateShaderModule(device, &smci, NULL, &module));
    free(code);

    VkPipelineLayoutCreateInfo plci = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1, .pSetLayouts = &dsl };
    VkPipelineLayout layout;
    VK_TRY(vkCreatePipelineLayout(device, &plci, NULL, &layout));
    VkPipelineShaderStageCreateInfo stage = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
        .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = module, .pName = "main" };
    VkComputePipelineCreateInfo cpci = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = stage, .layout = layout };
    VkPipeline pipeline;
    VK_TRY(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &cpci, NULL, &pipeline));

    VkCommandPoolCreateInfo cpoci = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .queueFamilyIndex = family };
    VkCommandPool command_pool;
    VK_TRY(vkCreateCommandPool(device, &cpoci, NULL, &command_pool));
    VkCommandBufferAllocateInfo cbai = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = command_pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1 };
    VkCommandBuffer command;
    VK_TRY(vkAllocateCommandBuffers(device, &cbai, &command));
    VkCommandBufferBeginInfo begin = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
    VK_TRY(vkBeginCommandBuffer(command, &begin));
    vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
    vkCmdBindDescriptorSets(command, VK_PIPELINE_BIND_POINT_COMPUTE, layout,
                            0, 1, &set, 0, NULL);
    vkCmdDispatch(command, ITEM_COUNT / 64u, 1, 1);
    VK_TRY(vkEndCommandBuffer(command));

    VkSubmitInfo submit = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1, .pCommandBuffers = &command };
    VK_TRY(vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE));
    VK_TRY(vkQueueWaitIdle(queue));

    VK_TRY(vkMapMemory(device, memory, 0, VK_WHOLE_SIZE, 0, &mapped));
    values = mapped;
    uint32_t errors = 0;
    for (uint32_t i = 0; i < ITEM_COUNT; ++i) {
        uint32_t expected = i * 3u + 7u;
        if (values[i] != expected && errors++ < 8)
            fprintf(stderr, "Mismatch at %u: got %u, expected %u\\n",
                    i, values[i], expected);
    }
    vkUnmapMemory(device, memory);

    if (errors)
        printf("GPU compute test FAILED: %u mismatches\\n", errors);
    else
        printf("GPU compute test PASSED: %u values verified.\\n", ITEM_COUNT);

    vkDestroyCommandPool(device, command_pool, NULL);
    vkDestroyPipeline(device, pipeline, NULL);
    vkDestroyPipelineLayout(device, layout, NULL);
    vkDestroyShaderModule(device, module, NULL);
    vkDestroyDescriptorPool(device, pool, NULL);
    vkDestroyDescriptorSetLayout(device, dsl, NULL);
    vkDestroyBuffer(device, buffer, NULL);
    vkFreeMemory(device, memory, NULL);
    vkDestroyDevice(device, NULL);
    vkDestroyInstance(instance, NULL);
    return errors ? 1 : 0;
}
