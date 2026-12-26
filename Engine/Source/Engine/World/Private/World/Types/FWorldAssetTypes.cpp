#include "World/Types/FWorldAssetTypes.h"

#include "Assets/Registries/MAssetTypeRegistry.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

void FWorldAssetTypes::Register(MAssetTypeRegistry& AssetTypes)
{
    FAssetTypeDesc SceneDesc;
    SceneDesc.Name = Scene;
    SceneDesc.Icon = EUIIcon::Map;
    SceneDesc.Hue = EUIHue::Blue;
    SceneDesc.Tone = EUITone::Accent;
    SceneDesc.Order = 0;
    SceneDesc.NewText = FStringView("[Scene]\nFormat = 1\n");
    static_assert(LSceneLibrary::FileFormat == 1);
    AssetTypes.Register(MoveTemp(SceneDesc));

    FAssetTypeDesc PrefabDesc;
    PrefabDesc.Name = Prefab;
    PrefabDesc.Icon = EUIIcon::Layers;
    PrefabDesc.Hue = EUIHue::Cyan;
    PrefabDesc.Tone = EUITone::Code;
    PrefabDesc.Order = 1;
    AssetTypes.Register(MoveTemp(PrefabDesc));

    FAssetTypeDesc FlipbookDesc;
    FlipbookDesc.Name = Flipbook;
    FlipbookDesc.Extensions = {"flipbook"};
    FlipbookDesc.bTextReferences = true;
    FlipbookDesc.Icon = EUIIcon::Film;
    FlipbookDesc.Hue = EUIHue::Teal;
    FlipbookDesc.Tone = EUITone::Ok;
    FlipbookDesc.Summary = "pieces of a texture in turn";
    FlipbookDesc.Order = 3;
    FlipbookDesc.NewText = FStringView("[Flipbook]\n");
    AssetTypes.Register(MoveTemp(FlipbookDesc));
}
