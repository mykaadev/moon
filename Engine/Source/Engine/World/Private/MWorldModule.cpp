#include "Assets/MAssetTypes.h"
#include "Clips/MBoneAttachments.h"
#include "Clips/MClips.h"
#include "Components/MComponentRegistry.h"
#include "DataFiles/MDataLibrary.h"
#include "Debug/MDebugCategories.h"
#include "Debug/MDebugDraw.h"
#include "Flipbooks/MFlipbookLibrary.h"
#include "Flipbooks/MFlipbooks.h"
#include "Graphs/MGraphKinds.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Settings/MSettings.h"
#include "Sprites/MSpriteSheets.h"
#include "Tweens/MTweens.h"
#include "World/Data/FWorldDebugSettings.h"
#include "World/FWorldAssetTypes.h"

// The worlds and scenes: asset types, registries, components and subsystems
class MWorldModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FWorldAssetTypes::Register(Registries.GetRegistry<MAssetTypes>());
        MComponentRegistry& Types = Registries.AddRegistry<MComponentRegistry>();
        Registries.AddRegistry<MGraphKinds>();
        Registries.AddRegistry<MDebugCategories>().RegisterPhysics();
#if !ENGINE_BUILD_SHIPPING
        static_cast<void>(Registries.GetRegistry<MSettings>().Register<FWorldDebugSettings>());
#endif
        MDebugDraw::RegisterSubsystem(Types);

        // Before each frame draws, prefabs forget their changed files first, then the others
        MPrefabLibrary::RegisterSubsystem(Types);
        MDataLibrary::RegisterSubsystem(Types);
        MFlipbookLibrary::RegisterSubsystem(Types);
        MSpriteSheets::RegisterSubsystem(Types);

        // All run in the Late group, in this order, so tweens see this step's flipbook frames and poses
        MFlipbooks::RegisterSubsystem(Types);
        MClips::RegisterSubsystem(Types);
        MBoneAttachments::RegisterSubsystem(Types);
        MTweens::RegisterSubsystem(Types);
    }
};

IMPLEMENT_MODULE(MWorldModule)
