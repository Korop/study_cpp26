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
