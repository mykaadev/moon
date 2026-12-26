#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Misc/Types/FCommandLine.h"
#include "Platform/Libraries/LPlatformPathsLibrary.h"
#include "Platform/Objects/MProcess.h"

#include <doctest/doctest.h>

#if defined(_WIN32)
    #include <windows.h>

    #include <tlhelp32.h>

// A cmd.exe of this test with a ping that would run for half a minute, which never outlives this object
class MPingInShell final
{
public: // Functions
    /** Constructor. Starts both and waits until ping runs */
    MPingInShell()
    {
        FProcessDesc Desc;
        Desc.Arguments = {"cmd.exe", "/c", "ping", "-n", "30", "127.0.0.1", ">nul"};
        TResult<TUniquePtr<MProcess>> Started = MProcess::Create(Desc);
        REQUIRE(Started.IsOk());
        Shell = Started.StealValue();

        const uint64 Start = LSystemLibrary::GetMonotonicNanoseconds();
        while (Ping == nullptr && LSystemLibrary::GetSecondsSince(Start) < 10.0)
        {
            LSystemLibrary::Sleep(0.02);
            Ping = FindPing();
        }
    }

    /** Stops both when they still run; a cmd.exe that is no longer tracked ends with its ping */
    ~MPingInShell()
    {
        if (Shell.IsValid())
        {
            Shell->Kill();
        }
        if (Ping != nullptr)
        {
            TerminateProcess(Ping, 1);
            CloseHandle(Ping);
        }
    }

    MPingInShell(const MPingInShell&) = delete;
    MPingInShell& operator=(const MPingInShell&) = delete;

    /** The shell */
    [[nodiscard]] MProcess& GetShell() const { return *Shell; }

    /** Destroys the object that tracks the shell */
    void StopTrackingShell() { Shell.Reset(); }

    /** True when ping ran */
    [[nodiscard]] bool HasStarted() const { return Ping != nullptr; }

    /** True when ping ends within Seconds */
    [[nodiscard]] bool EndsWithin(double Seconds) const
    {
        return WaitForSingleObject(Ping, static_cast<DWORD>(Seconds * 1000.0)) == WAIT_OBJECT_0;
    }

private:
    /** Opens the ping whose parent is a child of this program; null when there is none */
    [[nodiscard]] static HANDLE FindPing()
    {
        const HANDLE Snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (Snapshot == INVALID_HANDLE_VALUE)
        {
            return nullptr;
        }
        TMap<uint32, uint32> Parents;
        TArray<uint32> Pings;
        PROCESSENTRY32W Entry;
        Entry.dwSize = sizeof(Entry);
        for (BOOL bFound = Process32FirstW(Snapshot, &Entry); bFound; bFound = Process32NextW(Snapshot, &Entry))
        {
            Parents.Add(static_cast<uint32>(Entry.th32ProcessID), static_cast<uint32>(Entry.th32ParentProcessID));
            if (_wcsicmp(Entry.szExeFile, L"ping.exe") == 0)
            {
                Pings.Add(static_cast<uint32>(Entry.th32ProcessID));
            }
        }
        CloseHandle(Snapshot);

        for (const uint32 Id : Pings)
        {
            const uint32* const Grandparent = Parents.Find(*Parents.Find(Id));
            if (Grandparent != nullptr && *Grandparent == static_cast<uint32>(GetCurrentProcessId()))
            {
                return OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, Id);
            }
        }
        return nullptr;
    }

private: // Variables
    /** The shell, while it is tracked */
    TUniquePtr<MProcess> Shell;

    /** The system's handle of ping */
    HANDLE Ping = nullptr;
};

TEST_CASE("A program reads its arguments with every letter")
{
    static constexpr const char* Folder = "C:/Users/Jos\xC3\xA9/\xD0\x96\xE2\x82\xAC";
    const FCommandLine Own = FCommandLine::FromMain(0, nullptr);
    if (const TOptional<FString> Given = Own.GetValue("Folder"))
    {
        // This is the program that the test starts below
        CHECK(*Given == Folder);
        CHECK(Own.GetWords() == TArray<FString>{"say \"a b\"", ""});
        return;
    }

    FProcessDesc Desc;
    Desc.Arguments = {LPlatformPathsLibrary::GetExecutablePath(), "-test-case=A program reads its arguments with every letter", FString::Format("-Folder={}", Folder),
        "say \"a b\"", ""};
    const TResult<TUniquePtr<MProcess>> Started = MProcess::Create(Desc);
    REQUIRE(Started.IsOk());
    FString Output;
    const uint64 Start = LSystemLibrary::GetMonotonicNanoseconds();
    while (!Started.GetValue()->GetExitCode().IsSet() && LSystemLibrary::GetSecondsSince(Start) < 30.0)
    {
        Output.Append(Started.GetValue()->ReadOutput());
        LSystemLibrary::Sleep(0.01);
    }
    Output.Append(Started.GetValue()->ReadOutput());
    INFO(Output.GetCStr());
    CHECK(Started.GetValue()->GetExitCode() == 0);
}

TEST_CASE("Killing a program stops the programs it started")
{
    const MPingInShell Running;
    REQUIRE(Running.HasStarted());
    CHECK_FALSE(Running.GetShell().GetExitCode().IsSet());

    Running.GetShell().Kill();
    CHECK(Running.EndsWithin(5.0));
    const uint64 Start = LSystemLibrary::GetMonotonicNanoseconds();
    while (!Running.GetShell().GetExitCode().IsSet() && LSystemLibrary::GetSecondsSince(Start) < 5.0)
    {
        LSystemLibrary::Sleep(0.02);
    }
    CHECK(Running.GetShell().GetExitCode().IsSet());
}

TEST_CASE("A program and those it started run on when nothing tracks them")
{
    MPingInShell Running;
    REQUIRE(Running.HasStarted());
    Running.StopTrackingShell();
    CHECK_FALSE(Running.EndsWithin(0.5));
}
#endif
