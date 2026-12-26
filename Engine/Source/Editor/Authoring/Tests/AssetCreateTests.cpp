#include "Assets/Materials/Libraries/LMaterialsLibrary.h"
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
