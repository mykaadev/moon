#include "MAuthoringTestProject.h"

/** Adds the name that Base gets by the plain rule, which looks at each number from the first on */
static void AddPlainly(TArray<FString>& Names, FStringView Base)
{
    Names.Add(LWorldCommandsLibrary::FindFreeName(Base, '_', [&Names](FStringView Name)
    {
        return Names.Contains(FString(Name));
    }));
}

/** True when the asset files in Folder have the names Names */
static bool HasAssets(FStringView Folder, TArray<FString> Names)
{
    TArray<FString> Found;
    for (const FString& File : *LFileSystemLibrary::ListFiles(Folder))
    {
        Found.Add(LPathLibrary::GetBaseFileName(File));
    }
    Found.Sort();
    Names.Sort();
    return Found == Names;
}

TEST_CASE("Files that are copied, deleted or imported together get the names that they would get one by one")
{
    // Gaps, numbers out of order, and stems that look alike
    static constexpr FStringView Known[] = {"Speeds_7", "Speeds_3", "Speeds", "Speeds_12", "Speeds_4", "Speeds_5", "Speeds_2_2", "Speeds_2",
        "Speeds5", "Speeds_05", "Wall_7", "Wall_6", "Speeds_0", "Speeds_11", "Speeds_9", "Moss"};
    MAuthoringTestProject Project;
    const FString Folder = LPathLibrary::Combine(Project.Content, "Numbers");
    const FString Deleted = LPathLibrary::Combine(Project.Directory, "Saved/Deleted/Numbers");
    const auto WriteAll = [&Project, &Folder]()
    {
        for (const FStringView Name : Known)
        {
            (void)MAuthoringTestProject::WriteAsset(LAssetFileLibrary::GetPath(Folder, Name), "Data", "Value = 1\n");
        }
        REQUIRE(Project.Registry->Rescan().IsOk());
    };
    TArray<FString> References;
    TArray<FString> Here;
    for (const FStringView Name : Known)
    {
        References.Add(FString::Format("Numbers/{}", Name));
        Here.Add(FString(Name));
    }
    const FString All = FString::Join(References, ",");
    WriteAll();

    // An undone copy goes to the deleted files, and so does a deleted file
    const TArray<FString> Before = Here;
    TArray<FString> Gone;
    for (int32 Round = 0; Round < 3; ++Round)
    {
        for (const FStringView Name : Known)
        {
            AddPlainly(Here, Name);
        }
        REQUIRE(Project.Run(FString::Format("asset.duplicate {}", All)).IsOk());
        CHECK(HasAssets(Folder, Here));
    }
    for (int32 Round = 2; Round >= 0; --Round)
    {
        const int32 First = Before.Num() + Round * static_cast<int32>(std::size(Known));
        for (int32 Index = First; Index < Here.Num(); ++Index)
        {
            AddPlainly(Gone, Here[Index]);
        }
        Here.SetNum(First);
        REQUIRE(Project.Run("asset.undo").IsOk());
        CHECK(HasAssets(Folder, Here));
        CHECK(HasAssets(Deleted, Gone));
    }
    for (int32 Round = 0; Round < 2; ++Round)
    {
        for (const FStringView Name : Known)
        {
            AddPlainly(Gone, Name);
        }
        REQUIRE(Project.Run(FString::Format("asset.delete {}", All)).IsOk());
        CHECK(HasAssets(Folder, TArray<FString>()));
        CHECK(HasAssets(Deleted, Gone));
        WriteAll();
    }

    // Files of one name come from many folders
    TArray<FString> Sources;
    for (int32 Index = 0; Index < 20; ++Index)
    {
        const FStringView Name = Index % 3 == 0 ? "Speeds_3" : "Speeds";
        Sources.Add(LPathLibrary::Combine(Project.Directory, FString::Format("Outside/{}/{}.toml", Index, Name)));
        REQUIRE(LFileSystemLibrary::WriteTextFile(Sources.Last(), "Value = 2\n").IsOk());
        AddPlainly(Here, Name);
    }
    REQUIRE(Project.Run(FString::Format("asset.import --folder=Numbers --file={}", FString::Join(Sources, "|"))).IsOk());
    CHECK(HasAssets(Folder, Here));
}

TEST_CASE("Two files of one name that replace the same asset in one import both go to its place")
{
    MAuthoringTestProject Project;
    const FString File = LPathLibrary::Combine(Project.Content, "Numbers/Speeds.asset");
    const FAssetId Id = MAuthoringTestProject::WriteAsset(File, "Data", "Value = 1\n");
    REQUIRE(Project.Registry->Rescan().IsOk());
    const FString First = LPathLibrary::Combine(Project.Directory, "Outside/A/Speeds.toml");
    const FString Second = LPathLibrary::Combine(Project.Directory, "Outside/B/Speeds.toml");
    REQUIRE(LFileSystemLibrary::WriteTextFile(First, "Value = 2\n").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(Second, "Value = 3\n").IsOk());
    REQUIRE(Project.Run(FString::Format("asset.import --file={}|{} --folder=Numbers --replace", First, Second)).IsOk());
    CHECK(HasAssets(LPathLibrary::GetDirectory(File), {FString("Speeds")}));
    CHECK(LAssetFileLibrary::LoadMetaOf(File).Id == Id);
    CHECK(LAssetFileLibrary::LoadText(File).GetValue() == "Value = 3\n");
    CHECK(HasAssets(LPathLibrary::Combine(Project.Directory, "Saved/Deleted/Numbers"), {FString("Speeds"), FString("Speeds_2")}));
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(LAssetFileLibrary::LoadText(File).GetValue() == "Value = 1\n");
}
