#include "Components/Data/Components.h"
#include "EditorRegistries/MAssetEditors.h"
#include "EditorRegistries/MComponentEditors.h"
#include "EditorRegistries/MEditorTools.h"
#include "EditorRegistries/MPropertyOptions.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"

#include <doctest/doctest.h>

TEST_CASE("EditorFramework makes the editor registries, which start empty")
{
    const TUniquePtr<MRegistries> Registries = FTestRegistries::MakeWithLinkedModules();
    CHECK(Registries->Get<MAssetEditors>().GetAll().IsEmpty());
    CHECK(Registries->Get<MComponentEditors>().GetAll().IsEmpty());
    CHECK(Registries->Get<MPropertyOptions>().GetAll().IsEmpty());
    CHECK(Registries->Get<MEditorTools>().GetAll().IsEmpty());
}

TEST_CASE("The editor registries find a desc by its key in any letter case")
{
    static constexpr FName Sound{"Sound"};
    static constexpr FName MeshParts{"MeshParts"};
    MRegistries Registries;
    Registries.Add<MAssetEditors>().Register({.Kind = Sound});
    Registries.Add<MComponentEditors>().Register<FTransformComponent>({});
    Registries.Add<MPropertyOptions>().Register({.Name = MeshParts});

    CHECK(Registries.Get<MAssetEditors>().Find(FName("SOUND")) != nullptr);
    CHECK(Registries.Get<MAssetEditors>().Find(FName("Mesh")) == nullptr);
    const FStructInfo& Transform = FReflection::GetStruct<FTransformComponent>();
    REQUIRE(Registries.Get<MComponentEditors>().Find(FName::FromRuntime(Transform.Name)) != nullptr);
    CHECK(Registries.Get<MComponentEditors>().GetAll()[0].Component.GetText() == Transform.Name);
    CHECK(Registries.Get<MPropertyOptions>().Find(MeshParts) != nullptr);
}
