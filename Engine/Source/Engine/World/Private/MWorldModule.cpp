#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "World/Clips/Subsystems/SBoneAttachmentsSubsystem.h"
#include "World/Clips/Subsystems/SClipsSubsystem.h"
#include "World/DataFiles/Subsystems/SDataLibrarySubsystem.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Flipbooks/Subsystems/SFlipbookLibrarySubsystem.h"
#include "World/Flipbooks/Subsystems/SFlipbooksSubsystem.h"
#include "World/Graphs/Registries/MGraphKindRegistry.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"
#include "World/Tweens/Subsystems/STweensSubsystem.h"
#include "World/Types/FWorldAssetTypes.h"
#include "World/Types/FWorldDebugSettings.h"

// The worlds and scenes: asset types, registries, components and subsystems
class MWorldModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FWorldAssetTypes::Register(Registries.GetRegistry<MAssetTypeRegistry>());
        MComponentRegistry& Types = Registries.AddRegistry<MComponentRegistry>();
        Registries.AddRegistry<MGraphKindRegistry>();
        Registries.AddRegistry<MDebugCategoryRegistry>().RegisterPhysics();
#if !ENGINE_BUILD_SHIPPING
        static_cast<void>(Registries.GetRegistry<MSettingRegistry>().Register<FWorldDebugSettings>());
#endif
        SDebugDrawSubsystem::RegisterSubsystem(Types);

        // Before each frame draws, prefabs forget their changed files first, then the others
        SPrefabLibrarySubsystem::RegisterSubsystem(Types);
        SDataLibrarySubsystem::RegisterSubsystem(Types);
        SFlipbookLibrarySubsystem::RegisterSubsystem(Types);
        SSpriteSheetsSubsystem::RegisterSubsystem(Types);

        // All run in the Late group, in this order, so tweens see this step's flipbook frames and poses
        SFlipbooksSubsystem::RegisterSubsystem(Types);
        SClipsSubsystem::RegisterSubsystem(Types);
        SBoneAttachmentsSubsystem::RegisterSubsystem(Types);
        STweensSubsystem::RegisterSubsystem(Types);
    }
};

IMPLEMENT_MODULE(MWorldModule)
