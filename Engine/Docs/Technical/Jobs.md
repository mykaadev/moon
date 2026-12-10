# Jobs

The job system splits work over worker threads: loading, decoding and the physics' inner work run on it while the game thread goes on. Gameplay itself stays on one thread.

## An example

```cpp
MJobSystem& Jobs = Application.GetJobs();
const FJobHandle Job = Jobs.Start(Images.Num(), 1, [&Images](int32 Begin, int32 End, int32 WorkerIndex)
{
    for (int32 Index = Begin; Index < End; ++Index)
    {
        Decode(Images[Index]);
    }
});
DoOtherWork();
Jobs.Wait(Job);
```

`Start` takes the number of items, the smallest batch worth sending to another thread, and the work for one range of items. `ParallelFor` is `Start` then `Wait`; `IsDone` asks without waiting.

## How it works

The application makes one job system as it starts, with a worker thread for every core but one, at most 8. With no workers, on one core, every job runs at once on the thread that starts it.

```
Start(100 items) with 3 workers: 4 threads × about 4 batches = batches of 7

        the queue, oldest first, behind one lock
        ┌──────────────────────────────────────────────┐
        │ A0  A1  A2  …  A14 │ B0  B1  …                │
        └──────────────────────────────────────────────┘
          ▲       ▲       ▲             ▲
      worker 1 worker 2 worker 3   the thread in Wait(A): A's batches first
```

`Start` cuts the items into about four batches per thread, so a thread done early finds more, and queues them; workers take batches oldest first. Each batch gets the number of the thread running it, 0 for any thread that is not a worker and 1 to the worker count for workers, so work can keep a slot per thread with no lock.

A wait never sleeps:

| Call | While its job is not done |
| --- | --- |
| `Wait(Job)` | runs its own job's batches first, then any other job's; spins when the workers hold what is left |
| `WaitOwn(Job)` | runs only its own job's batches; the asset loader uses it when a model must be ready now, so the game thread never picks up someone else's long decode |

`StartTask(Task, Handles)` starts one task and keeps its handle in `Handles` until the caller empties them; the physics hands Box2D's and Box3D's step tasks to it.

What runs on it: each model's read, parse and image decode (one job per model), a terrain's chunks and the collision made for new meshes, the 2D and 3D physics' own tasks inside each step, the BC7 encode of `asset.cook`, and the writing of a live Insights session to its file.

| The job system | |
| --- | --- |
| What it buys | the game thread does not wait for disks or decoders; the physics step uses every core; a thread that waits does work instead of sleeping |
| The catch | one queue behind one lock suits tens of batches a frame, not thousands of tiny ones; batches run oldest first, with no priority, so a long load ahead in the queue keeps a physics batch off the workers (the waiting thread still runs it); a `Wait` may pick up another job's long batch; a wait with nothing left to take spins, keeping its core busy |
| How to see it | Insights' timeline has a track per thread: the work on the workers shows as zones on their tracks (`Gltf.Load`, `Gltf.LoadImages`, `Images.MakeMips`, `Assets.ReadCooked`, `Terrain.Build`); no counter counts batches yet |

## Next

[Core Types](CoreTypes.md) has the locks and atomics that work shared between threads uses; [Guide 10](../Guides/10-TestingAndProfiling.md) reads the worker tracks in Insights.
