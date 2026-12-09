#include "OutlinerPanel/Library/FOutliner.h"
#include "OutlinerPanel/Library/FOutlinerSteps.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

TEST_CASE("The Outliner unfolds the way to an entity selected elsewhere once, and scrolls to its line")
{
    // Props holds Stack, whose child is Crate; Lamp is a root outside any folder. Both Props and Stack start folded
    const TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Stack = World->CreateEntity("Stack");
    Stack.SetFolder("Props");
    const MEntity Crate = World->CreateEntity("Crate");
    REQUIRE(Crate.SetParent(Stack));
    const MEntity Lamp = World->CreateEntity("Lamp");
    FOutlinerData Data;
    Data.FoldedFolders.Add("Props");
    Data.FoldedEntities.Add(Stack.GetNumber());

    // The rows sorted by name, as the shown world gives them
    const auto Gather = [&]()
    {
        FOutlinerList List;
        for (const MEntity Entity : {Crate, Lamp, Stack})
        {
            List.Rows.Add({.Entity = Entity, .Parent = Entity.GetParent(), .Kind = "Entity"});
        }
        FOutlinerSteps::LinkRows(List);
        List.Folders = FOutlinerSteps::GetRootFolders(List);
        FOutliner::BuildLines(Data, List);
        return List;
    };

    // Folded, the list shows the folder and Lamp, and Crate has no line to scroll to
    Data.List = Gather();
    REQUIRE(Data.List.Lines.Num() == 2);
    CHECK(Data.List.Lines[0].bFolder);
    CHECK(FOutliner::FindLine(Data.List, Lamp) == 1);
    CHECK(FOutliner::FindLine(Data.List, Crate) == IndexNone);

    // Revealing Crate unfolds its parent and its root's folder: Props, Stack, Crate, then Lamp
    FOutliner::UnfoldTo(Data, Crate);
    Data.List = Gather();
    REQUIRE(Data.List.Lines.Num() == 4);
    const int32 Line = FOutliner::FindLine(Data.List, Crate);
    REQUIRE(Line == 2);
    CHECK(Data.List.Lines[Line].Depth == 2);
    CHECK(FOutliner::FindLine(Data.List, Stack) == 1);
    CHECK(Data.List.Lines[1].bHasChildren);

    // The line scrolls into view once, when it is drawn
    Data.RevealLine = Line;
    CHECK_FALSE(FOutliner::TakeReveal(Data, 1));
    CHECK(FOutliner::TakeReveal(Data, Line));
    CHECK_FALSE(FOutliner::TakeReveal(Data, Line));

    // Collapse All folds them again
    FOutlinerSteps::FoldAll(Data);
    CHECK(Data.FoldedFolders.Contains(FString("Props")));
    CHECK(Data.FoldedEntities.Contains(Stack.GetNumber()));
    Data.List = Gather();
    CHECK(Data.List.Lines.Num() == 2);
}

TEST_CASE("The Outliner shows the eye and the label only, until the Type or Id column is added")
{
    const FOutlinerData Data;
    CHECK_FALSE(FOutliner::AreTypesShown(Data));
    CHECK_FALSE(FOutliner::AreIdsShown(Data));
}
