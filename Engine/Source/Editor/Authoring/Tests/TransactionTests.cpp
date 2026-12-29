#include "MAuthoringTestProject.h"

TEST_CASE("A step keeps each of many entities once, as it was before the first change, and the next step starts anew")
{
    static constexpr int32 Count = 300;
    MAuthoringTestProject Project;
    MTransactions& History = Project.Transactions;
    const FEntity Root = Project.World->CreateEntity("Root");
    TArray<FEntityId> Ids;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const FEntity Child = MAuthoringTestProject::AddSprite(*Project.World, FString::Format("Child {}", Index), MAuthoringTestProject::Gray);
        REQUIRE(Child.SetParent(Root));
        Ids.Add(Child.GetId());
    }
    const auto HaveName = [&Project, &Ids](FStringView Name)
    {
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const FEntity Entity = Project.World->FindById(Ids[Index]);
            if (!Entity.IsValid() || Entity.GetName() != FString::Format("{} {}", Name, Index))
            {
                return false;
            }
        }
        return true;
    };

    // Each is given again after its change, alone and with its parent, and a new one is made in between
    const auto Rename = [&Project, &History, &Ids, Root](FStringView Name)
    {
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const FEntity Entity = Project.World->FindById(Ids[Index]);
            History.Modify(Entity);
            Entity.SetName(FString::Format("{} {}", Name, Index));
            History.Modify(Entity);
        }
        History.Modify(Root);
    };
    History.Begin("First", EChangeSource::Editor);
    Rename("First");
    const FEntity Made = Project.World->CreateEntity("Made");
    Made.SetId(FEntityId::New());
    const FEntityId MadeId = Made.GetId();
    History.Created(Made);
    History.Modify(Made);
    History.End();
    History.Begin("Second", EChangeSource::Editor);
    Rename("Second");
    History.End();

    REQUIRE(History.Undo().IsOk());
    CHECK(HaveName("First"));
    CHECK(Project.World->FindById(MadeId).IsValid());
    REQUIRE(History.Undo().IsOk());
    CHECK(HaveName("Child"));
    CHECK_FALSE(Project.World->FindById(MadeId).IsValid());
    REQUIRE(History.Redo().IsOk());
    REQUIRE(History.Redo().IsOk());
    CHECK(HaveName("Second"));
    CHECK(Project.World->FindById(MadeId).IsValid());

    // One that is dropped is forgotten too
    History.Begin("Dropped", EChangeSource::Editor);
    Rename("Dropped");
    (void)History.Cancel();
    CHECK(HaveName("Second"));
    History.Begin("Third", EChangeSource::Editor);
    Rename("Third");
    History.End();
    REQUIRE(History.Undo().IsOk());
    CHECK(HaveName("Second"));

    // A change inside another that is dropped leaves the one around it open, and whole
    History.Begin("Outer", EChangeSource::Editor);
    Rename("Outer");
    History.Begin("Inner", EChangeSource::Editor);
    Rename("Inner");
    REQUIRE(History.Cancel().IsOk());
    CHECK(HaveName("Second"));
    CHECK(History.IsOpen());
    for (int32 Index = 0; Index < Count; ++Index)
    {
        // The one around it told of these already, so it does not have to again
        Project.World->FindById(Ids[Index]).SetName("After");
    }
    History.End();
    CHECK_FALSE(History.IsOpen());
    REQUIRE(History.Undo().IsOk());
    CHECK(HaveName("Second"));

    // One step that cannot be taken back is told
    History.Begin("Stuck", EChangeSource::Editor);
    FTransactionStep Step;
    Step.Undo = []() -> TResult<void>
    {
        return MakeError("The file is locked.");
    };
    Step.Redo = []()
    {
        return TResult<void>();
    };
    History.AddStep(MoveTemp(Step));
    CHECK(History.Cancel().IsError());
    CHECK_FALSE(History.IsOpen());
}
