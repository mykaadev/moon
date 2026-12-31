#include "Rendering/Vulkan/Objects/MVulkanDevice.h"

#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

static constexpr FLogCategory LogVulkanStartup = FLogCategory("Vulkan");

// The layer that checks every Vulkan call, when it is installed
static constexpr const char* ValidationLayer = "VK_LAYER_KHRONOS_validation";

// The most samples along a slanted view that textures take, when the GPU allows as many
static constexpr float MostAnisotropy = 16.0f;

// What the engine itself needs, 2D scenes too; a GPU without one is not picked
static constexpr VkBool32 VkPhysicalDeviceVulkan11Features::* BaseFeatures11[] = {
    &VkPhysicalDeviceVulkan11Features::shaderDrawParameters,
};
static constexpr VkBool32 VkPhysicalDeviceVulkan12Features::* BaseFeatures12[] = {
    &VkPhysicalDeviceVulkan12Features::descriptorIndexing,
    &VkPhysicalDeviceVulkan12Features::shaderSampledImageArrayNonUniformIndexing,
    &VkPhysicalDeviceVulkan12Features::descriptorBindingSampledImageUpdateAfterBind,
    &VkPhysicalDeviceVulkan12Features::descriptorBindingUpdateUnusedWhilePending,
    &VkPhysicalDeviceVulkan12Features::descriptorBindingPartiallyBound,
    &VkPhysicalDeviceVulkan12Features::runtimeDescriptorArray,
    &VkPhysicalDeviceVulkan12Features::bufferDeviceAddress,
};
static constexpr VkBool32 VkPhysicalDeviceVulkan13Features::* BaseFeatures13[] = {
    &VkPhysicalDeviceVulkan13Features::synchronization2,
    &VkPhysicalDeviceVulkan13Features::dynamicRendering,
};

// What 3D scenes need besides
static constexpr VkBool32 VkPhysicalDeviceFeatures::* SceneFeatures[] = {
    &VkPhysicalDeviceFeatures::dualSrcBlend,
    &VkPhysicalDeviceFeatures::multiDrawIndirect,
    &VkPhysicalDeviceFeatures::drawIndirectFirstInstance,
    &VkPhysicalDeviceFeatures::fillModeNonSolid,

    // Fragment shaders may ask for the number of their triangle only with it
    &VkPhysicalDeviceFeatures::geometryShader,
    &VkPhysicalDeviceFeatures::shaderInt64,
    &VkPhysicalDeviceFeatures::shaderClipDistance,
};
static constexpr VkBool32 VkPhysicalDeviceVulkan12Features::* SceneFeatures12[] = {
    &VkPhysicalDeviceVulkan12Features::drawIndirectCount,
    &VkPhysicalDeviceVulkan12Features::scalarBlockLayout,
};
static constexpr VkSubgroupFeatureFlags SceneSubgroups =
    VK_SUBGROUP_FEATURE_BASIC_BIT | VK_SUBGROUP_FEATURE_VOTE_BIT | VK_SUBGROUP_FEATURE_ARITHMETIC_BIT | VK_SUBGROUP_FEATURE_BALLOT_BIT;

// The features of a GPU, or those that a device is made with
struct FGpuFeatures final
{
    /** Links the parts into one chain, which therefore stays where it is */
    FGpuFeatures()
    {
        Core.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        Vulkan11.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
        Vulkan12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
        Vulkan13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
        Core.pNext = &Vulkan11;
        Vulkan11.pNext = &Vulkan12;
        Vulkan12.pNext = &Vulkan13;
    }

    FGpuFeatures(const FGpuFeatures&) = delete;
    FGpuFeatures& operator=(const FGpuFeatures&) = delete;

    /** The features by the version of Vulkan that brought them */
    VkPhysicalDeviceFeatures2 Core;
    VkPhysicalDeviceVulkan11Features Vulkan11;
    VkPhysicalDeviceVulkan12Features Vulkan12;
    VkPhysicalDeviceVulkan13Features Vulkan13;
};

TResult<void> MVulkanDevice::CreateInstance(SDL_Window* Window, bool bValidation)
{
    TResult<TArray<const char*>> Extensions = GetInstanceExtensions(Window);
    ENGINE_RETURN_IF_ERROR(Extensions);
    const TArray<const char*> Layers = GetValidationLayers(bValidation);
    VkApplicationInfo ApplicationInfo;
    ApplicationInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    ApplicationInfo.pEngineName = "moon";
    ApplicationInfo.apiVersion = VK_API_VERSION_1_3;
    VkInstanceCreateInfo InstanceInfo;
    InstanceInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    InstanceInfo.pApplicationInfo = &ApplicationInfo;
    InstanceInfo.enabledLayerCount = static_cast<uint32>(Layers.Num());
    InstanceInfo.ppEnabledLayerNames = Layers.GetData();
    InstanceInfo.enabledExtensionCount = static_cast<uint32>(Extensions.GetValue().Num());
    InstanceInfo.ppEnabledExtensionNames = Extensions.GetValue().GetData();
    if (const VkResult Result = vkCreateInstance(&InstanceInfo, nullptr, &Instance); Result != VK_SUCCESS)
    {
        return MakeError("Cannot start Vulkan 1.3: Vulkan error {}.", static_cast<int32>(Result));
    }
    volkLoadInstanceOnly(Instance);

    if (bDebugUtils && !Layers.IsEmpty())
    {
        VkDebugUtilsMessengerCreateInfoEXT MessengerInfo;
        MessengerInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
        MessengerInfo.messageSeverity =
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        MessengerInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT
            | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        MessengerInfo.pfnUserCallback = &MVulkanDevice::OnValidationMessage;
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
    {
        return FStringView(Extension.extensionName) == VK_EXT_DEBUG_UTILS_EXTENSION_NAME;
    });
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
    {
        return FStringView(Layer.layerName) == ValidationLayer;
    }))
    {
        LLogLibrary::Info(LogVulkanStartup, "The Vulkan validation layer is not installed, so Vulkan calls are not checked.");
        return {};
    }
    return {ValidationLayer};
}

TResult<void> MVulkanDevice::PickPhysicalDevice(bool bOnlyBase)
{
    int32 BestScore = -1;
    for (const VkPhysicalDevice Candidate : GetList<VkPhysicalDevice>(vkEnumeratePhysicalDevices, Instance))
    {
        const int32 Family = HasBaseFeatures(Candidate) ? FindQueueFamily(Candidate) : IndexNone;
        if (Family == IndexNone)
        {
            continue;
        }
        VkPhysicalDeviceProperties Properties;
        vkGetPhysicalDeviceProperties(Candidate, &Properties);

        // One that draws 3D goes before a faster one that does not
        const bool bScenes = !bOnlyBase && HasSceneFeatures(Candidate);
        const int32 Score = (bScenes ? 3 : 0)
            + (Properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU         ? 2
                    : Properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 1
                                                                                      : 0);
        if (Score > BestScore)
        {
            BestScore = Score;
            PhysicalDevice = Candidate;
            QueueFamily = static_cast<uint32>(Family);
            Name = Properties.deviceName;
            TimestampPeriod = Properties.limits.timestampPeriod;
            MaxImageSize = Properties.limits.maxImageDimension2D;
            MaxIndirectDraws = Properties.limits.maxDrawIndirectCount;
            MaxAnisotropy = Properties.limits.maxSamplerAnisotropy;
            bTimestamps = GetList<VkQueueFamilyProperties>(vkGetPhysicalDeviceQueueFamilyProperties, Candidate)[Family]
                              .timestampValidBits
                > 0;
            bDrawsScenes = bScenes;
        }
    }
    if (PhysicalDevice == VK_NULL_HANDLE)
    {
        return MakeError("No GPU here can run Vulkan 1.3 with dynamic rendering and bindless textures{}. Update the graphics driver.",
            Surface != VK_NULL_HANDLE ? " and show in the window" : "");
    }
    return {};
}

bool MVulkanDevice::HasBaseFeatures(VkPhysicalDevice Candidate)
{
    VkPhysicalDeviceProperties Properties;
    vkGetPhysicalDeviceProperties(Candidate, &Properties);
    if (Properties.apiVersion < VK_API_VERSION_1_3)
    {
        return false;
    }
    FGpuFeatures Features;
    vkGetPhysicalDeviceFeatures2(Candidate, &Features.Core);
    return HasAll(Features.Vulkan11, BaseFeatures11) && HasAll(Features.Vulkan12, BaseFeatures12) && HasAll(Features.Vulkan13, BaseFeatures13);
}

bool MVulkanDevice::HasSceneFeatures(VkPhysicalDevice Candidate)
{
    FGpuFeatures Features;
    vkGetPhysicalDeviceFeatures2(Candidate, &Features.Core);
    VkPhysicalDeviceVulkan11Properties Properties11;
    Properties11.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_PROPERTIES;
    VkPhysicalDeviceProperties2 Properties;
    Properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    Properties.pNext = &Properties11;
    vkGetPhysicalDeviceProperties2(Candidate, &Properties);
    return HasAll(Features.Core.features, SceneFeatures) && HasAll(Features.Vulkan12, SceneFeatures12)
        && (Properties11.subgroupSupportedStages & VK_SHADER_STAGE_COMPUTE_BIT) != 0
        && (Properties11.subgroupSupportedOperations & SceneSubgroups) == SceneSubgroups;
}

template <typename FeaturesType, size_t Count>
bool MVulkanDevice::HasAll(const FeaturesType& Features, VkBool32 FeaturesType::* const (&Needed)[Count])
{
    for (VkBool32 FeaturesType::* const Feature : Needed)
    {
        if (!(Features.*Feature))
        {
            return false;
        }
    }
    return true;
}

template <typename FeaturesType, size_t Count>
void MVulkanDevice::TurnOn(FeaturesType& OutFeatures, VkBool32 FeaturesType::* const (&Needed)[Count])
{
    for (VkBool32 FeaturesType::* const Feature : Needed)
    {
        OutFeatures.*Feature = VK_TRUE;
    }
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
    {
        return FStringView(Candidate.extensionName) == VK_KHR_CALIBRATED_TIMESTAMPS_EXTENSION_NAME;
    });
    if (bCalibratedTimestamps)
    {
        Extensions.Add(VK_KHR_CALIBRATED_TIMESTAMPS_EXTENSION_NAME);
    }

    // Both lists, and what is used where the GPU has it. Nothing else may be used
    FGpuFeatures Has;
    vkGetPhysicalDeviceFeatures2(PhysicalDevice, &Has.Core);
    FGpuFeatures Features;
    TurnOn(Features.Vulkan11, BaseFeatures11);
    TurnOn(Features.Vulkan12, BaseFeatures12);
    TurnOn(Features.Vulkan13, BaseFeatures13);
    if (bDrawsScenes)
    {
        TurnOn(Features.Core.features, SceneFeatures);
        TurnOn(Features.Vulkan12, SceneFeatures12);
    }
    bCompressedTextures = Has.Core.features.textureCompressionBC != VK_FALSE;
    bAnisotropy = Has.Core.features.samplerAnisotropy != VK_FALSE;
    Features.Core.features.textureCompressionBC = Has.Core.features.textureCompressionBC;
    Features.Core.features.samplerAnisotropy = Has.Core.features.samplerAnisotropy;
    const float Priority = 1.0f;
    VkDeviceQueueCreateInfo QueueInfo;
    QueueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    QueueInfo.queueFamilyIndex = QueueFamily;
    QueueInfo.queueCount = 1;
    QueueInfo.pQueuePriorities = &Priority;
    VkDeviceCreateInfo DeviceInfo;
    DeviceInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    DeviceInfo.pNext = &Features.Core;
    DeviceInfo.queueCreateInfoCount = 1;
    DeviceInfo.pQueueCreateInfos = &QueueInfo;
    DeviceInfo.enabledExtensionCount = static_cast<uint32>(Extensions.Num());
    DeviceInfo.ppEnabledExtensionNames = Extensions.GetData();
    if (const VkResult Result = vkCreateDevice(PhysicalDevice, &DeviceInfo, nullptr, &Device); Result != VK_SUCCESS)
    {
        return MakeError("Cannot open the GPU {}: Vulkan error {}.", Name, static_cast<int32>(Result));
    }
    volkLoadDevice(Device);
    vkGetDeviceQueue(Device, QueueFamily, 0, &Queue);
    Pipelines = MakeUnique<MVulkanPipelineCache>(Device);
    return CreateAllocator();
}

TResult<void> MVulkanDevice::CreateAllocator()
{
    VmaVulkanFunctions Functions;
    Functions.vkGetInstanceProcAddr = vkGetInstanceProcAddr;
    Functions.vkGetDeviceProcAddr = vkGetDeviceProcAddr;
    VmaAllocatorCreateInfo AllocatorInfo;
    AllocatorInfo.flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT;
    AllocatorInfo.physicalDevice = PhysicalDevice;
    AllocatorInfo.device = Device;
    AllocatorInfo.pVulkanFunctions = &Functions;
    AllocatorInfo.instance = Instance;
    AllocatorInfo.vulkanApiVersion = VK_API_VERSION_1_3;
    if (vmaCreateAllocator(&AllocatorInfo, &Allocator) != VK_SUCCESS)
    {
        return MakeError("Cannot start the GPU memory allocator.");
    }
    return {};
}

TResult<void> MVulkanDevice::CreateSharedObjects()
{
    ENGINE_RETURN_IF_ERROR(CreateSamplers());
    ENGINE_RETURN_IF_ERROR(CreateTextureArray());
    ImmediatePool = MakeCommandPool();
    if (ImmediatePool == VK_NULL_HANDLE)
    {
        return MakeError("Cannot create a Vulkan command pool.");
    }
    return {};
}

TResult<void> MVulkanDevice::CreateSamplers()
{
    VkSamplerCreateInfo SamplerInfo;
    SamplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    SamplerInfo.magFilter = VK_FILTER_LINEAR;
    SamplerInfo.minFilter = VK_FILTER_LINEAR;
    SamplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    SamplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    SamplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    SamplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    SamplerInfo.anisotropyEnable = bAnisotropy ? VK_TRUE : VK_FALSE;
    SamplerInfo.maxAnisotropy = bAnisotropy ? LMathLibrary::Min(MostAnisotropy, MaxAnisotropy) : 1.0f;
    SamplerInfo.maxLod = VK_LOD_CLAMP_NONE;
    VkSamplerCreateInfo RepeatInfo = SamplerInfo;
    RepeatInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    RepeatInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    RepeatInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;

    // Sharp pixels blend only where a texture draws smaller than it is
    VkSamplerCreateInfo SharpInfo = SamplerInfo;
    SharpInfo.magFilter = VK_FILTER_NEAREST;
    SharpInfo.anisotropyEnable = VK_FALSE;
    SharpInfo.maxAnisotropy = 1.0f;
    VkSamplerCreateInfo SharpRepeatInfo = RepeatInfo;
    SharpRepeatInfo.magFilter = VK_FILTER_NEAREST;
    SharpRepeatInfo.anisotropyEnable = VK_FALSE;
    SharpRepeatInfo.maxAnisotropy = 1.0f;

    // Depth maps are compared with a depth and filtered; depth is reversed, so nearer gives 0
    VkSamplerCreateInfo ShadowInfo = SamplerInfo;
    ShadowInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    ShadowInfo.anisotropyEnable = VK_FALSE;
    ShadowInfo.maxAnisotropy = 1.0f;
    ShadowInfo.compareEnable = VK_TRUE;
    ShadowInfo.compareOp = VK_COMPARE_OP_GREATER_OR_EQUAL;
    if (vkCreateSampler(Device, &SamplerInfo, nullptr, &Sampler) != VK_SUCCESS
        || vkCreateSampler(Device, &RepeatInfo, nullptr, &RepeatSampler) != VK_SUCCESS
        || vkCreateSampler(Device, &SharpInfo, nullptr, &SharpSampler) != VK_SUCCESS
        || vkCreateSampler(Device, &SharpRepeatInfo, nullptr, &SharpRepeatSampler) != VK_SUCCESS
        || vkCreateSampler(Device, &ShadowInfo, nullptr, &ShadowSampler) != VK_SUCCESS)
    {
        return MakeError("Cannot create the texture samplers.");
    }
    return {};
}

TResult<void> MVulkanDevice::CreateTextureArray()
{
    // One array of every texture, filled as textures load; unfilled places are never read
    static constexpr VkDescriptorBindingFlags Flags = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT
        | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT;
    const VkDescriptorBindingFlags BindingFlags[] = {Flags, Flags, Flags, Flags};
    VkDescriptorSetLayoutBindingFlagsCreateInfo FlagsInfo;
    FlagsInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
    FlagsInfo.bindingCount = 4;
    FlagsInfo.pBindingFlags = BindingFlags;
    VkDescriptorSetLayoutBinding Bindings[4];
    for (uint32 Index = 0; Index < 4; ++Index)
    {
        Bindings[Index].binding = Index;
        Bindings[Index].descriptorType =
            Index == 3 ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE : VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        Bindings[Index].descriptorCount = MaxTextures;
        Bindings[Index].stageFlags = VK_SHADER_STAGE_ALL;
    }
    VkDescriptorSetLayoutCreateInfo LayoutInfo;
    LayoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    LayoutInfo.pNext = &FlagsInfo;
    LayoutInfo.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
    LayoutInfo.bindingCount = 4;
    LayoutInfo.pBindings = Bindings;
    if (vkCreateDescriptorSetLayout(Device, &LayoutInfo, nullptr, &TextureLayout) != VK_SUCCESS)
    {
        return MakeError("Cannot create the texture array's layout.");
    }
    const VkDescriptorPoolSize PoolSizes[] = {
        VkDescriptorPoolSize(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, MaxTextures * 3),
        VkDescriptorPoolSize(VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, MaxTextures),
    };
    VkDescriptorPoolCreateInfo PoolInfo;
    PoolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    PoolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT;
    PoolInfo.maxSets = 1;
    PoolInfo.poolSizeCount = 2;
    PoolInfo.pPoolSizes = PoolSizes;
    if (vkCreateDescriptorPool(Device, &PoolInfo, nullptr, &TexturePool) != VK_SUCCESS)
    {
        return MakeError("Cannot create the texture array's pool.");
    }
    VkDescriptorSetAllocateInfo SetInfo;
    SetInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    SetInfo.descriptorPool = TexturePool;
    SetInfo.descriptorSetCount = 1;
    SetInfo.pSetLayouts = &TextureLayout;
    if (vkAllocateDescriptorSets(Device, &SetInfo, &TextureSet) != VK_SUCCESS)
    {
        return MakeError("Cannot create the texture array.");
    }
    return {};
}
