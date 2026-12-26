#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "EditorFramework/Properties/Libraries/LPropertiesLibrary.h"
#include "PropertyPickerTestTypes.h"
#include "World/Objects/MWorld.h"

#include <doctest/doctest.h>

// A project with four assets, a world with two entities, and a context that counts the pictures it is asked for
class MPickerTest final
{
public: // Functions
    /** Writes the assets and finds them */
    MPickerTest()
        : Folder(LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid())))
        , World(MWorld::Create())
    {
        // The folders are in another order than the names, and two meshes share one name
        Rock = AddAsset("A/Rock.asset", FAssetsAssetTypes::Mesh);
        Barrel = AddAsset("B/Barrel.asset", FAssetsAssetTypes::Mesh);
        OtherRock = AddAsset("C/Rock.asset", FAssetsAssetTypes::Mesh);
        Paint = AddAsset("A/Paint.asset", FAssetsAssetTypes::Material);
        FAssetsAssetTypes::Register(Types);
        TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Folder, Types);
        REQUIRE(Created.IsOk());
        Registry = MoveTemp(Created.GetValue());
        World->CreateEntity("Door").SetId(FEntityId::New());
        World->CreateEntity("Lamp").SetId(FEntityId::New());
        Context.Assets = Registry.Get();
        Context.World = World.Get();
        Context.DescribeAsset = [this](const FAssetEntry& Entry)
        {
            ++Pictures;
            FAssetThumbnailView View;
            View.PictureId = Entry.Id == Barrel ? 7 : 8;
            return View;
        };
    }

    /** Deletes the project */
    ~MPickerTest() { (void)LFileSystemLibrary::DeleteDirectoryRecursively(Folder); }

    MPickerTest(const MPickerTest&) = delete;
    MPickerTest& operator=(const MPickerTest&) = delete;

    /** The row of the property at Path */
    [[nodiscard]] FPropertyRowView GetRow(FStringView Path)
    {
        const TArray<FPropertyRowView> Rows = LPropertiesLibrary::BuildRows("Test", LReflectionLibrary::GetStruct<FPickerTestSettings>(), &Settings, Context);
        const FPropertyRowView* const Row = Rows.FindByPredicate([Path](const FPropertyRowView& Candidate)
        {
            return Candidate.Path == Path;
        });
        REQUIRE(Row != nullptr);
        return *Row;
    }

private: // Functions
    /** Writes an asset of Type at Path and returns its id */
    FAssetId AddAsset(FStringView Path, FName Type) const
    {
        FAssetMeta Meta;
        Meta.Id = FAssetId::New();
        Meta.Type = FString(Type.GetText());
        const FString File = LPathLibrary::Combine(Folder, Path);
        REQUIRE(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(File)).IsOk());
        REQUIRE(LAssetFileLibrary::Save(File, Meta, "bytes").IsOk());
        return Meta.Id;
    }

public: // Variables
    /** The content folder */
    FString Folder;

    /** The world with the entities */
    TUniquePtr<MWorld> World;

    /** The types of the assets */
    MAssetTypeRegistry Types;

    /** The assets */
    TUniquePtr<MAssetRegistry> Registry;

    /** The meshes */
    FAssetId Rock;
    FAssetId Barrel;
    FAssetId OtherRock;

    /** The material */
    FAssetId Paint;

    /** The object whose fields are drawn */
    FPickerTestSettings Settings;

    /** What the fields pick from */
    FPropertyGridContext Context;

    /** How many pictures were asked for */
    int32 Pictures = 0;
};

TEST_CASE("A closed asset field and an open one ask for the picture of their own asset only")
{
    MPickerTest Test;
    Test.Settings.Mesh = Test.Barrel;
    const FPropertyRowView Row = Test.GetRow("Mesh");
    const FPropertyPickerView Field = LPropertiesLibrary::DescribeField(Row, Test.Context);
    CHECK(Field.Label == "Barrel");
    CHECK(Field.Current.IsSet());
    CHECK_FALSE(Field.bMissing);
    CHECK(Field.Choices.IsEmpty());
    CHECK(Test.Pictures == 1);

    // By name, and one name twice in the order of the files
    const FPropertyPickerView Picker = LPropertiesLibrary::DescribePicker(Row, Test.Context);
    CHECK(Picker.Label == Field.Label);
    CHECK(Picker.Tooltip == Field.Tooltip);
    const TArray<FAssetId> Expected = {FAssetId(), Test.Barrel, Test.Rock, Test.OtherRock};
    CHECK(Picker.Assets == Expected);
    CHECK(Picker.Chosen == 1);
    CHECK(Test.Pictures == 2);
}

TEST_CASE("Each entry of the open menu gives its picture, its type and its path when it is asked, and None a crossed tile")
{
    MPickerTest Test;
    const FPropertyPickerView Picker = LPropertiesLibrary::DescribePicker(Test.GetRow("Mesh"), Test.Context);
    CHECK(Test.Pictures == 0);
    REQUIRE(Picker.DescribeAsset);
    REQUIRE(Picker.Assets.Num() == 4);
    const FPropertyPickerAsset None = Picker.DescribeAsset(Picker.Assets[0]);
    CHECK(None.Thumbnail.Icon == EUIIcon::X);
    CHECK(None.Note == FString::Format("No {}", Test.Registry->GetLabel(FAssetsAssetTypes::Mesh)));
    CHECK(None.Path.IsEmpty());
    CHECK(Test.Pictures == 0);
    const FPropertyPickerAsset Barrel = Picker.DescribeAsset(Picker.Assets[1]);
    CHECK(Barrel.Thumbnail.PictureId == 7);
    CHECK(Barrel.Note == Test.Registry->GetLabel(FAssetsAssetTypes::Mesh));
    CHECK(Barrel.Path == Test.Registry->GetDisplayPath(*Test.Registry->FindAsset(Test.Barrel)));
    CHECK(Test.Pictures == 1);

    // Two assets with one name are told apart
    CHECK(Picker.DescribeAsset(Picker.Assets[2]).Path == Test.Registry->GetDisplayPath(*Test.Registry->FindAsset(Test.Rock)));
    CHECK(Picker.DescribeAsset(Picker.Assets[3]).Path == Test.Registry->GetDisplayPath(*Test.Registry->FindAsset(Test.OtherRock)));

    // A menu whose assets have no pictures lists names only
    Test.Context.DescribeAsset = {};
    CHECK_FALSE(LPropertiesLibrary::DescribePicker(Test.GetRow("Mesh"), Test.Context).DescribeAsset);
}

TEST_CASE("An asset field takes a dragged asset of its type only")
{
    MPickerTest Test;
    const FPropertyRowView Row = Test.GetRow("Mesh");
    CHECK(LPropertiesLibrary::CanDrop(Row, Test.Context, Test.Rock.ToString()));
    CHECK_FALSE(LPropertiesLibrary::CanDrop(Row, Test.Context, Test.Paint.ToString()));
    CHECK_FALSE(LPropertiesLibrary::CanDrop(Row, Test.Context, FAssetId::New().ToString()));
    CHECK_FALSE(LPropertiesLibrary::CanDrop(Row, Test.Context, FAssetId().ToString()));
    CHECK_FALSE(LPropertiesLibrary::CanDrop(Row, Test.Context, "Rock"));
    CHECK_FALSE(LPropertiesLibrary::CanDrop(Test.GetRow("Target"), Test.Context, Test.Rock.ToString()));
}

TEST_CASE("A choice of the open menu sets the asset that the menu showed there")
{
    MPickerTest Test;
    const FPropertyRowView Row = Test.GetRow("Mesh");
    const FPropertyPickerView Picker = LPropertiesLibrary::DescribePicker(Row, Test.Context);
    for (int32 Index = 0; Index < Picker.Assets.Num(); ++Index)
    {
        CHECK(LPropertiesLibrary::Pick(Row, Test.Context, Index, {}));
        CHECK(Test.Settings.Mesh == Picker.Assets[Index]);
    }
}

TEST_CASE("A menu picks what it showed, also when the project changed since it opened")
{
    // The mesh that comes first is gone, so every place in a list made now is another one
    MPickerTest Test;
    const FPropertyRowView Mesh = Test.GetRow("Mesh");
    const FPropertyPickerView Meshes = LPropertiesLibrary::DescribePicker(Mesh, Test.Context);
    REQUIRE(LFileSystemLibrary::DeleteFile(LPathLibrary::Combine(Test.Folder, "B/Barrel.asset")).IsOk());
    REQUIRE(Test.Registry->Rescan().IsOk());
    CHECK(LPropertiesLibrary::Pick(Mesh, Test.Context, Meshes, 2, {}));
    CHECK(Test.Settings.Mesh == Test.Rock);

    // What is gone is not picked
    CHECK_FALSE(LPropertiesLibrary::Pick(Mesh, Test.Context, Meshes, 1, {}));
    CHECK_FALSE(LPropertiesLibrary::Pick(Mesh, Test.Context, Meshes, 4, {}));
    CHECK(Test.Settings.Mesh == Test.Rock);
    CHECK(LPropertiesLibrary::Pick(Mesh, Test.Context, Meshes, 0, {}));
    CHECK_FALSE(Test.Settings.Mesh.IsValid());

    const FPropertyRowView Target = Test.GetRow("Target");
    const FPropertyPickerView Entities = LPropertiesLibrary::DescribePicker(Target, Test.Context);
    REQUIRE(Entities.Entities.Num() == 3);
    const FEntityId Door = Test.World->FindEntity("Door").GetId();
    const FEntityId Lamp = Test.World->FindEntity("Lamp").GetId();
    Test.World->DestroyEntity(Test.World->FindEntity("Door"));
    Test.World->CreateEntity("Tree").SetId(FEntityId::New());
    CHECK(LPropertiesLibrary::Pick(Target, Test.Context, Entities, Entities.Entities.Find(Lamp), {}));
    CHECK(Test.Settings.Target.Id == Lamp);
    CHECK_FALSE(LPropertiesLibrary::Pick(Target, Test.Context, Entities, Entities.Entities.Find(Door), {}));
    CHECK(Test.Settings.Target.Id == Lamp);
    CHECK(LPropertiesLibrary::Pick(Target, Test.Context, Entities, 0, {}));
    CHECK_FALSE(Test.Settings.Target.IsSet());
}

TEST_CASE("A closed field says when its asset is gone or not set")
{
    MPickerTest Test;
    CHECK(LPropertiesLibrary::DescribeField(Test.GetRow("Mesh"), Test.Context).Label == "None");
    Test.Settings.Mesh = FAssetId::New();
    const FPropertyPickerView Field = LPropertiesLibrary::DescribeField(Test.GetRow("Mesh"), Test.Context);
    CHECK(Field.bMissing);
    CHECK(Field.Label == "Missing");
}

TEST_CASE("A closed entity field names its entity, and only the open one lists the world")
{
    MPickerTest Test;
    Test.Settings.Target = FEntityRef::To(Test.World->FindEntity("Lamp"));
    const FPropertyRowView Row = Test.GetRow("Target");
    const FPropertyPickerView Field = LPropertiesLibrary::DescribeField(Row, Test.Context);
    CHECK(Field.Label == "Lamp");
    CHECK(Field.Choices.IsEmpty());
    const FPropertyPickerView Picker = LPropertiesLibrary::DescribePicker(Row, Test.Context);
    CHECK(Picker.Label == "Lamp");
    CHECK(Picker.Choices.Num() == 3);
    REQUIRE(Picker.Choices.IsValidIndex(Picker.Chosen));
    CHECK(Picker.Choices[Picker.Chosen].StartsWith("Lamp"));
}
