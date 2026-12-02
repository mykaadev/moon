#include "DeveloperTools/MLogHistory.h"

#if !ENGINE_BUILD_SHIPPING

MLogHistory::MLogHistory()
{
    FLog::AddListener(*this);
}

MLogHistory::~MLogHistory()
{
    FLog::RemoveListener(*this);
}

void MLogHistory::OnLogLine(const FLogLine& Line)
{
    const MScopeLock Lock(Mutex);
    if (Lines.Num() >= MaxLines)
    {
        Lines.RemoveAt(0);
    }
    Lines.Add(Line);
}

TArray<FLogLine> MLogHistory::GetLines() const
{
    const MScopeLock Lock(Mutex);
    return Lines;
}

void MLogHistory::Clear()
{
    const MScopeLock Lock(Mutex);
    Lines.Clear();
}

#endif
