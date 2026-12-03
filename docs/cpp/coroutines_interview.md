# C++20–26 Coroutines: `co_await`, `co_return`, Scheduler, Nested `Task<T>`

> Interview/study notes based on the entire discussion: from the coroutine keywords to cooperative multitasking, nested tasks, symmetric transfer, exceptions, and RAII ownership. **The core language feature is C++20**, so the runnable example uses `-std=c++23` for `std::println`; it is equally applicable when studying C++26.

## Study questions and short answers

### Q1. What are the three coroutine keywords?

| Keyword | Purpose | Rough mechanism |
|---|---|---|
| `co_await expression` | Potentially suspend, then obtain a result | Awaiter: `await_ready`, `await_suspend`, `await_resume` |
| `co_return value` | Complete a coroutine with a result | `promise.return_value(value)`; then final suspension |
| `co_return;` | Complete a void-result coroutine | `promise.return_void()`; then final suspension |
| `co_yield value` | Produce a value and suspend (generators) | `co_await promise.yield_value(value)` |

A function containing `co_await`, `co_return`, or `co_yield` is a coroutine. Ordinary `return value;` is not how a coroutine returns a result. `co_return` is *not* a request to run on a worker thread.

### Q2. Is `co_await` asynchronous execution or parallelism?

**Neither by itself.** `co_await` specifies an *awaitable protocol* and a possible suspension point. A scheduler/event loop/async I/O library decides **when** execution resumes, and on which thread. One thread can interleave many coroutines (concurrency without parallelism). A thread pool can resume them in parallel, but the pool provides the parallelism.

A coroutine can suspend without blocking its OS thread, **provided its awaiter uses a genuinely non-blocking operation**. A blocking API inside a coroutine still blocks the thread.

### Q3. What does the compiler do at `co_await expression`?

The compiler obtains an awaiter (possibly via `promise.await_transform` and/or `operator co_await`) and conceptually performs:

```cpp
if (!awaiter.await_ready()) {
    // Current coroutine is suspended BEFORE await_suspend runs.
    awaiter.await_suspend(current_handle);
    // Some other operation must arrange resumption, or transfer control now.
}
auto result = awaiter.await_resume();
```

That is **conceptual pseudocode**, not a literal expansion: the actual control flow depends on the return type of `await_suspend` and a coroutine state machine.

| Return type of `await_suspend` | Meaning |
|---|---|
| `void` | Leave current coroutine suspended; return to caller/resumer |
| `bool` | `true`: remain suspended; `false`: resume current coroutine |
| `std::coroutine_handle<>` | Transfer execution to the returned coroutine handle (**symmetric transfer**) |

If `await_ready()` is `true`, there is **no suspension** and `await_suspend()` is skipped. `await_resume()` still executes; its return value is the value of the whole `co_await` expression, and it can throw.

### Q4. Where do local variables survive suspension?

The compiler builds a **stackless coroutine frame** that stores the promise, execution state, necessary parameters, surviving locals, and active awaiters. This state usually has dynamically allocated storage, but allocation may be optimized away. It does **not** mean "each coroutine has its own OS thread or full independent stack." A `std::coroutine_handle<>` is a *non-owning handle* to this frame.

```cpp
handle.resume();   // Resume suspended coroutine.
handle.done();     // Check final-suspended state (on a valid suspended handle).
handle.destroy();  // Destroy a suspended coroutine frame; do not resume again.
```

**Warning:** `handle.destroy()` must not be called on a running coroutine, and resuming after `final_suspend()` is undefined behavior. Referenced parameters remain references: they can dangle if the referenced objects die while the coroutine is suspended.

### Q5. What is `promise_type` and why does it exist?

For `Task<int> work()`, the coroutine uses a promise type (normally `Task<int>::promise_type`). It defines how to create the return object, initial/final suspension, result storage, and exception handling:

```cpp
Task get_return_object();
std::suspend_always initial_suspend() noexcept; // Lazy start.
FinalAwaiter final_suspend() noexcept;          // Complete / resume parent.
void return_value(int);                        // Used by co_return value.
void unhandled_exception() noexcept;           // Store exception.
```

`initial_suspend() == std::suspend_always` gives **lazy** execution; `std::suspend_never` starts the body immediately (**eager**). `final_suspend()` allows an owner to collect the result and destroy the frame later. A coroutine promise is **not** `std::promise`.

### Q6. How does cooperative multitasking work with `Scheduler::yield()`?

Our FIFO scheduler stores suspended handles. `co_await scheduler.yield()` always suspends and places the current handle at the back of the queue. `scheduler.run()` resumes one handle at a time. If two tasks each process three events, the expected *interleaving* is:

```text
Worker A: event 1
Worker B: event 1
Worker A: event 2
Worker B: event 2
Worker A: event 3
Worker B: event 3
```

Application coroutine (uses the same `Scheduler` and `Task<int>` defined in the complete example below):

```cpp
Task<int> process_events(Scheduler& scheduler, const char* name, int count) {
    int processed = 0;
    for (int i = 1; i <= count; ++i) {
        std::println("{}: event {}", name, i);
        ++processed;
        co_await scheduler.yield();
    }
    co_return processed;
}
```

The `i` and `processed` values survive every suspension in the coroutine frame. The `yield()` is **not** network I/O: it merely schedules cooperative interleaving. For this particular implementation, a task must remain alive until the scheduler has drained its queue.

### Q7. How can a `Task<int>` await another `Task<int>`?

We extend the task with `operator co_await() &&` that moves ownership of the child frame into an **awaiter**:

```cpp
int score = co_await load_player_score(scheduler);
co_return score * 2;
```

Flow:

```text
main.start(parent) -> Scheduler resumes parent
parent: co_await child
    child.await_suspend(parent): store parent as continuation; return child handle
child: execute; co_await scheduler.yield() -> child queued, parent suspended
other scheduler task executes
child resumed: co_return 21 -> promise.return_value(21)
child.final_suspend(): return saved parent handle (symmetric transfer)
parent.await_resume(): return 21; destroy child frame via awaiter RAII
parent: co_return 42 -> final_suspend(); root task remains alive
main: parent.result() -> 42; root Task destructor destroys parent frame
```

The child *does not own* its parent; its `continuation` handle is non-owning. The awaiting parent/awaiter owns the child's coroutine frame in this example.

### Q8. What happens on exceptions?

The child's `promise.unhandled_exception()` captures `std::current_exception()`. `final_suspend()` resumes its waiting parent. The child's `await_resume()` then calls `std::rethrow_exception`, allowing the parent to catch it at the `co_await` expression:

```cpp
Task<int> failing_child() {
    throw std::runtime_error("Database unavailable");
    co_return 0; // Unreachable, shows a value-result coroutine.
}

Task<int> recover() {
    try {
        int value = co_await failing_child();
        co_return value;
    } catch (const std::runtime_error& e) {
        std::println("Recovered from: {}", e.what());
    }
    co_return -1;
}
```

`co_await` is not permitted **inside** a `catch` handler. Here it is inside `try`, which is valid.

### Q9. What's the C# comparison?

```csharp
async Task<int> CalculateAsync() {
    int score = await LoadScoreAsync();
    return score * 2;
}
```

```cpp
Task<int> calculate(Scheduler& scheduler) {
    int score = co_await load_player_score(scheduler);
    co_return score * 2;
}
```

Both provide compiler-managed resumable execution. The critical difference: C# supplies a standard `Task` ecosystem and runtime integration; in C++, `Task`, promises, awaiters, scheduling, continuation, ownership, and cancellation depend on the library or your implementation.

---

## Complete runnable example: single-thread scheduler + nested `Task<T>`

Save as `coroutines_interview.cpp`. Build on GCC with C++23 support for `<print>`:

```bash
g++ -std=c++23 -Wall -Wextra -Wpedantic -fsanitize=address,undefined \
    -fno-omit-frame-pointer coroutines_interview.cpp -o coroutines_interview
./coroutines_interview
```

This example is **educational**, not a thread-safe, cancelable, production I/O framework. The code uses `std::println` and includes ownership-related `static_assert` checks.

```cpp
#include <concepts>
#include <coroutine>
#include <deque>
#include <exception>
#include <optional>
#include <print>
#include <stdexcept>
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

int main() {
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
```

Expected output:

```text
[main] created lazy tasks
[parent] start
[child] start loading player score
[background] step 1
[child] resumed, returning 21
[parent] received score=21
[background] step 2
[main] parent result = 42
[main] background result = 2
```

### How the code's RAII and ownership work

- `Task` is **move-constructible**, not copyable; the root `Task` owns a `std::coroutine_handle<promise_type>` and calls `destroy()` in its destructor.
- `start()` enqueues a **non-owning** handle in the scheduler and marks the root task started. `result()` reads the completed promise value once; if execution threw, it rethrows.
- `operator co_await() &&` uses `std::exchange(handle_, {})` to **transfer frame ownership** from the temporary `Task` to the child `Awaiter`; an lvalue requires `std::move(task)`.
- `Awaiter::await_suspend(parent)` saves the parent handle in `child.promise().continuation` and **returns the child handle** to transfer execution without explicitly calling `child.resume()`.
- `FinalAwaiter::await_suspend(child)` returns the saved parent handle, or `std::noop_coroutine()` for a root task with no parent.
- `Awaiter::await_resume()` extracts the child value or rethrows its error; the awaiter destructor frees the completed child frame.
- The root tasks stay alive through `scheduler.run()`. **Destroying a started task while its handle is still queued would leave a dangling scheduler handle and cause undefined behavior.**

### Interview pitfalls and limits of this demo

| Question / trap | Correct answer |
|---|---|
| Does `co_await` create a thread? | No; it implements a possible suspend/resume point. |
| Does `co_await` always suspend? | No; `await_ready()` may return `true`. |
| Does a coroutine automatically perform non-blocking I/O? | No; a non-blocking awaiter/runtime is required. |
| Is `co_return` just ordinary `return`? | No; it calls `promise.return_value` or `return_void`, then reaches final suspension. |
| Do coroutine locals always live on the heap? | No; compiler can elide/optimize frame allocation. |
| Is `std::coroutine_handle` owning? | No; the program/library must manage frame lifetime. |
| Can you resume after `final_suspend()`? | No, that is undefined behavior. |
| Is the continuation a strong parent reference? | No; it is a non-owning handle, so lifetime rules matter. |
| Can this demo handle cancellation or arbitrary destruction? | No; it needs structured lifetime/cancellation before use in production. |
| Does the C++ language guarantee resumption on the same thread? | No; the awaiter/scheduler determines where it resumes. |

### About C++ versions

- **C++20:** core language coroutines, `<coroutine>`, `co_await`, `co_return`, `co_yield`.
- **C++23:** `std::generator` (for yielding values) and `std::println` (used in our code).
- **C++26:** sender/receiver (`std::execution`) integration and a standardized coroutine task type, `std::execution::task`, subject to standard-library implementation support. It is a separate topic from the low-level coroutine language protocol. Our homemade `Task<T>` is a learning device, **not** `std::execution::task`.

## Interview answer in ~30 seconds

> C++ coroutines are stackless, compiler-generated state machines that can suspend and resume without necessarily blocking their thread. `co_await` obtains an awaiter with `await_ready`, `await_suspend`, and `await_resume`; it does not create a thread. A coroutine has a frame, a promise, and a non-owning handle. `co_return` publishes the result through the promise. To nest coroutines, a child stores the parent's handle as a continuation, and at `final_suspend()` transfers control back to the parent; `await_resume()` delivers the result or rethrows an exception. The task library must manage scheduling, frame ownership, cancellation, and synchronization.

## Compact mental map / cheat sheet

```text
Task<T>                          owns coroutine frame (RAII)
  promise_type                   result + exception + continuation
    get_return_object()          returns Task wrapping current handle
    initial_suspend()            lazy/eager start
    return_value(x)              co_return x
    unhandled_exception()        capture exception
    final_suspend()              transfer to awaiting parent, if any
  operator co_await() &&         transfer child ownership to Awaiter
    await_ready()                skip suspension if ready
    await_suspend(parent)        store parent; transfer to child
    await_resume()               extract child result / rethrow
std::coroutine_handle           non-owning: resume(), done(), destroy()
Scheduler                         owns queue, not frames; yield() cooperatively suspends
```

### References

- [cppreference: Coroutines (C++20)](https://en.cppreference.com/w/cpp/language/coroutines)
- [cppreference: std::coroutine_handle](https://en.cppreference.com/w/cpp/coroutine/coroutine_handle)
- [cppreference: std::generator (C++23)](https://en.cppreference.com/w/cpp/coroutine/generator)
- [WG21 P3552R3: Add a Coroutine Task Type](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p3552r3.html)
