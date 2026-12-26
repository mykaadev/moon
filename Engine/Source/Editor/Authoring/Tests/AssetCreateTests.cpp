#include "Assets/Materials/Libraries/LMaterialsLibrary.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "MAuthoringTestProject.h"

TEST_CASE("A new asset of each type that can be made is one that the engine reads")
{
    MAuthoringTestProject Project;
    int32 Made = 0;
    for (const FAssetTypeDesc* const Type : Project.Registry->GetAssetTypes().GetSorted())
    {
        if (!Type->NewText.IsSet())
        {
            continue;
        }
        const FStringView Name = Type->Name.GetText();
        INFO(Name);
        const TResult<FCommandResult> Created =
            Project.Run(FString::Format("asset.create --name=Own{} --folder=New --type={}", Name, Name));
        REQUIRE(Created.IsOk());
        REQUIRE(Project.Rescanned.IsOk());
        const FAssetEntry* const Entry = Project.Registry->FindAsset(FAssetId(Created->Asset));
        REQUIRE(Entry != nullptr);
        CHECK(Entry->Type == Type->Name);
        CHECK(MAssetRegistry::GetDisplayName(*Entry) == FString::Format("Own{}", Name));
        ++Made;
    }
    CHECK(Made >= 3);

    const TResult<FAssetEntry> Material = Project.Registry->Resolve("New/OwnMaterial");
    REQUIRE(Material.IsOk());
    CHECK(LMaterialsLibrary::Load(*Project.Registry, Material->Id).IsOk());
    CHECK(Project.Run("scene.open New/OwnScene --discard").IsOk());
}

TEST_CASE("A new asset takes a free name, goes away with undo, and needs a type that can be made")
{
    MAuthoringTestProject Project;
    REQUIRE(Project.Run("asset.create Level --type=Scene").IsOk());
    REQUIRE(Project.Run("asset.create Level --type=scene").IsOk());
    const FString Second = LPathLibrary::Combine(Project.Content, "Level_2.asset");
    CHECK(LFileSystemLibrary::IsFile(Second));
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK_FALSE(LFileSystemLibrary::Exists(Second));
    CHECK(LFileSystemLibrary::IsFile(LPathLibrary::Combine(Project.Content, "Level.asset")));

    const TResult<FCommandResult> Refused = Project.Run("asset.create Crate --type=Mesh");
    REQUIRE(Refused.IsError());
    CHECK(Refused.GetError().Message.Contains("'Mesh'"));
    CHECK(Refused.GetError().Message.Contains("Scene"));
}
