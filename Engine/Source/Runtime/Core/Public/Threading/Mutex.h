#pragma once

#include <mutex>

// Lets one thread at a time into a section of code. Prefer MScopeLock over calls to Lock
// and Unlock
class MMutex final
{
public: // Functions
    /** Constructor */
    MMutex() = default;

    MMutex(const MMutex&) = delete;
    MMutex& operator=(const MMutex&) = delete;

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
//         MScopeLock Lock(QueueMutex);
//         Queue.Add(Item);
//     }   // unlocked here
class MScopeLock final
{
public: // Functions
    /** Constructor. Locks InMutex */
    explicit MScopeLock(MMutex& InMutex)
        : Mutex(InMutex)
    {
        Mutex.Lock();
    }

    /** Unlocks the mutex */
    ~MScopeLock() { Mutex.Unlock(); }

    MScopeLock(const MScopeLock&) = delete;
    MScopeLock& operator=(const MScopeLock&) = delete;

private: // Variables
    /** The locked mutex. The code that creates the lock owns it */
    MMutex& Mutex;
};
