
#include <coroutine>
#include <deque>
#include <exception>
#include <optional>
#include <print>
#include <stdexcept>
#include <utility>

// 1. Cooperative scheduler, single thread.
class Scheduler {
    std::deque<std::coroutine_handle<>> ready_;

public:
    void schedule(std::coroutine_handle<> h) {
        ready_.push_back(h);
    }

    struct Yield {
        Scheduler& scheduler;

        bool await_ready() const noexcept {
            return false; // Always suspend.
        }

        void await_suspend(std::coroutine_handle<> h) const {
            scheduler.schedule(h); // Queue for later resumption.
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

// 2. Coroutine return type with ownership of its frame.
template<class T>
class Task {
public:
    struct promise_type {
        std::optional<T> value;
        std::exception_ptr error;

        Task get_return_object() {
            return Task{
                std::coroutine_handle<promise_type>::from_promise(*this)
            };
        }

        std::suspend_always initial_suspend() noexcept {
            return {}; // Lazy: do not execute yet.
        }

        std::suspend_always final_suspend() noexcept {
            return {}; // Keep frame alive for result().
        }

        void return_value(T v) {
            value.emplace(std::move(v));
        }

        void unhandled_exception() noexcept {
            error = std::current_exception();
        }
    };

    using Handle = std::coroutine_handle<promise_type>;

private:
    Handle handle_;

    explicit Task(Handle h) : handle_(h) {}

public:
    Task(const Task&) = delete;
    Task& operator=(const Task&) = delete;

    Task(Task&& other) noexcept
        : handle_(std::exchange(other.handle_, {})) {}

    Task& operator=(Task&&) = delete;

    ~Task() {
        if (handle_)
            handle_.destroy();
    }

    void start(Scheduler& scheduler) {
        scheduler.schedule(handle_);
    }

    T result() const {
        if (!handle_ || !handle_.done())
            throw std::logic_error("Task is not complete");

        auto& p = handle_.promise();

        if (p.error)
            std::rethrow_exception(p.error);

        return *p.value;
    }
};

// 3. Application logic.
Task<int> process_events(
    Scheduler& scheduler,
    const char* name,
    int count)
{
    int processed = 0;

    for (int i = 1; i <= count; ++i) {
        std::println("{}: event {}", name, i);
        ++processed;

        co_await scheduler.yield();
    }

    co_return processed;
}

int main() {
    Scheduler scheduler;

    auto a = process_events(scheduler, "Worker A", 3);
    auto b = process_events(scheduler, "Worker B", 3);

    a.start(scheduler);
    b.start(scheduler);

    scheduler.run();

    std::println("A processed: {}", a.result());
    std::println("B processed: {}", b.result());
}
