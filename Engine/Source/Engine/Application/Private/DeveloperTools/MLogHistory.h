#pragma once

#include "CoreMinimal.h"
#include "Logging/Library/FLog.h"
#include "Threading/MMutex.h"

#if !ENGINE_BUILD_SHIPPING

// The newest log lines, kept for the Output Log panel. Lines may come from any thread; the
// history locks around every change and hands out copies
class MLogHistory final : public ILogListener
{
public: // Functions
    /** Starts listening to the log */
    MLogHistory();

    /** Stops listening */
    ~MLogHistory() override;

    MLogHistory(const MLogHistory&) = delete;
    MLogHistory& operator=(const MLogHistory&) = delete;

    //~ Begin ILogListener
    void OnLogLine(const FLogLine& Line) override;
    //~ End ILogListener

    /** A copy of the kept lines, oldest first */
    [[nodiscard]] TArray<FLogLine> GetLines() const;

    /** Forgets every kept line */
    void Clear();

private: // Variables
    /** The most lines kept; the oldest go first */
    static constexpr int32 MaxLines = 2000;

    /** Guards Lines */
    mutable MMutex Mutex;

    /** The kept lines, oldest first */
    TArray<FLogLine> Lines;
};

#endif
