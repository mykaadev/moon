#include "Application/Insights/Libraries/LInsightsLinkLibrary.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Profiling/Libraries/LTraceLibrary.h"

#include <doctest/doctest.h>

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

    /** Writes the listening file as a program named Other that records Channels does in its beat Beat */
    void WriteListening(uint32 Channels, int32 Beat) const
    {
        REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Folder, "Listening"), FString::Format("Other\n{}\n{}\n", Channels, Beat)).IsOk());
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

TEST_CASE("A program is not listened to by itself, nor by a listening file that was left behind")
{
    MInsightsLinkTest Test;
    Test.Editor.bPanelDrawn = true;
    REQUIRE(LFileSystemLibrary::CreateDirectories(Test.Folder).IsOk());
    Test.WriteListening(1, 7);
    for (int32 Beat = 0; Beat < 4; ++Beat)
    {
        Test.Beat(Test.Editor, Beat * LInsightsLinkLibrary::BeatSeconds);
        CHECK_FALSE(Test.Editor.bPublishing);
    }
}

TEST_CASE("Of two programs that show Insights, each takes the channels that the other one changed and keeps its own changes")
{
    static constexpr uint32 Cpu = 1u << static_cast<uint32>(ETraceChannel::Cpu);
    static constexpr uint32 Log = 1u << static_cast<uint32>(ETraceChannel::Log);
    const bool bCpu = LTraceLibrary::IsChannelOn(ETraceChannel::Cpu);
    const bool bCounters = LTraceLibrary::IsChannelOn(ETraceChannel::Counters);
    const bool bLog = LTraceLibrary::IsChannelOn(ETraceChannel::Log);
    {
        MInsightsLinkTest Test;
        Test.WriteListening(Cpu, 1);
        Test.Beat(Test.Insights, 0.0);
        Test.WriteListening(Cpu, 2);
        Test.Beat(Test.Insights, 1.0);
        CHECK(LTraceLibrary::IsChannelOn(ETraceChannel::Cpu));
        CHECK_FALSE(LTraceLibrary::IsChannelOn(ETraceChannel::Log));

        // Switched on here, while the other one still writes what it had
        LTraceLibrary::SetChannel(ETraceChannel::Log, true);
        Test.WriteListening(Cpu, 3);
        Test.Beat(Test.Insights, 2.0);
        CHECK(LTraceLibrary::IsChannelOn(ETraceChannel::Log));
        Test.WriteListening(Log, 4);
        Test.Beat(Test.Insights, 3.0);
        CHECK_FALSE(LTraceLibrary::IsChannelOn(ETraceChannel::Cpu));
        CHECK(LTraceLibrary::IsChannelOn(ETraceChannel::Log));
    }
    LTraceLibrary::SetChannel(ETraceChannel::Cpu, bCpu);
    LTraceLibrary::SetChannel(ETraceChannel::Counters, bCounters);
    LTraceLibrary::SetChannel(ETraceChannel::Log, bLog);
}
