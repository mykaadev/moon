#include "Authoring/SceneEditing/Libraries/LSceneProblemsLibrary.h"
#include "World/Components/CSpriteComponent.h"
#include "MAuthoringTestProject.h"

// A project whose open document is looked at again and again, as a panel looks in every frame
class MSceneKeyTest final
{
public: // Functions
    /** Constructor */
    MSceneKeyTest()
    {
        MAuthoringTestProject::AddSprite(*Project.World, "Lamp", MAuthoringTestProject::Gray);
        REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
        (void)IsChanged();
    }

    /** True when a view made at the last look must be made again */
    [[nodiscard]] bool IsChanged()
    {
        const FSceneKey Last = Key;
        Key = Project.Document->MakeKey(*Project.Registry);
        return !(Key == Last);
    }

    /** True when the command line Line runs, a view must be made again once, and then no more */
    [[nodiscard]] bool ChangesOnce(FStringView Line) { return Project.Run(Line).IsOk() && IsChanged() && !IsChanged(); }

public: // Variables
    /** The project */
    MAuthoringTestProject Project;

    /** What the last look saw */
    FSceneKey Key;
};

TEST_CASE("A view of a document is made again for each thing that changes it, and not while nothing does")
{
    MSceneKeyTest Test;
    for (int32 Frame = 0; Frame < 200; ++Frame)
    {
        CHECK(!Test.IsChanged());
    }
    CHECK(Test.ChangesOnce("entity.rename --entity=Lamp --name=Light"));
    REQUIRE(Test.Project.Transactions.Undo().IsOk());
    CHECK(Test.IsChanged());
    REQUIRE(Test.Project.Transactions.Redo().IsOk());
    CHECK(Test.IsChanged());
    REQUIRE(Test.Project.Document->Save().IsOk());
    CHECK(Test.IsChanged());
    CHECK(Test.ChangesOnce("entity.delete Light"));

    // A reload that finds every prefab as it was still makes the instances again
    Test.Project.Library->Forget();
    CHECK(Test.IsChanged());
    REQUIRE(Test.Project.Registry->Rescan().IsOk());
    CHECK(Test.IsChanged());
    Test.Project.Reopen();
    CHECK(Test.IsChanged());
    Test.Project.Document->New();
    CHECK(Test.IsChanged());
    CHECK(!Test.IsChanged());
}

TEST_CASE("A problem that a deleted asset makes is there at the next look")
{
    MSceneKeyTest Test;
    const FAssetId Picture = MAuthoringTestProject::WriteAsset(
        LPathLibrary::Combine(Test.Project.Content, "Dot.asset"), FAssetsAssetTypes::Texture.GetText(), "");
    REQUIRE(Test.Project.Registry->Rescan().IsOk());
    Test.Project.World->FindEntity("Lamp").EditComponent<CSpriteComponent>().Texture = Picture;
    CHECK(Test.IsChanged());
    CHECK(LSceneProblemsLibrary::Find(*Test.Project.World, Test.Project.Types, *Test.Project.Registry).IsEmpty());

    REQUIRE(LFileSystemLibrary::DeleteFile(LPathLibrary::Combine(Test.Project.Content, "Dot.asset")).IsOk());
    REQUIRE(Test.Project.Registry->Rescan().IsOk());
    CHECK(Test.IsChanged());
    CHECK(LSceneProblemsLibrary::Find(*Test.Project.World, Test.Project.Types, *Test.Project.Registry).Num() == 1);
}

TEST_CASE("A view of a document is made again after a change that is taken back")
{
    MSceneKeyTest Test;
    MTransactions& Transactions = Test.Project.Transactions;
    const FEntity Lamp = Test.Project.World->FindEntity("Lamp");

    // While it is made, and once more after it
    Transactions.Begin("Drag", EChangeSource::Editor);
    CHECK(Test.IsChanged());
    (void)Transactions.Cancel();
    CHECK(Test.IsChanged());
    CHECK(!Test.IsChanged());

    // Between two looks, too: the entity that comes back is another one
    Transactions.Begin("Delete", EChangeSource::Editor);
    Transactions.Modify(Lamp);
    Test.Project.World->DestroyEntity(Lamp);
    (void)Transactions.Cancel();
    CHECK(!Lamp.IsValid());
    CHECK(Test.Project.World->FindEntity("Lamp").IsValid());
    CHECK(Test.IsChanged());

    // One that changed nothing leaves the view as it is
    Transactions.Begin("Look", EChangeSource::Editor);
    Transactions.Modify(Test.Project.World->FindEntity("Lamp"));
    (void)Transactions.Cancel();
    CHECK(!Test.IsChanged());
}
