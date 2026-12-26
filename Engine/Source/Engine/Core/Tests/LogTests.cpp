#include "Core/Logging/Libraries/LLogLibrary.h"

#include <doctest/doctest.h>

// Keeps every line it receives
class FRecordingLogListener final : public ILogListener
{
public: // Functions
    //~ Begin ILogListener
    void OnLogLine(const FLogLine& Line) override { Lines.Add(Line); }
    //~ End ILogListener

public: // Variables
    /** The received lines, oldest first */
    TArray<FLogLine> Lines;
};

TEST_CASE("A log listener receives each written line until it is removed")
{
    static constexpr FLogCategory LogListenerTest = FLogCategory("ListenerTest");
    FRecordingLogListener Listener;

    LLogLibrary::AddListener(Listener);
    LLogLibrary::Warning(LogListenerTest, "Health is {}.", 10);
    LLogLibrary::Verbose(LogListenerTest, "Below the minimum level, so never written.");
    LLogLibrary::RemoveListener(Listener);
    LLogLibrary::Info(LogListenerTest, "Written after the listener was removed.");

    REQUIRE(Listener.Lines.Num() == 1);
    CHECK(Listener.Lines[0].Level == ELogLevel::Warning);
    CHECK(Listener.Lines[0].Category == "ListenerTest");
    CHECK(Listener.Lines[0].Message == "Health is 10.");
}
