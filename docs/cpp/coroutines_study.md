# C++20–26 Coroutines: From `co_await` to Nested `Task<T>`

> **Study notes, not an interview question bank.** This chapter reconstructs the entire learning path: what coroutines solve, the suspension protocol, how state and lifetime work, cooperative scheduling on one thread, result delivery via `co_return`, and nested tasks with parent–child continuations. Short review questions are at the end.
>
> **Language versions:** coroutines and `<coroutine>` are **C++20**; `std::println` is **C++23**; **C++26** adds the higher-level `std::execution` ecosystem. The working example is C++23 and remains relevant when studying C++26. It does **not** require C++26 `<execution>` support.

## Learning goals

By the end, you should be able to **trace** each suspension/resumption, explain the compiler-generated frame and promise, implement a move-only awaitable `Task<T>`, compose child and parent coroutines, and identify where ownership or blocking behavior makes an implementation unsafe.

---

## 1. Why do coroutines exist?

Imagine a server performing many slow operations. A *blocking* call keeps its OS thread waiting:

```cpp
// Synchronous API: may block the current thread.
auto player = database.read_player(id);
process(player);
```

An asynchronous API can instead let the current operation suspend and let the thread do other work:

```cpp
// Conceptual API only: depends on a library-defined Task and database awaitable.
Task<void> process_player(int id) {
    Player player = co_await database.read_player_async(id);
    process(player);
    co_return;
}
```

A **coroutine** is a function whose execution can be **suspended and later resumed**. It is implemented as a compiler-generated, *stackless state machine*. Unlike a normal function, it can preserve required local state when its ordinary call stack is no longer active.

**Critical distinction:** a coroutine is **not** a thread, scheduler, event loop, or automatically non-blocking operation. Those are separate responsibilities. Putting a blocking function inside a coroutine still blocks the thread.

### Concurrency versus parallelism

```text
One thread, cooperative concurrency:
  Thread 1: [A1] [B1] [A2] [B2] [A3] [B3]

Several threads, possible parallelism:
  Thread 1: [A1] [A2] [A3]
  Thread 2: [B1] [B2] [B3]
```

- **Concurrency:** several independent operations make progress over a period; they may be interleaved.
- **Parallelism:** operations execute at the same instant on different execution resources.
- **Suspension:** the coroutine stops; the thread need not stop. Whether other work runs depends on the caller/runtime.

## 2. The three keywords

| Keyword | Role | Mechanism |
|---|---|---|
| `co_await expr` | Possibly suspend; later obtain a result | An **awaiter** with three protocol methods |
| `co_return value` | Complete a coroutine with a value | `promise.return_value(value)` |
| `co_return;` | Complete a void-result coroutine | `promise.return_void()` |
| `co_yield value` | Produce a value for a generator and suspend | Conceptually uses `co_await promise.yield_value(value)` |

A function containing one of these keywords is treated as a coroutine (subject to coroutine restrictions). A function merely returning a type named `Task<T>` is **not** automatically a coroutine.

```cpp
// Conceptual snippets: Task<T> will be defined later.
Task<int> get_answer() {
    co_return 42;         // result goes into the promise
}

Task<int> compute() {
    int x = co_await get_answer(); // await child; get await_resume() result
    co_return x * 2;
}
```

`co_return` is not a thread-scheduling operation, and `co_await` does not inherently schedule on a worker thread. `co_yield` is primarily relevant to generators; it is outside our runnable example.

## 3. `co_await`: the awaiter protocol

Consider:

```cpp
Result value = co_await operation;
```

The expression must resolve to an **awaiter** (possibly using `promise.await_transform` or `operator co_await`). The compiler conceptually performs:

```cpp
// EXPLANATORY PSEUDOCODE, not a valid literal compiler expansion.
auto awaiter = get_awaiter(operation);
if (!awaiter.await_ready()) {
    // Coroutine state is saved; current coroutine is suspended first.
    awaiter.await_suspend(current_handle);
    // Control may return to a scheduler or transfer to another coroutine.
}
Result value = awaiter.await_resume();
```

The three methods are:

```cpp
struct ExampleAwaiter {
    bool await_ready() const noexcept;
    void await_suspend(std::coroutine_handle<> current);
    Result await_resume();
};
```

### 3.1 `await_ready()`: do we need to suspend?

- `true`: skip `await_suspend()` and continue directly to `await_resume()`.
- `false`: suspend, then invoke `await_suspend(current_handle)`.

Therefore **`co_await` is a potential suspension point, not a guaranteed one**.

### 3.2 `await_suspend(handle)`: what happens to control?

The compiler passes a handle to the **currently suspended** coroutine. Return type controls the next action:

| Signature / return | Behavior |
|---|---|
| `void await_suspend(handle)` | Keep this coroutine suspended; return to caller/resumer |
| `bool await_suspend(handle)` | `true`: remain suspended; `false`: resume current coroutine |
| `coroutine_handle<> await_suspend(handle)` | Resume/transfer to the **returned coroutine** (symmetric transfer) |

An awaiter can queue the handle for later, hand it to an asynchronous I/O completion mechanism, or return a different coroutine's handle. **A handle does not schedule itself.**

### 3.3 `await_resume()`: what is the expression's value?

When execution continues, the compiler invokes `await_resume()`. Its return value (or thrown exception) is the result of the **whole** `co_await` expression:

```cpp
int score = co_await load_score();
// Equivalent intent: score receives the awaiter's await_resume() result.
```

**Study check:** when `await_ready()` is `true`, does `await_resume()` still execute? **Yes.**

> Subtlety: a coroutine is already suspended when `await_suspend()` begins. In multithreaded implementations, another thread might resume it before `await_suspend()` returns. Correct synchronization and awaiter lifetime are then essential. Our demo remains **single-threaded**.

## 4. Coroutine frame: where does state go?

```cpp
Task<void> example() {                  // conceptual Task<void>
    int counter = 10;
    co_await some_operation();          // may suspend
    std::println("{}", counter);        // must still be 10
}
```

The compiler needs to preserve state across suspension:

```text
Coroutine frame (illustrative, not literal ABI layout)
+-----------------------------------------+
| promise object                          |
| execution state / resume location       |
| function parameters                     |
| locals surviving suspension (counter)   |
| awaiter and temporaries, as required    |
+-----------------------------------------+
              ^
              |
    std::coroutine_handle<>
```

The frame is usually dynamically allocated, but the compiler may eliminate/merge its allocation when the conditions permit. **Stackless** means it does not preserve a separate full OS-style call stack for each coroutine.

`std::coroutine_handle<>` is a small **non-owning reference** to the frame:

```cpp
handle.resume();  // Continue a valid, suspended, not-final-suspended coroutine.
handle.done();    // True when valid coroutine is suspended at final_suspend.
handle.destroy(); // Destroy a suspended frame; never resume afterward.
```

Do not call `destroy()` on a running coroutine. Don't call `resume()` after completion at `final_suspend()`; that is undefined behavior. **Reference parameters remain references**: referents must outlive the suspended coroutine.

### State-machine intuition

```cpp
Task<void> work() {
    std::println("A");
    co_await first();
    std::println("B");
    co_await second();
    std::println("C");
}
```

Conceptually the compiler tracks states like `start → after first → after second → done`. The exact transformed code is compiler-defined, but the mental model explains why execution resumes **after** its last pending `co_await` rather than rerunning the whole function.

## 5. Coroutine lifecycle and `promise_type`

For a return type `Task<int>`, the compiler generally discovers `Task<int>::promise_type` using `std::coroutine_traits`. The **promise object** lives in the coroutine frame and defines how completion/result handling works; it is **not** `std::promise` or a JavaScript Promise.

A typical promise API looks like:

```cpp
struct promise_type {
    Task get_return_object();                   // returned to caller
    std::suspend_always initial_suspend() noexcept;
    FinalAwaiter final_suspend() noexcept;
    void return_value(int value);               // co_return value
    void unhandled_exception() noexcept;        // save an error
};
```

The high-level order is:

```text
Call coroutine function
  1. Create coroutine frame and promise
  2. get_return_object(): build Task wrapping handle
  3. initial_suspend()
       suspend_always => LAZY (body has not started yet)
       suspend_never  => EAGER (body starts immediately)
  4. Run body; maybe suspend/resume repeatedly via co_await
  5. co_return value -> promise.return_value(value)
  6. Destroy completed body's automatic locals
  7. final_suspend() -> possibly resume a waiting parent
  8. Frame remains until owner destroys it (if final-suspended)
```

### Why `co_return 42` is not `return 42`

For a value-returning coroutine:

```cpp
co_return 42;
```

means, conceptually:

```cpp
promise.return_value(42);
// Cleanup body locals; reach final_suspend().
```

The **caller receives a `Task<int>` object**, not the integer itself. The integer is stored in the coroutine's promise and retrieved later by `result()` or an awaiter's `await_resume()`.

**`initial_suspend` and `final_suspend` have different jobs:** initial suspension controls *when the body starts*; final suspension controls *what happens when it finishes* and how the frame stays available for result extraction/cleanup.

## 6. First practical use: cooperative multitasking

We now want two operations to process events on **one thread**:

```cpp
Task<int> process_events(Scheduler& scheduler,
                         std::string_view name, int count) {
    int processed = 0;
    for (int i = 1; i <= count; ++i) {
        std::println("{}: event {}", name, i);
        ++processed;
        co_await scheduler.yield(); // Give another coroutine a turn.
    }
    co_return processed;
}
```

`Scheduler::yield()` returns an awaiter whose `await_ready()` returns `false`; in `await_suspend(current)` it queues `current` for later resumption. `Scheduler::run()` repeatedly pops a handle and resumes it. Each task owns its `i` and `processed` state, despite sharing one OS thread.

```text
Initial ready queue: [A, B]
resume A -> print A1 -> yield -> queue [B, A]
resume B -> print B1 -> yield -> queue [A, B]
resume A -> print A2 -> yield -> queue [B, A]
...
A and B eventually co_return 3
```

Expected result:

```text
Worker A: event 1
Worker B: event 1
Worker A: event 2
Worker B: event 2
Worker A: event 3
Worker B: event 3
Results: A=3, B=3
```

**Crucial:** this is a voluntary **yield**, not network I/O. A coroutine that performs a blocking database read instead of yielding can still block the scheduler's thread. An actual asynchronous I/O awaiter has to integrate with non-blocking I/O and a completion event/callback.

## 7. Second practical use: await one `Task<T>` from another

Now the interesting problem from the conversation: our first simple `Task<int>` could store a result and be scheduled, but could **not** be awaited by another task. What must we add?

```cpp
Task<int> load_player_score(Scheduler& scheduler) {
    co_await scheduler.yield();
    co_return 21;
}

Task<int> calculate_score(Scheduler& scheduler) {
    int score = co_await load_player_score(scheduler);
    co_return score * 2;
}
```

### 7.1 Parent-child continuation

A **continuation** is the coroutine to resume after another coroutine finishes. Our child promise stores:

```cpp
std::coroutine_handle<> continuation{}; // non-owning parent handle
```

Parent awaits child:

```cpp
std::coroutine_handle<> await_suspend(
    std::coroutine_handle<> parent) noexcept {
    child.promise().continuation = parent; // remember waiting parent
    return child;                          // transfer to child
}
```

Child completes and transfers back from its *final* awaiter:

```cpp
std::coroutine_handle<> await_suspend(Handle child) const noexcept {
    auto parent = child.promise().continuation;
    return parent ? parent : std::noop_coroutine();
}
```

Returning another handle is **symmetric transfer**. It avoids explicitly nesting `child.resume()` calls in user code and allows efficient chains of nested coroutine execution.

### 7.2 How the parent receives the value

```text
Parent: co_await child
   | await_suspend(parent) -> save continuation, return child handle
   v
Child: starts; co_await scheduler.yield() -> suspend, queue child
   | (scheduler can run a background task)
   v
Child: co_return 21 -> promise.return_value(21)
   | final_suspend() -> return saved parent handle
   v
Parent: await_resume() -> read/move 21 (or rethrow error)
   | local `score` now equals 21
   v
Parent: co_return score * 2 -> 42
```

The parent does **not** have to be requeued manually. The child returns its parent handle from `final_suspend()`. The temporarily owned child frame is then destroyed by the awaiter after the result has been extracted.

### 7.3 `operator co_await() &&` and move-only ownership

Our `Task<T>` supports `co_await` on **rvalues**:

```cpp
int a = co_await make_task();         // temporary: OK

auto task = make_task();
int b = co_await std::move(task);    // explicit ownership transfer: OK
// int c = co_await task;            // not supported by this demo
```

`operator co_await() &&` uses `std::exchange(handle_, {})` to transfer ownership of the child's frame from the temporary `Task` into the awaiter. This follows the same reasoning as moving a `std::unique_ptr`: there should be **one owner** responsible for `destroy()`.

## 8. Third practical use: exception propagation

What if the child throws instead of returning a value?

```cpp
Task<int> failing_child() {
    throw std::runtime_error("Database unavailable");
    co_return 0; // unreachable, establishes this as a value coroutine
}

Task<int> recover() {
    try {
        int score = co_await failing_child();
        co_return score;
    } catch (const std::runtime_error& e) {
        std::println("[recover] {}", e.what());
    }
    co_return -1;
}
```

Flow:

1. Child throws; compiler invokes `promise.unhandled_exception()`.
2. Promise stores `std::current_exception()`.
3. Child reaches `final_suspend()` and transfers to its parent.
4. Parent's `await_resume()` calls `std::rethrow_exception()`.
5. The parent's `try/catch` catches the error **at the `co_await` expression**.

`co_await` within a `catch` block itself is not permitted, but the example's `co_await` lives inside `try`, so it is valid.

## 9. Full runnable project example

The following **single program** runs all three experiments: (1) cooperative multitasking, (2) nested parent/child continuation with an interleaved background task, and (3) exception propagation. It deliberately uses `std::println` and one-line `static_assert` checks.

**Files:** `coroutines_study.md` (this chapter), `coroutines_study.cpp` (same source below).

```bash
# GCC with C++23 <print> support (e.g. GCC 14+)
g++ -std=c++23 -Wall -Wextra -Wpedantic -O0 -g \
    -fsanitize=address,undefined -fno-omit-frame-pointer \
    coroutines_study.cpp -o coroutines_study
./coroutines_study
```

```cpp
#include <concepts>
#include <coroutine>
#include <deque>
#include <exception>
#include <optional>
#include <print>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>

// Educational single-threaded cooperative scheduler.
// Handles in the queue are non-owning: all tasks must outlive run().
class Scheduler {
    std::deque<std::coroutine_handle<>> ready_;

public:
    void schedule(std::coroutine_handle<> h) {
        ready_.push_back(h);
    }

    struct Yield {
        Scheduler& scheduler;

        bool await_ready() const noexcept { return false; }

        void await_suspend(std::coroutine_handle<> current) const {
            scheduler.schedule(current);
        }

        void await_resume() const noexcept {}
    };

    Yield yield() noexcept { return {*this}; }

    void run() {
        while (!ready_.empty()) {
            auto h = ready_.front();
            ready_.pop_front();
            if (!h.done())
                h.resume();
        }
    }
};

// Single-consumer, lazy Task<T>. This educational type is not thread-safe.
// Awaitable only as an rvalue: co_await make_task() or co_await std::move(task).
template <class T>
class Task {
public:
    struct promise_type;
    using Handle = std::coroutine_handle<promise_type>;

    struct promise_type {
        std::optional<T> value;
        std::exception_ptr error;
        std::coroutine_handle<> continuation{};

        Task get_return_object() {
            return Task{Handle::from_promise(*this)};
        }

        std::suspend_always initial_suspend() noexcept { return {}; }

        struct FinalAwaiter {
            bool await_ready() const noexcept { return false; }

            std::coroutine_handle<> await_suspend(Handle child) const noexcept {
                auto parent = child.promise().continuation;
                return parent ? parent : std::noop_coroutine();
            }

            void await_resume() const noexcept {}
        };

        FinalAwaiter final_suspend() noexcept { return {}; }

        void return_value(T result) { value.emplace(std::move(result)); }

        void unhandled_exception() noexcept {
            error = std::current_exception();
        }
    };

private:
    Handle handle_{};
    bool started_ = false;

    explicit Task(Handle h) noexcept : handle_(h) {}

public:
    Task(const Task&) = delete;
    Task& operator=(const Task&) = delete;

    Task(Task&& other) noexcept
        : handle_(std::exchange(other.handle_, {})),
          started_(std::exchange(other.started_, false)) {}

    Task& operator=(Task&&) = delete;

    ~Task() {
        if (handle_)
            handle_.destroy();
    }

    void start(Scheduler& scheduler) & {
        if (!handle_ || started_)
            throw std::logic_error("Task cannot be started twice");
        scheduler.schedule(handle_);
        started_ = true;
    }

    // Read the result only after run() completed; consumes its value.
    T result() & {
        if (!handle_ || !handle_.done())
            throw std::logic_error("Task has not completed");

        auto& p = handle_.promise();
        if (p.error)
            std::rethrow_exception(p.error);
        if (!p.value)
            throw std::logic_error("Task has no result");
        T result = std::move(*p.value);
        p.value.reset(); // result() is single-consumption.
        return result;
    }

    struct Awaiter {
        Handle child{};

        explicit Awaiter(Handle h) noexcept : child(h) {}
        Awaiter(const Awaiter&) = delete;
        Awaiter& operator=(const Awaiter&) = delete;
        Awaiter(Awaiter&& other) noexcept
            : child(std::exchange(other.child, {})) {}
        Awaiter& operator=(Awaiter&&) = delete;

        ~Awaiter() {
            if (child)
                child.destroy();
        }

        bool await_ready() const noexcept { return child.done(); }

        // Symmetric transfer: suspend parent, then resume child.
        std::coroutine_handle<> await_suspend(std::coroutine_handle<> parent) noexcept {
            child.promise().continuation = parent;
            return child;
        }

        T await_resume() {
            auto& p = child.promise();
            if (p.error)
                std::rethrow_exception(p.error);
            if (!p.value)
                throw std::logic_error("Child task has no result");
            return std::move(*p.value);
        }
    };

    // Transfer ownership to the temporary awaiter, which destroys the child.
    Awaiter operator co_await() && {
        if (!handle_ || started_)
            throw std::logic_error("Only a fresh Task may be awaited");
        return Awaiter{std::exchange(handle_, {})};
    }
};

static_assert(!std::copy_constructible<Task<int>>);
static_assert(std::move_constructible<Task<int>>);
static_assert(!std::is_copy_assignable_v<Task<int>>);

Task<int> process_events(Scheduler& scheduler, std::string_view name, int count) {
    int processed = 0;
    for (int i = 1; i <= count; ++i) {
        std::println("{}: event {}", name, i);
        ++processed;
        co_await scheduler.yield();
    }
    co_return processed;
}

Task<int> load_player_score(Scheduler& scheduler) {
    std::println("[child] start loading player score");
    co_await scheduler.yield(); // Pending operation, simulated.
    std::println("[child] resumed, returning 21");
    co_return 21;
}

Task<int> calculate_score(Scheduler& scheduler) {
    std::println("[parent] start");
    int score = co_await load_player_score(scheduler);
    std::println("[parent] received score={}", score);
    co_return score * 2;
}

Task<int> background_job(Scheduler& scheduler) {
    std::println("[background] step 1");
    co_await scheduler.yield();
    std::println("[background] step 2");
    co_return 2;
}

Task<int> failing_child() {
    throw std::runtime_error("Database unavailable");
    co_return 0; // Unreachable. Makes this a value-returning coroutine.
}

Task<int> recover() {
    try {
        int score = co_await failing_child();
        co_return score;
    } catch (const std::runtime_error& e) {
        std::println("[recover] {}", e.what());
    }
    co_return -1;
}

int main() {
    {
        std::println("=== 1. Cooperative multitasking ===");
        Scheduler scheduler;
        auto a = process_events(scheduler, "Worker A", 3);
        auto b = process_events(scheduler, "Worker B", 3);
        a.start(scheduler);
        b.start(scheduler);
        scheduler.run();
        std::println("Results: A={}, B={}", a.result(), b.result());
    }

    {
        std::println("=== 2. Parent-child continuation ===");
        Scheduler scheduler;
        auto parent = calculate_score(scheduler);
        auto background = background_job(scheduler);
        std::println("[main] created lazy tasks");
        parent.start(scheduler);
        background.start(scheduler);
        scheduler.run();
        std::println("[main] parent result = {}", parent.result());
        std::println("[main] background result = {}", background.result());
    }

    {
        std::println("=== 3. Exception propagation ===");
        Scheduler scheduler;
        auto task = recover();
        task.start(scheduler);
        scheduler.run();
        std::println("[main] recovered result = {}", task.result());
    }
}
```

### Expected output (verified with GCC 14.2 + ASan/UBSan)

```text
=== 1. Cooperative multitasking ===
Worker A: event 1
Worker B: event 1
Worker A: event 2
Worker B: event 2
Worker A: event 3
Worker B: event 3
Results: A=3, B=3
=== 2. Parent-child continuation ===
[main] created lazy tasks
[parent] start
[child] start loading player score
[background] step 1
[child] resumed, returning 21
[parent] received score=21
[background] step 2
[main] parent result = 42
[main] background result = 2
=== 3. Exception propagation ===
[recover] Database unavailable
[main] recovered result = -1
```

### Trace the actual ownership chain

| Stage | Owner of child frame | Why |
|---|---|---|
| `load_player_score()` creates a temporary `Task<int>` | Temporary `Task` | It holds the owning handle |
| `operator co_await() &&` | Child `Awaiter` | `std::exchange` empties the temporary `Task` |
| Child suspended at `scheduler.yield()` | Still child `Awaiter`, stored in suspended parent frame | Scheduler has **only** a non-owning handle |
| Child finished, parent resumes | Child `Awaiter` | `await_resume()` obtains result |
| Await expression ends | Child `Awaiter` destructor frees child frame | Calls `child.destroy()` |
| Root parent task finishes | Root `Task<int>` | Root frame remains final-suspended until its RAII destructor |

There are **two different lifetimes**: the root frame's lifetime (`Task` owner) and the nested child's lifetime (`Awaiter` owner). The continuation stored inside the child is **non-owning** and must not outlive the parent frame it refers to.

## 10. What our educational implementation does *not* handle

This is as important as the happy path:

- **Queued handle lifetime:** the scheduler stores non-owning handles. Destroying a started `Task` while its handle is in the queue leaves a dangling handle. Calling `run()` afterward would be undefined behavior.
- **Cancellation:** no safe mechanism yet to remove queued or in-flight operations and coordinate destruction.
- **Multithreading:** the scheduler is not thread-safe. Resuming a coroutine on another thread requires the awaiter/runtime to synchronize publication and lifetime correctly.
- **Multiple awaiters:** one-shot tasks; no arbitrary shared/multiple consumers.
- **`Task<void>`:** the template stores `std::optional<T>` and uses `return_value`, so a separate void specialization would be needed.
- **Real I/O:** `yield()` simulates scheduling fairness; it does not await sockets, database drivers, or disk completions.
- **Safe generic scheduler:** no work-stealing, ownership of handles, backpressure, shutdown coordination, or structured concurrency.

Don't turn this demo into a production server unchanged. The compiler-generated suspension machinery is correct; application-level lifetime and event-loop policy are still your responsibility.

## 11. Comparison with C# `async` / `await`

```csharp
// C# — uses its runtime async Task ecosystem.
async Task<int> CalculateAsync() {
    int score = await LoadScoreAsync();
    return score * 2;
}
```

```cpp
// C++ — library-defined Task<T>, custom promise/awaiter/scheduler.
Task<int> calculate_score(Scheduler& scheduler) {
    int score = co_await load_player_score(scheduler);
    co_return score * 2;
}
```

Both languages compile the source into resumable state-machine-like execution. Key contrasts:

| Concern | C# | C++ |
|---|---|---|
| Async result type | Standard `Task<T>` ecosystem | Depends on chosen library/custom `Task<T>` |
| Completion value | `return value` | `co_return value`, through promise |
| Await | `await` | `co_await` and awaiter protocol |
| Scheduling | Runtime/task scheduler/context abstractions | Awaiter + scheduler/library policy |
| Frame/object lifetime | Managed runtime model | Explicit ownership/RAII and handles |
| Thread affinity | Depends on `SynchronizationContext` etc. | Depends on awaiter/scheduler; no inherent same-thread guarantee |

Avoid assuming the C# `Task` semantics for a homemade C++ `Task<T>`. The name does not impose any standard scheduling or lifecycle behavior.

## 12. What is specifically C++26 here?

**Version map:**

- **C++20:** `co_await`, `co_return`, `co_yield`, `<coroutine>`, handles, promise and awaiter protocol.
- **C++23:** `std::generator` and `std::println`; this sample uses `std::println` only.
- **C++26:** `<execution>` senders/receivers, schedulers and the coroutine-oriented `std::execution::task<T>` (implementation availability varies). These provide higher-level async composition beyond manually writing our scheduler.

A **conceptual** C++26-style sketch:

```cpp
// Conceptual: requires the appropriate <execution> implementation and sender.
std::execution::task<int> calculate() {
    int x = co_await some_sender();
    co_return x * 2;
}
```

The new execution facilities are a **separate advanced topic**. They do not change the meaning of the core C++20 awaiter protocol used throughout this chapter.

## 13. Exercises (learn by changing the code)

1. **Predict output before running.** In `process_events`, move `co_await scheduler.yield()` *before* the print. What changes about the first iteration and the final queued resumes?
2. **Skip suspension.** Change `Yield::await_ready()` to `true`. What execution order do you expect? Why does `await_suspend()` no longer queue anything?
3. **Change lazy to eager.** Explain why blindly changing `initial_suspend()` to `std::suspend_never` would break our scheduler/start assumptions (and can produce unsafe behavior); don't modify the demo without redesigning its lifecycle.
4. **Try nested immediate completion.** Remove the child's `scheduler.yield()`. Trace `parent.await_suspend → child.co_return → child.final_suspend → parent.await_resume`.
5. **Trace exceptions.** Remove the `catch` in `recover()`. Where does the stored exception end up, and when does `main` observe it?
6. **Ownership audit.** On paper, mark every `std::coroutine_handle` as *owning* or *non-owning*. Why must `Scheduler::run()` finish before root task destructors?

## 14. Review questions and concise answers

**Q: Does `co_await` always suspend?** No. `await_ready()` can return `true`.

**Q: Does it start another thread?** No. Scheduling and thread placement are external to the language keyword.

**Q: Where are `processed` and `i` during suspension?** In storage maintained for the coroutine frame, as necessary to resume.

**Q: Why is `initial_suspend()` usually `suspend_always` in our demo?** To create a lazy task that starts only when our scheduler resumes it.

**Q: What exactly does `co_return value` do?** Calls `promise.return_value(value)`, destroys body locals, then reaches `final_suspend()`.

**Q: Why `operator co_await() &&`?** The awaited temporary/moved task transfers sole frame ownership into the awaiter.

**Q: How does the parent continue?** The child `FinalAwaiter` returns its stored continuation handle from `await_suspend()`.

**Q: Who destroys the child frame?** The parent's awaiter, after extracting the child result.

**Q: Can a coroutine be resumed after `final_suspend()`?** No; undefined behavior.

**Q: Does our `yield()` perform asynchronous I/O?** No. It only puts a coroutine back in a single-thread queue.

### Compact mental map

```text
Coroutine function -> compiler-generated coroutine frame
  frame = promise + state + surviving locals/parameters + awaiters
  Task<T> owns root frame -> destructor calls handle.destroy()

initial_suspend() -> lazy/eager body start
co_await operation:
  obtain awaiter -> await_ready()
       | ready=true  -> await_resume()
       | ready=false -> suspend -> await_suspend(handle)
                             | void/bool => suspend or resume current
                             | handle    => symmetric transfer
  resume -> await_resume() -> value or exception

co_return x -> promise.return_value(x) -> final_suspend()
nested child -> final_suspend returns parent continuation handle
awaiting parent -> await_resume reads child result -> awaiter destroys child
```

### Interview summary (~30 seconds)

> A C++ coroutine is a stackless, compiler-generated state machine. `co_await` uses an awaiter to potentially suspend execution, while `co_return` publishes a result through the promise. The frame preserves state and is accessed by a non-owning `std::coroutine_handle`. A scheduler or I/O runtime arranges resumption; coroutines themselves are not threads. Nested tasks save the parent's handle as a continuation and transfer back at `final_suspend`, with `await_resume` extracting the result or propagating an exception. The task library must manage ownership and cancellation safely.

## References

- [cppreference — Coroutines (C++20)](https://en.cppreference.com/w/cpp/language/coroutines)
- [cppreference — `std::coroutine_handle`](https://en.cppreference.com/w/cpp/coroutine/coroutine_handle)
- [cppreference — `std::generator` (C++23)](https://en.cppreference.com/w/cpp/coroutine/generator)
- [C++ working draft — execution task](https://eel.is/c++draft/exec.task)
- [WG21 P3552R3 — Add a Coroutine Task Type](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p3552r3.html)
