#pragma once

#include <mutex>

// Lets one thread at a time into a section of code. Prefer FScopeLock over calls to Lock
// and Unlock
class FMutex final
{
public: // Functions
    /** Constructor */
    FMutex() = default;

    FMutex(const FMutex&) = delete;
    FMutex& operator=(const FMutex&) = delete;

    /** Waits until no other thread holds the mutex, then holds it */
    void Lock() { Mutex.lock(); }

    /** Releases the mutex */
    void Unlock() { Mutex.unlock(); }

    /** Holds the mutex only when no other thread holds it. Returns true when it did */
    [[nodiscard]] bool TryLock() { return Mutex.try_lock(); }

private: // Variables
    /** The platform mutex */
    std::mutex Mutex;
};

// Holds a mutex locked for as long as the scope lasts
//
//     {
//         FScopeLock Lock(QueueMutex);
//         Queue.Add(Item);
//     }   // unlocked here
class FScopeLock final
{
public: // Functions
    /** Constructor. Locks InMutex */
    explicit FScopeLock(FMutex& InMutex)
        : Mutex(InMutex)
    {
        Mutex.Lock();
    }

    /** Unlocks the mutex */
    ~FScopeLock() { Mutex.Unlock(); }

    FScopeLock(const FScopeLock&) = delete;
    FScopeLock& operator=(const FScopeLock&) = delete;

private: // Variables
    /** The locked mutex. The code that creates the lock owns it */
    FMutex& Mutex;
};
