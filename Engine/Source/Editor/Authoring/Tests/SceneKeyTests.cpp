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
