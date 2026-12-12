#include "Assets/MAssetKinds.h"
#include "Assets/MAssetRegistry.h"
#include "Builds/Library/FEditorBuilds.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"
#include "Properties/Library/FProperties.h"
#include "Reflection/Library/FReflection.h"
#include "Restart/Library/FEditorSessions.h"
#include "Scripts/Data/FEditorScriptData.h"
#include "Scripts/Library/FEditorScripts.h"
#include "Tasks/Library/FEditorTasks.h"
#include "UI/Library/FUILayouts.h"
#include "ViewportPanel/Library/FViewBookmarks.h"
#include "World/MBehavior.h"
#include "World/TBehaviorRef.h"

#include <doctest/doctest.h>

TEST_CASE("A build keeps its first compiler errors, and not its warnings or other lines")
{
    TArray<FString> Errors;
    const TArray<FString> Lines = {
        "[3/40] Building CXX object Ship.cpp.o",
        "Ship.cpp:12:5: error: 'Speed' was not declared in this scope",
        "Ship.cpp:20:1: warning: unused variable 'Fuel'",
        "FAILED: Ship.cpp.o",
    };
    FEditorBuilds::ReadLines(Errors, Lines);
    REQUIRE(Errors.Num() == 1);
    CHECK(Errors[0].Contains("'Speed' was not declared"));
}

TEST_CASE("A background task advances each frame, shows its steps, stops on cancel and leaves the list when it ends")
{
    FEditorTaskData Data;
    bool bStopped = false;
    const int32 Counting = FEditorTasks::Start(Data, {
                                                         .Text = "Counting",
                                                         .Total = 3,
                                                         .Update = [&bStopped](FEditorTask& Task)
    {
        ++Task.Done;
        return !bStopped && Task.Done < Task.Total;
    },
                                                         .Cancel = [&bStopped]()
    {
        bStopped = true;
    },
                                                     });
    const int32 Waiting = FEditorTasks::Start(Data, {.Text = "Waiting", .Update = [](FEditorTask&)
    {
        return true;
    }});
    CHECK(Waiting == Counting + 1);
    CHECK(FEditorTasks::GetStepText(Data.Tasks[0]) == "0 / 3");
    CHECK(FEditorTasks::GetStepText(Data.Tasks[1]).IsEmpty());

    CHECK(FEditorTasks::Advance(Data).IsEmpty());
    CHECK(FEditorTasks::GetStepText(Data.Tasks[0]) == "1 / 3");
    CHECK(FEditorTasks::Describe(Data) == FString::Format("{}  Counting  1 / 3\n{}  Waiting  (cannot be stopped)", Counting, Waiting));

    // Only a task that has a Cancel can be stopped; it leaves the list at its next update
    CHECK(!FEditorTasks::Cancel(Data, Waiting).IsOk());
    CHECK(!FEditorTasks::Cancel(Data, 99).IsOk());
    REQUIRE(FEditorTasks::Cancel(Data, Counting).IsOk());
    CHECK(bStopped);
    CHECK(FEditorTasks::Advance(Data).IsEmpty());
    REQUIRE(Data.Tasks.Num() == 1);
    CHECK(Data.Tasks[0].Id == Waiting);

    // A task that ends with an error says why
    FEditorTasks::Start(Data, {.Text = "Failing", .Update = [](FEditorTask& Task)
    {
        Task.Error = "no compiler";
        return false;
    }});
    const TArray<FString> Failures = FEditorTasks::Advance(Data);
    REQUIRE(Failures.Num() == 1);
    CHECK(Failures[0] == "'Failing' failed: no compiler");
    CHECK(Data.Tasks.Num() == 1);

    FEditorTasks::CancelAll(Data);
    CHECK(Data.Tasks.IsEmpty());
    CHECK(FEditorTasks::Describe(Data) == "No background tasks.");
}

TEST_CASE("A removed background task leaves the list without being stopped")
{
    FEditorTaskData Data;
    bool bStopped = false;
    const int32 Building = FEditorTasks::Start(Data, {.Text = "Building", .Update = [](FEditorTask&)
    {
        return true;
    },
                                                         .Cancel = [&bStopped]()
    {
        bStopped = true;
    }});
    const int32 Waiting = FEditorTasks::Start(Data, {.Text = "Waiting", .Update = [](FEditorTask&)
    {
        return true;
    }});

    FEditorTasks::Remove(Data, Building);
    CHECK(!bStopped);
    REQUIRE(Data.Tasks.Num() == 1);
    CHECK(Data.Tasks[0].Id == Waiting);

    // A number no task has changes nothing
    FEditorTasks::Remove(Data, 99);
    CHECK(Data.Tasks.Num() == 1);
}

TEST_CASE("A view bookmark keeps a view of one scene in one slot, and a new one replaces it")
{
    FEditorViewPose View;
    View.View = EEditorView::Front;
    View.Target = {120.0f, -40.0f, 5.0f};
    View.PixelsPerCentimeter = 0.25f;

    FViewBookmarkList List;
    FViewBookmarks::Set(List, "Scenes/Moon", 3, View);
    const TOptional<FEditorViewPose> Found = FViewBookmarks::Find(List, "Scenes/Moon", 3);
    REQUIRE(Found.IsSet());
    CHECK(Found->View == EEditorView::Front);
    CHECK(Found->Target.X == 120.0f);
    CHECK(Found->Target.Y == -40.0f);
    CHECK(Found->PixelsPerCentimeter == 0.25f);

    // Other slots and scenes stay empty; setting the slot again replaces it
    CHECK_FALSE(FViewBookmarks::Find(List, "Scenes/Moon", 4).IsSet());
    CHECK_FALSE(FViewBookmarks::Find(List, "Scenes/Arena", 3).IsSet());
    View.View = EEditorView::Top;
    FViewBookmarks::Set(List, "Scenes/Moon", 3, View);
    FViewBookmarks::Set(List, "Scenes/Arena", 1, View);
    CHECK(List.Bookmarks.Num() == 2);
    CHECK(FViewBookmarks::Find(List, "Scenes/Moon", 3)->View == EEditorView::Top);
    CHECK(FViewBookmarks::GetSlots(List, "Scenes/Moon") == TArray<int32>{3});
    CHECK(FViewBookmarks::GetSlots(List, "Scenes/Arena") == TArray<int32>{1});

    // The file gives them back; a bookmark out of range is left out, and a damaged value fails
    const TResult<FViewBookmarkList> Read = FViewBookmarks::Read(FViewBookmarks::Write(List));
    REQUIRE(Read.IsOk());
    CHECK(FViewBookmarks::Find(Read.GetValue(), "Scenes/Moon", 3) == FViewBookmarks::Find(List, "Scenes/Moon", 3));
    CHECK(FViewBookmarks::GetSlots(Read.GetValue(), "Scenes/Arena") == TArray<int32>{1});
    CHECK(FViewBookmarks::Read("[ViewBookmarks]\n[[ViewBookmarks.Bookmarks]]\nScene = \"Scenes/Moon\"\nSlot = 12\n")->Bookmarks.IsEmpty());
    CHECK(FViewBookmarks::Read("[ViewBookmarks]\n[[ViewBookmarks.Bookmarks]]\nScene = \"Scenes/Moon\"\nSlot = \"x\"\n").IsError());
}

TEST_CASE("An editor session survives its file: documents, selection and views")
{
    FEditorViewPose View;
    View.View = EEditorView::Right;
    View.Target = {10.0f, 20.0f, 30.0f};
    const FEditorSession Session{
        .Scene = FAssetId::New(),
        .Prefabs = {FAssetId::New(), FAssetId::New()},
        .ActiveDocument = 2,
        .Selection = {FEntityRef{FEntityId::Parse("4a6bb735-2429-4601-bfd7-f4d40dcae323").GetValue()}},
        .Views = {.Layout = EViewportLayout::Two, .ActivePane = 1, .Poses = {FEditorViewPose{}, View}},
    };
    const TResult<FEditorSession> Read = FEditorSessions::Read(FEditorSessions::Write(Session));
    REQUIRE(Read.IsOk());
    CHECK(Read->Scene == Session.Scene);
    CHECK(Read->Prefabs == Session.Prefabs);
    CHECK(Read->ActiveDocument == 2);
    CHECK(Read->Selection == Session.Selection);
    CHECK(Read->Views.Layout == EViewportLayout::Two);
    CHECK(Read->Views.ActivePane == 1);
    REQUIRE(Read->Views.Poses.Num() == 2);
    CHECK(Read->Views.Poses[1] == View);

    // A session written with scene paths, before sessions kept asset ids, is refused rather than half read
    CHECK(FEditorSessions::Read("[Session]\nScene = \"Scenes/Moon\"\nPrefabs = [\"Prefabs/Ship\"]\n").IsError());
}

// A behavior with one value of its own, for the property grid
class MEditorTestSpin final : public MBehavior
{
public:
    /** Degrees per second */
    MPROPERTY(EditAnywhere)
    float Speed = 90.0f;
};

TEST_CASE("The property grid leaves out the property a panel shows elsewhere, such as a behavior's switch")
{
    MEditorTestSpin Spin;
    const FStructInfo& Struct = FReflection::GetStruct<MEditorTestSpin>();

    // Without a hidden property, the switch it inherits is a row like any other
    const TArray<FPropertyRowView> All = FProperties::BuildRows("Spin", Struct, &Spin, {});
    TArray<FString> AllPaths;
    for (const FPropertyRowView& Row : All)
    {
        AllPaths.Add(Row.Path);
    }
    CHECK(AllPaths.Contains("bEnabled"));
    CHECK(AllPaths.Contains("Speed"));

    // Hidden, only the behavior's own values are left
    const TArray<FPropertyRowView> Shown = FProperties::BuildRows("Spin", Struct, &Spin, {.HiddenProperty = "bEnabled"});
    REQUIRE(Shown.Num() == 1);
    CHECK(Shown[0].Path == "Speed");
}

// A behavior that points at another entity's spin
class MEditorTestFollower final : public MBehavior
{
public:
    /** The spin it follows */
    MPROPERTY(EditAnywhere)
    TBehaviorRef<MEditorTestSpin> Follows;
};

TEST_CASE("A reference to a behavior offers only the entities that have one")
{
    MComponentRegistry Types;
    Types.Register<MEditorTestSpin>();
    Types.Register<MEditorTestFollower>();
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Wheel = World->CreateEntity("Wheel");
    Wheel.SetId(FEntityId::New());
    Wheel.AddBehavior<MEditorTestSpin>();
    const MEntity Rock = World->CreateEntity("Rock");
    Rock.SetId(FEntityId::New());
    MEditorTestFollower& Follower = Rock.AddBehavior<MEditorTestFollower>();

    const FPropertyGridContext Context{.World = World.Get(), .Types = &Types, .HiddenProperty = "bEnabled"};
    const TArray<FPropertyRowView> Rows =
        FProperties::BuildRows("Follower", FReflection::GetStruct<MEditorTestFollower>(), &Follower, Context);
    REQUIRE(Rows.Num() == 1);
    const FPropertyPickerView Picker = FProperties::DescribePicker(Rows[0], Context);
    REQUIRE(Picker.Choices.Num() == 2);
    CHECK(Picker.Choices[1].StartsWith("Wheel"));

    CHECK(FProperties::Pick(Rows[0], Context, 1, {}));
    CHECK(Follower.Follows.Resolve(*World) == Wheel.FindBehavior<MEditorTestSpin>());
}

TEST_CASE("A mesh part's name picks from the parts of the mesh beside it, Body for none")
{
    FStaticMeshComponent Mesh{.Mesh = FAssetId::New()};
    FPropertyGridContext Context;
    Context.GetMeshParts = [&Mesh](const FAssetId& Id) -> TOptional<TArray<FString>>
    {
        CHECK(Id == Mesh.Mesh);
        return TArray<FString>{"PART_Mount", "PART_Dish"};
    };
    const TArray<FPropertyRowView> Rows = FProperties::BuildRows("Mesh", FReflection::GetStruct<FStaticMeshComponent>(), &Mesh, Context);
    const FPropertyRowView* const Part = Rows.FindByPredicate([](const FPropertyRowView& Row)
    {
        return Row.Property != nullptr && Row.Property->Name == "Part";
    });
    REQUIRE(Part != nullptr);
    CHECK(Part->Property->MeshPartOf == "Mesh");

    FPropertyPickerView Picker = FProperties::DescribePicker(*Part, Context);
    REQUIRE(Picker.Choices.Num() == 3);
    CHECK(Picker.Label == "Body");
    CHECK(Picker.Chosen == 0);
    CHECK(FProperties::Pick(*Part, Context, 2, {}));
    CHECK(Mesh.Part == "PART_Dish");

    // A name the mesh has no part for shows as missing
    Mesh.Part = "PART_Wheel";
    Picker = FProperties::DescribePicker(*Part, Context);
    CHECK(Picker.bMissing);
    CHECK(FProperties::Pick(*Part, Context, 0, {}));
    CHECK(Mesh.Part.IsEmpty());
}

TEST_CASE("An asset field shows the asset by its name, its path in the tooltip, and a missing one's id")
{
    // Checks only after the folder exists, so it is always removed at the end
    const FString Content =
        FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EditorTests-{}", FGuid::NewGuid()));
    const FAssetId Crate = FAssetId::New();
    CHECK(FFileSystem::CreateDirectories(FPath::Combine(Content, "Meshes")).IsOk());
    CHECK(FFileSystem::WriteTextFile(FPath::Combine(Content, "Meshes/Crate.glb"), "bytes").IsOk());
    CHECK(FFileSystem::WriteTextFile(FPath::Combine(Content, "Meshes/Crate.glb.meta"),
        FString::Format("[Asset]\nId = \"{}\"\nType = \"Mesh\"\n", Crate))
            .IsOk());
    const TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(Content, FTestRegistries::GetLinked().Get<MAssetKinds>());
    CHECK(Registry.IsOk());
    if (Registry.IsOk())
    {
        FStaticMeshComponent Mesh{.Mesh = Crate};
        const FPropertyGridContext Context{.Assets = Registry.GetValue().Get()};
        const TArray<FPropertyRowView> Rows =
            FProperties::BuildRows("Mesh", FReflection::GetStruct<FStaticMeshComponent>(), &Mesh, Context);
        const FPropertyRowView* const Field = Rows.FindByPredicate([](const FPropertyRowView& Row)
        {
            return Row.Property != nullptr && Row.Property->Name == "Mesh";
        });
        CHECK(Field != nullptr);
        if (Field != nullptr)
        {
            const FPropertyPickerView Picker = FProperties::DescribePicker(*Field, Context);
            CHECK(Picker.Label == "Crate");
            CHECK(Picker.Choices.Contains(FString("Crate")));
            CHECK(Picker.Tooltip.Contains("Content/Meshes/Crate"));
            CHECK(!Picker.Tooltip.Contains(".glb"));
            CHECK(!Picker.Tooltip.Contains(Content));

            const FAssetId Gone = FAssetId::New();
            Mesh.Mesh = Gone;
            const FPropertyPickerView Missing = FProperties::DescribePicker(*Field, Context);
            CHECK(Missing.bMissing);
            CHECK(Missing.Label == "Missing");
            CHECK(Missing.Tooltip.Contains(Gone.ToString()));
        }
    }
    (void)FFileSystem::DeleteDirectoryRecursively(Content);
}

TEST_CASE("A command file runs its lines trimmed, without blank lines and comments")
{
    const TArray<FString> Lines = FEditorScripts::ReadLines("# Shots\n\n  entity.create --name=Rock  \r\n"
                                                            "   # a note\ncapture.screenshot --file=Rock.png\n");
    REQUIRE(Lines.Num() == 2);
    CHECK(Lines[0] == "entity.create --name=Rock");
    CHECK(Lines[1] == "capture.screenshot --file=Rock.png");
}

TEST_CASE("A command file's report lists each line, the pictures saved and whether all succeeded")
{
    FEditorScriptData Data{.Path = "Shots.commands"};
    Data.Records.Add({.Line = "entity.create --name=Rock", .Result = "Created \"Rock\"."});
    Data.Pictures.Add("Saved/Rock.png");
    CHECK(FEditorScripts::MakeReport(Data, {})
        == R"({"file":"Shots.commands","ok":true,"lines":[{"line":"entity.create --name=Rock","ok":true,)"
           R"("message":"Created \"Rock\"."}],"pictures":["Saved/Rock.png"],"error":null})");

    Data.Records.Add({.Line = "entity.fly", .Result = "No command 'entity.fly'.", .bSucceeded = false});
    CHECK(FEditorScripts::MakeReport(Data, {}).Contains(R"("ok":false,"lines")"));
    CHECK(FEditorScripts::MakeReport({}, "No such file.").EndsWith(R"("error":"No such file."})"));
}

TEST_CASE("The editor gets the presets of its own folder and of the modules it links, in menu order")
{
    const TArray<FString> Names = FUILayouts::GetNames("");
    REQUIRE(Names.Num() == 3);
    CHECK(Names[0] == FString("Default"));
    CHECK(Names[1] == FString("Level design"));
    CHECK(Names[2] == FString("Insights"));
    for (const FString& Name : Names)
    {
        CHECK(FUILayouts::Find(Name, "").IsOk());
        CHECK(FUILayouts::CheckName(Name).IsError());
    }
    CHECK(FUILayouts::IsPreset("level DESIGN"));
}
