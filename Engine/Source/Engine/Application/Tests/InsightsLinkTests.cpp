#include "Application/Insights/Libraries/LInsightsLinkLibrary.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"

#include <doctest/doctest.h>

#if !ENGINE_BUILD_SHIPPING

// Two programs that share a folder of live files, and nothing with the programs of the person
class MInsightsLinkTest final
{
public: // Functions
    /** Constructor */
    MInsightsLinkTest()
    {
        LInsightsLinkLibrary::Start(Editor, "Editor", Folder);
        LInsightsLinkLibrary::Start(Insights, "Insights", Folder);
        Insights.bPanelDrawn = true;
    }

    ~MInsightsLinkTest()
    {
        LInsightsLinkLibrary::Stop(Editor, Jobs);
        LInsightsLinkLibrary::Stop(Insights, Jobs);
        (void)LFileSystemLibrary::DeleteDirectoryRecursively(Folder);
    }

    MInsightsLinkTest(const MInsightsLinkTest&) = delete;
    MInsightsLinkTest& operator=(const MInsightsLinkTest&) = delete;

    /** Runs the link of Data at Now, and waits for the file it writes */
    void Beat(FInsightsData& Data, double Now)
    {
        LInsightsLinkLibrary::Update(Data, Jobs, Now);
        Jobs.Wait(Data.PublishJob);
    }

    /** The programs that Data lists at Now, with what they are doing */
    [[nodiscard]] static FString GetListed(const FInsightsData& Data, double Now)
    {
        FString Listed;
        for (const FInsightsSession& Session : LInsightsLinkLibrary::GetSessions(Data, Now))
        {
            Listed += FString::Format("{}{};", Session.Name, Session.Type == EInsightsSessionType::Live ? "" : " ended");
        }
        return Listed;
    }

public: // Variables
    /** The folder of the live files */
    FString Folder = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonInsightsTest-{}", FGuid::NewGuid()));

    /** Writes the live files */
    MJobSystem Jobs = MJobSystem(1);

    /** The program that is measured */
    FInsightsData Editor;

    /** The Insights program */
    FInsightsData Insights;
};

TEST_CASE("The Insights program lists a program, whether that one shows Insights itself or not")
{
    for (const bool bPanelDrawn : {false, true})
    {
        CAPTURE(bPanelDrawn);
        MInsightsLinkTest Test;
        Test.Editor.bPanelDrawn = bPanelDrawn;
        double Now = 0.0;
        for (int32 Beat = 0; Beat < 3; ++Beat)
        {
            Test.Beat(Test.Insights, Now);
            Test.Beat(Test.Editor, Now + 0.5);
            Now += LInsightsLinkLibrary::BeatSeconds;
        }
        Test.Beat(Test.Insights, Now);
        CHECK(MInsightsLinkTest::GetListed(Test.Insights, Now) == "Editor;");
        CHECK(MInsightsLinkTest::GetListed(Test.Editor, Now) == (bPanelDrawn ? "Insights;" : ""));

        // Nobody listens any more, so the file goes
        for (int32 Beat = 0; Beat < 6; ++Beat)
        {
            Now += LInsightsLinkLibrary::BeatSeconds;
            Test.Beat(Test.Editor, Now);
        }
        CHECK_FALSE(Test.Editor.bPublishing);
    }
}
#endif
