#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/FGuid.h"
#include "Misc/Library/FBuild.h"
#include "Misc/Library/FSystem.h"
#include "ProjectBuild/MProjectBuildTask.h"

#include <doctest/doctest.h>

#if defined(_WIN32)
/** Runs the engine's own Build.bat with Arguments until it ends */
static TUniquePtr<MProjectBuildTask> RunBuildTool(TArrayView<const FString> Arguments)
{
    TResult<TUniquePtr<MProjectBuildTask>> Started = MProjectBuildTask::CreateTool(ENGINE_DIRECTORY, Arguments, "The build tool");
    REQUIRE(Started.IsOk());
    TUniquePtr<MProjectBuildTask> Task = Started.StealValue();
    const uint64 Start = FSystem::GetMonotonicNanoseconds();
    while (Task->IsBuilding() && FSystem::GetSecondsSince(Start) < 120.0)
    {
        FSystem::Sleep(0.02);
        Task->Update();
    }
    return Task;
}

// A project "Racer" with C++ of its own, for which the build tool writes its files without a build
class MCodeProject final
{
public: // Functions
    /** Constructor. Writes the project, whose module has Header in Public */
    explicit MCodeProject(FStringView Header)
        : Root(FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("Moon Racer {}", FGuid::NewGuid())))
    {
        const FString Module = FPath::Combine(Root, "Source/Racer");
        REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Root, "Racer.project"), "[Project]\nName = \"Racer\"\n").IsOk());
        REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Module, "Racer.cs"), "class Racer : Game\n{\n    string[] Dependencies = [\"Core\", \"World\"];\n}\n").IsOk());
        REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Module, "Private/Racer.cpp"), "#include \"Parts.h\"\n").IsOk());
        REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Module, "Public/Parts.h"), Header).IsOk());

        // The configuration of this test, whose files of the engine are there and stay as they are
        const TArray<FString> Arguments = {FString(FBuild::GetConfigurationName()), FString("--files"), FString("--project"), Root};
        const TUniquePtr<MProjectBuildTask> Task = RunBuildTool(Arguments);
        INFO(Task->GetLog());
        REQUIRE(Task->GetState() == EBuildState::Succeeded);
    }

    /** Deletes the files */
    ~MCodeProject() { (void)FFileSystem::DeleteDirectoryRecursively(Root); }

    MCodeProject(const MCodeProject&) = delete;
    MCodeProject& operator=(const MCodeProject&) = delete;

    /** The text of the file Name, a path in the project's Intermediate folder */
    [[nodiscard]] FString Read(FStringView Name) const
    {
        const TResult<FString> Text = FFileSystem::ReadTextFile(FPath::Combine(FPath::Combine(Root, "Intermediate"), Name));
        REQUIRE(Text.IsOk());
        return Text.GetValue();
    }

    /** The code that registers the components and behaviors of the project */
    [[nodiscard]] FString ReadTypes() const { return Read(FString::Format("Build/{}/Generated/RacerTypes.cpp", FBuild::GetConfigurationName())); }

private: // Variables
    /** The folder of the project */
    FString Root;
};

TEST_CASE("The solution of a project builds the game in Shipping, which has no editor")
{
    const MCodeProject Project("#pragma once\n");
    for (const FStringView Target : {FStringView("RacerEditor"), FStringView("Engine")})
    {
        const FString Text = Project.Read(FString::Format("Solution/{}.vcxproj", Target));
        INFO(Text);
        const int32 Start = Text.Find("<NMakeBuildCommandLine Condition=\"'$(Configuration)'=='Shipping'\">");
        REQUIRE(Start >= 0);
        const FString Shipping = Text.Mid(Start);
        CHECK(Text.Left(Start).Contains(" --target RacerEditor</NMakeBuildCommandLine>"));
        CHECK(Shipping.Left(Shipping.Find("\n")).EndsWith(" --target RacerGame</NMakeBuildCommandLine>"));
    }
}

TEST_CASE("The build tool finds nothing wrong with itself")
{
    const TArray<FString> Arguments = {FString("check")};
    const TUniquePtr<MProjectBuildTask> Task = RunBuildTool(Arguments);
    INFO(Task->GetLog());
    CHECK(Task->GetState() == EBuildState::Succeeded);
}

TEST_CASE("The build tool gets the folder of a project with an exclamation mark in it as it is")
{
    // The folder is not there, so the tool says which one it looked for and stops
    const FString Name = FString::Format("Fun! {}", FGuid::NewGuid());
    const TArray<FString> Arguments = {FString("--share"), FString("--project"), FPath::Combine(FFileSystem::GetTempDirectory(), Name)};
    const TUniquePtr<MProjectBuildTask> Task = RunBuildTool(Arguments);
    CHECK(Task->GetState() == EBuildState::Failed);
    CHECK(Task->GetLog().Contains(FString::Format("{}; there are 0.", Name)));
}

TEST_CASE("A behavior or component inside #if is registered inside the same #if")
{
    const MCodeProject Project("#pragma once\n"
                               "class MCar final : public MBehavior\n{\n};\n"
                               "#if !ENGINE_BUILD_SHIPPING\n"
                               "class MDebugFly final : public MBehavior\n{\n};\n"
                               "struct MSTRUCT() FDebugComponent\n{\n};\n"
                               "#endif\n");
    const FString Types = Project.ReadTypes();
    INFO(Types);
    CHECK(Types.Contains("{\n    Types.RegisterFoundBehavior<MCar>();\n#if"));
    CHECK(Types.Contains("#if (!ENGINE_BUILD_SHIPPING)\n    Types.RegisterFoundBehavior<MDebugFly>();\n#endif\n"));
    CHECK(Types.Contains("#if (!ENGINE_BUILD_SHIPPING)\n    Types.RegisterFoundComponent<FDebugComponent>();\n#endif\n"));
}

TEST_CASE("A behavior or component in a namespace is registered, and one inside a class is not")
{
    const MCodeProject Project("#pragma once\n"
                               "namespace Racing::Cars\n{\n"
                               "struct MSTRUCT() FWheelComponent\n{\n};\n"
                               "class MCar final : public MBehavior\n{\n"
                               "public:\n"
                               "    struct MSTRUCT() FInnerComponent\n    {\n    };\n"
                               "};\n"
                               "}\n");
    const FString Types = Project.ReadTypes();
    INFO(Types);
    CHECK(Types.Contains("    Types.RegisterFoundComponent<Racing::Cars::FWheelComponent>();\n"));
    CHECK(Types.Contains("    Types.RegisterFoundBehavior<Racing::Cars::MCar>();\n"));
    CHECK_FALSE(Types.Contains("FInnerComponent"));
}
#endif
