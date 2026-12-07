#include "Rendering/Vulkan/MVulkanDevice.h"

#include "Rendering/Vulkan/VulkanShaderTypes.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

static constexpr FLogCategory LogVulkanStartup{"Vulkan"};

// The layer that checks every Vulkan call, when it is installed
static constexpr const char* ValidationLayer = "VK_LAYER_KHRONOS_validation";

// The most samples along a slanted view that textures take, when the GPU allows as many
static constexpr float MostAnisotropy = 16.0f;

TResult<void> MVulkanDevice::CreateInstance(SDL_Window* Window, bool bValidation)
{
    TResult<TArray<const char*>> Extensions = GetInstanceExtensions(Window);
    if (Extensions.IsError())
    {
        return Extensions.GetError();
    }
    const TArray<const char*> Layers = GetValidationLayers(bValidation);
    const VkApplicationInfo ApplicationInfo{
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pEngineName = "moon",
        .apiVersion = VK_API_VERSION_1_3,
    };
    const VkInstanceCreateInfo InstanceInfo{
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &ApplicationInfo,
        .enabledLayerCount = static_cast<uint32>(Layers.Num()),
        .ppEnabledLayerNames = Layers.GetData(),
        .enabledExtensionCount = static_cast<uint32>(Extensions.GetValue().Num()),
        .ppEnabledExtensionNames = Extensions.GetValue().GetData(),
    };
    if (const VkResult Result = vkCreateInstance(&InstanceInfo, nullptr, &Instance); Result != VK_SUCCESS)
    {
        return MakeError("Cannot start Vulkan 1.3: Vulkan error {}.", static_cast<int32>(Result));
    }
    volkLoadInstanceOnly(Instance);

    if (bDebugUtils && !Layers.IsEmpty())
    {
        const VkDebugUtilsMessengerCreateInfoEXT MessengerInfo{
            .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
            .messageSeverity =
                VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
            .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT
                | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
            .pfnUserCallback = &MVulkanDevice::OnValidationMessage,
        };
        vkCreateDebugUtilsMessengerEXT(Instance, &MessengerInfo, nullptr, &Messenger);
    }
    return {};
}

TResult<TArray<const char*>> MVulkanDevice::GetInstanceExtensions(SDL_Window* Window)
{
    TArray<const char*> Extensions;
    if (Window != nullptr)
    {
        Uint32 Count = 0;
        const char* const* Needed = SDL_Vulkan_GetInstanceExtensions(&Count);
        if (Needed == nullptr)
        {
            return MakeError("Cannot show Vulkan in the window: {}.", SDL_GetError());
        }
        for (Uint32 Index = 0; Index < Count; ++Index)
        {
            Extensions.Add(Needed[Index]);
        }
    }
    const TArray<VkExtensionProperties> Available =
        GetList<VkExtensionProperties>(vkEnumerateInstanceExtensionProperties, nullptr);
    bDebugUtils = Available.ContainsByPredicate([](const VkExtensionProperties& Extension)
        { return FStringView(Extension.extensionName) == VK_EXT_DEBUG_UTILS_EXTENSION_NAME; });
    if (bDebugUtils)
    {
        Extensions.Add(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    }
    return Extensions;
}

TArray<const char*> MVulkanDevice::GetValidationLayers(bool bValidation)
{
    if (!bValidation)
    {
        return {};
    }
    const TArray<VkLayerProperties> Installed = GetList<VkLayerProperties>(vkEnumerateInstanceLayerProperties);
    if (!Installed.ContainsByPredicate([](const VkLayerProperties& Layer)
            { return FStringView(Layer.layerName) == ValidationLayer; }))
    {
        FLog::Info(LogVulkanStartup, "The Vulkan validation layer is not installed, so Vulkan calls are not checked.");
        return {};
    }
    return {ValidationLayer};
}

TResult<void> MVulkanDevice::PickPhysicalDevice()
{
    int32 BestScore = -1;
    for (const VkPhysicalDevice Candidate : GetList<VkPhysicalDevice>(vkEnumeratePhysicalDevices, Instance))
    {
        const int32 Family = HasFeatures(Candidate) ? FindQueueFamily(Candidate) : IndexNone;
        if (Family == IndexNone)
        {
            continue;
        }
        VkPhysicalDeviceProperties Properties{};
        vkGetPhysicalDeviceProperties(Candidate, &Properties);
        const int32 Score = Properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 2
            : Properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU             ? 1
                                                                                          : 0;
        if (Score > BestScore)
        {
            BestScore = Score;
            PhysicalDevice = Candidate;
            QueueFamily = static_cast<uint32>(Family);
            Name = Properties.deviceName;
            TimestampPeriod = Properties.limits.timestampPeriod;
            MaxImageSize = Properties.limits.maxImageDimension2D;
            MaxAnisotropy = Properties.limits.maxSamplerAnisotropy;
            bTimestamps = GetList<VkQueueFamilyProperties>(vkGetPhysicalDeviceQueueFamilyProperties, Candidate)[Family]
                              .timestampValidBits
                > 0;
        }
    }
    if (PhysicalDevice == VK_NULL_HANDLE)
    {
        return MakeError(
            "No GPU here can run Vulkan 1.3 with dynamic rendering, bindless textures, anisotropic filtering and BC "
            "texture compression{}. Update the graphics driver.",
            Surface != VK_NULL_HANDLE ? " and show in the window" : "");
    }
    return {};
}

bool MVulkanDevice::HasFeatures(VkPhysicalDevice Candidate)
{
    VkPhysicalDeviceProperties Properties{};
    vkGetPhysicalDeviceProperties(Candidate, &Properties);
    if (Properties.apiVersion < VK_API_VERSION_1_3)
    {
        return false;
    }
    VkPhysicalDeviceVulkan12Features Features12{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
    VkPhysicalDeviceVulkan13Features Features13{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .pNext = &Features12};
    VkPhysicalDeviceFeatures2 Features{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &Features13};
    vkGetPhysicalDeviceFeatures2(Candidate, &Features);
    const VkBool32 Needed[] = {
        Features13.dynamicRendering,
        Features13.synchronization2,
        Features12.runtimeDescriptorArray,
        Features12.descriptorBindingPartiallyBound,
        Features12.shaderSampledImageArrayNonUniformIndexing,
        Features12.descriptorBindingSampledImageUpdateAfterBind,
        Features12.descriptorBindingUpdateUnusedWhilePending,
        Features12.bufferDeviceAddress,
        Features12.drawIndirectCount,
        Features.features.shaderInt64,
        Features.features.multiDrawIndirect,
        Features.features.drawIndirectFirstInstance,
        Features.features.samplerAnisotropy,
        Features.features.fillModeNonSolid,
        Features.features.textureCompressionBC,
    };
    for (const VkBool32 bFeature : Needed)
    {
        if (!bFeature)
        {
            return false;
        }
    }
    return true;
}

int32 MVulkanDevice::FindQueueFamily(VkPhysicalDevice Candidate) const
{
    const TArray<VkQueueFamilyProperties> Families =
        GetList<VkQueueFamilyProperties>(vkGetPhysicalDeviceQueueFamilyProperties, Candidate);
    for (int32 Index = 0; Index < Families.Num(); ++Index)
    {
        VkBool32 bPresents = VK_TRUE;
        if (Surface != VK_NULL_HANDLE)
        {
            vkGetPhysicalDeviceSurfaceSupportKHR(Candidate, static_cast<uint32>(Index), Surface, &bPresents);
        }
        if ((Families[Index].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0 && bPresents)
        {
            return Index;
        }
    }
    return IndexNone;
}

TResult<void> MVulkanDevice::CreateDevice()
{
    const TArray<VkExtensionProperties> Available =
        GetList<VkExtensionProperties>(vkEnumerateDeviceExtensionProperties, PhysicalDevice, nullptr);
    TArray<const char*> Extensions;
    if (Surface != VK_NULL_HANDLE)
    {
        Extensions.Add(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    }
    // Matching GPU times to the CPU's needs the GPU clock and the CPU clock read together
    bCalibratedTimestamps = bTimestamps
        && Available.ContainsByPredicate([](const VkExtensionProperties& Candidate)
            { return FStringView(Candidate.extensionName) == VK_KHR_CALIBRATED_TIMESTAMPS_EXTENSION_NAME; });
    if (bCalibratedTimestamps)
    {
        Extensions.Add(VK_KHR_CALIBRATED_TIMESTAMPS_EXTENSION_NAME);
    }

    VkPhysicalDeviceVulkan12Features Features12{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
        .drawIndirectCount = VK_TRUE,
        .descriptorIndexing = VK_TRUE,
        .shaderSampledImageArrayNonUniformIndexing = VK_TRUE,
        .descriptorBindingSampledImageUpdateAfterBind = VK_TRUE,
        .descriptorBindingUpdateUnusedWhilePending = VK_TRUE,
        .descriptorBindingPartiallyBound = VK_TRUE,
        .runtimeDescriptorArray = VK_TRUE,
        .bufferDeviceAddress = VK_TRUE,
    };
    VkPhysicalDeviceVulkan13Features Features13{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
        .pNext = &Features12,
        .synchronization2 = VK_TRUE,
        .dynamicRendering = VK_TRUE,
    };
    const VkPhysicalDeviceFeatures2 Features{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
        .pNext = &Features13,
        .features = {
            .multiDrawIndirect = VK_TRUE,
            .drawIndirectFirstInstance = VK_TRUE,
            .fillModeNonSolid = VK_TRUE,
            .samplerAnisotropy = VK_TRUE,
            .textureCompressionBC = VK_TRUE,
            .shaderInt64 = VK_TRUE,
        },
    };
    const float Priority = 1.0f;
    const VkDeviceQueueCreateInfo QueueInfo{
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = QueueFamily,
        .queueCount = 1,
        .pQueuePriorities = &Priority,
    };
    const VkDeviceCreateInfo DeviceInfo{
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &Features,
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &QueueInfo,
        .enabledExtensionCount = static_cast<uint32>(Extensions.Num()),
        .ppEnabledExtensionNames = Extensions.GetData(),
    };
    if (const VkResult Result = vkCreateDevice(PhysicalDevice, &DeviceInfo, nullptr, &Device); Result != VK_SUCCESS)
    {
        return MakeError("Cannot open the GPU {}: Vulkan error {}.", Name, static_cast<int32>(Result));
    }
    volkLoadDevice(Device);
    vkGetDeviceQueue(Device, QueueFamily, 0, &Queue);
    return CreateAllocator();
}

TResult<void> MVulkanDevice::CreateAllocator()
{
    const VmaVulkanFunctions Functions{
        .vkGetInstanceProcAddr = vkGetInstanceProcAddr, .vkGetDeviceProcAddr = vkGetDeviceProcAddr};
    const VmaAllocatorCreateInfo AllocatorInfo{
        .flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT,
        .physicalDevice = PhysicalDevice,
        .device = Device,
        .pVulkanFunctions = &Functions,
        .instance = Instance,
        .vulkanApiVersion = VK_API_VERSION_1_3,
    };
    if (vmaCreateAllocator(&AllocatorInfo, &Allocator) != VK_SUCCESS)
    {
        return MakeError("Cannot start the GPU memory allocator.");
    }
    return {};
}

TResult<void> MVulkanDevice::CreateSharedObjects()
{
    if (const TResult<void> Result = CreateSamplers(); Result.IsError())
    {
        return Result;
    }
    if (const TResult<void> Result = CreateTextureArray(); Result.IsError())
    {
        return Result;
    }
    const VkCommandPoolCreateInfo CommandPoolInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
        .queueFamilyIndex = QueueFamily,
    };
    if (vkCreateCommandPool(Device, &CommandPoolInfo, nullptr, &ImmediatePool) != VK_SUCCESS)
    {
        return MakeError("Cannot create a Vulkan command pool.");
    }

    // One fixed buffer of materials, its slots handed out in runs as meshes are placed
    TResult<TUniquePtr<FVulkanBuffer>> Materials =
        CreateBuffer(static_cast<VkDeviceSize>(MaxMaterials) * sizeof(FGpuMaterial), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
            false, "Materials");
    if (Materials.IsError())
    {
        return Materials.GetError();
    }
    MaterialBuffer = Materials.StealValue();
    const VmaVirtualBlockCreateInfo MaterialSlots{.size = MaxMaterials};
    if (vmaCreateVirtualBlock(&MaterialSlots, &MaterialSpace) != VK_SUCCESS)
    {
        return MakeError("Cannot create the material buffer's records.");
    }
    return {};
}

TResult<void> MVulkanDevice::CreateSamplers()
{
    const VkSamplerCreateInfo SamplerInfo{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .anisotropyEnable = VK_TRUE,
        .maxAnisotropy = FMath::Min(MostAnisotropy, MaxAnisotropy),
        .maxLod = VK_LOD_CLAMP_NONE,
    };
    VkSamplerCreateInfo RepeatInfo = SamplerInfo;
    RepeatInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    RepeatInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    RepeatInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;

    // Depth maps are read compared with a depth, filtered between the four nearest texels; depth is reversed, so a
    // texel nearer than the depth gives 0
    VkSamplerCreateInfo ShadowInfo = SamplerInfo;
    ShadowInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    ShadowInfo.anisotropyEnable = VK_FALSE;
    ShadowInfo.maxAnisotropy = 1.0f;
    ShadowInfo.compareEnable = VK_TRUE;
    ShadowInfo.compareOp = VK_COMPARE_OP_GREATER_OR_EQUAL;
    if (vkCreateSampler(Device, &SamplerInfo, nullptr, &Sampler) != VK_SUCCESS
        || vkCreateSampler(Device, &RepeatInfo, nullptr, &RepeatSampler) != VK_SUCCESS
        || vkCreateSampler(Device, &ShadowInfo, nullptr, &ShadowSampler) != VK_SUCCESS)
    {
        return MakeError("Cannot create the texture samplers.");
    }
    return {};
}

TResult<void> MVulkanDevice::CreateTextureArray()
{
    // One array of every texture, filled as textures load, also while the GPU draws with it; places not filled yet are
    // never read. Binding 0 reads them clamped at the edges, binding 1 repeated, binding 2 holds only depth maps, read
    // compared
    static constexpr VkDescriptorBindingFlags Flags = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT
        | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT;
    const VkDescriptorBindingFlags BindingFlags[] = {Flags, Flags, Flags};
    const VkDescriptorSetLayoutBindingFlagsCreateInfo FlagsInfo{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO,
        .bindingCount = 3,
        .pBindingFlags = BindingFlags,
    };
    VkDescriptorSetLayoutBinding Bindings[3];
    for (uint32 Binding = 0; Binding < 3; ++Binding)
    {
        Bindings[Binding] = {
            .binding = Binding,
            .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .descriptorCount = MaxTextures,
            .stageFlags = VK_SHADER_STAGE_ALL,
        };
    }
    const VkDescriptorSetLayoutCreateInfo LayoutInfo{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .pNext = &FlagsInfo,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT,
        .bindingCount = 3,
        .pBindings = Bindings,
    };
    if (vkCreateDescriptorSetLayout(Device, &LayoutInfo, nullptr, &TextureLayout) != VK_SUCCESS)
    {
        return MakeError("Cannot create the texture array's layout.");
    }
    const VkDescriptorPoolSize PoolSize{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, MaxTextures * 3};
    const VkDescriptorPoolCreateInfo PoolInfo{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT,
        .maxSets = 1,
        .poolSizeCount = 1,
        .pPoolSizes = &PoolSize,
    };
    if (vkCreateDescriptorPool(Device, &PoolInfo, nullptr, &TexturePool) != VK_SUCCESS)
    {
        return MakeError("Cannot create the texture array's pool.");
    }
    const VkDescriptorSetAllocateInfo SetInfo{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = TexturePool,
        .descriptorSetCount = 1,
        .pSetLayouts = &TextureLayout,
    };
    if (vkAllocateDescriptorSets(Device, &SetInfo, &TextureSet) != VK_SUCCESS)
    {
        return MakeError("Cannot create the texture array.");
    }
    return {};
}
