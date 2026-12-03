# C++ study tracker

A study path from C++11 to C++26, with C# comparisons and practice in numerical programming, embedded systems and algorithms.

## Overall progress

Coverage rose from 28 topics in the October 7 log to **35 of 61 topic groups started (57%)** on 2026-12-01. The tracker has **27 Read, 8 InProgress, 26 Pending and 0 Done**. Completion requires an independent explanation and application, followed by a successful check at least seven days later. [Full progress table](cpp_tracker_full.md#progress)

## Current focus

The October 11 lesson reached **C++20 coroutines** after type traits, concepts, ranges, `span`, threads and atomics. The current examples use `co_await` to interleave two workers and pass a result or exception from a child task to its parent. [Shared study chat](https://chatgpt.com/share/6b0ec623-65b0-83eb-9ac9-007ba3302ec3) · [Coroutine study notes](cpp/coroutines_study.md)

Next, **write a small `Generator<T>`** with `yield_value` and an iterator that resumes the coroutine. Predict when the frame is destroyed if the loop stops after the first value. Compare with the existing C++23 `std::generator` example. Modules and the three-way comparison operator (`<=>`) follow the coroutine block. [Generator example](../tasks/gcc/generator_task.cpp) · [Exercise E17](cpp_tracker_full.md#e17)

[Topics](#topics) · [Practice](#practice) · [Review routine](#review-routine) · [Study log](#study-log) · [References](#references)

## Using the tracker

- **Pending:** not started, or reading is unconfirmed.
- **Read:** read at least once; still needs practice.
- **InProgress:** currently studying or practising.
- **Done:** can explain and apply independently, and can do so again at least a week later.

**Difficulty:** 1 = small concept, 2 = routine, 3 = needs practice, 4 = subtle, 5 = advanced. Adjust these estimates as you learn.

**Rereads** counts return visits to the explanation. **Practice** counts sessions spent recalling or applying the topic; record how they went in the log. Count a session once per topic and activity, not once per question or program run. A practice count alone does not mean the topic is learned.

Counts are **tracked since 2026-09-22**. Earlier repetition counts are **Unknown**; the zeros below cover only new, logged sessions. Existing reading is preserved, while example files alone do not establish completion.

The Practice column includes ungraded work recorded from staged samples. The full tracker counts independent recall and coding attempts separately. [Repetition counters](cpp_tracker_full.md#repetitions)

<a id="topics"></a>
## Topics

Read statuses cover the material already encountered, including the existing notes. A grouped topic may still have newer details to learn. Years identify the relevant standard or later additions; older foundations are included for review.

### Core language

| Topic | Status | Difficulty | Rereads | Practice |
|---|---|---|---|---|
| <a id="c01"></a>Classes, values, `const`, virtual functions, `override` and `final` (C++11 additions) | Read | 2/5 | 0 | 0 |
| <a id="c02"></a>[Initialization, scope and member order](cpp/designated_initializers_scope_shadowing_interview.md) (C++11/20) | Read | 3/5 | 0 | 0 |
| <a id="c03"></a>[RAII and smart pointers](cpp/raii_smart_pointers_interview.md): ownership and resource lifetime (C++11/14) | Read | 3/5 | 0 | 0 |
| <a id="c04"></a>[Copy, move and special member functions](cpp/copy_move_traits_interview.md) (C++11/17) | Read | 4/5 | 0 | 0 |
| <a id="c05"></a>References, value categories and perfect forwarding (C++11) | Read | 4/5 | 0 | 0 |
| <a id="c06"></a>[Type deduction](cpp/auto_deduction.md): `auto`, `decltype` and `decltype(auto)` (C++11/14) | Read | 3/5 | 1 | 0 |
| <a id="c07"></a>Lambdas, captures and callable objects (C++11/14/17) | Read | 3/5 | 0 | 0 |
| <a id="c08"></a>[Using declarations and aliases](cpp/using_interview.md) (C++11/20 additions) | Read | 2/5 | 0 | 0 |
| <a id="c09"></a>Templates, specialization, parameter packs and non-type parameters (C++11/17/20 additions) | Read | 3/5 | 0 | 0 |
| <a id="c10"></a>Constant evaluation: `constexpr`, `consteval`, [constinit](cpp/cpp26_constinit_interview.md) (C++11/14/20/23) | Read | 3/5 | 0 | 0 |
| <a id="c11"></a>Fold expressions and `if constexpr` (C++17) | Read | 3/5 | 0 | 0 |
| <a id="c12"></a>[Class template deduction and structured bindings](cpp/cpp26_structured_bindings_and_matching.md) (C++17) | Read | 2/5 | 0 | 0 |
| <a id="c13"></a>Type traits, type transformations and SFINAE (C++11/14/17/20) | InProgress | 3/5 | 0 | 1 |

### Library and everyday C++

| Topic | Status | Difficulty | Rereads | Practice |
|---|---|---|---|---|
| <a id="c14"></a>`optional` (C++17); monadic operations still to read (C++23) | Read | 2/5 | 0 | 0 |
| <a id="c15"></a>[Variant and visit](cpp/std_variant_visit_interview.md) (C++17; member `visit` in C++26) | Read | 3/5 | 0 | 0 |
| <a id="c16"></a>Strings and `string_view` (C++17), source lifetime and slices | Read | 3/5 | 0 | 0 |
| <a id="c17"></a>Sequential containers and invalidation: vector, array, list, [deque](cpp/deque_interview.md) | Read | 3/5 | 0 | 0 |
| <a id="c18"></a>Maps, sets, hashing and container adaptors (unordered containers: C++11) | Read | 3/5 | 0 | 0 |
| <a id="c19"></a>Iterators, algorithms and complexity (filtering and sorting covered, numeric algorithms still to study) | Read | 3/5 | 0 | 0 |
| <a id="c20"></a>[Casts](cpp/casts_interview.md), object representation, alignment and undefined behaviour | Read | 4/5 | 0 | 0 |
| <a id="c21"></a>Exceptions and error handling. Unwinding and propagation covered, exception guarantees and `noexcept` (C++11) still to study. | Read | 3/5 | 0 | 0 |
| <a id="c22"></a>`span` and borrowed buffers (C++20) | Read | 3/5 | 0 | 0 |
| <a id="c23"></a>Concepts and `requires` (C++20) | InProgress | 4/5 | 0 | 1 |
| <a id="c24"></a>Ranges, views and lazy evaluation (C++20/23) | InProgress | 4/5 | 0 | 1 |
| <a id="c25"></a>Text conversion with [`from_chars`](cpp/cpp26_expected.md) (C++17). Filesystem (C++17), `format` (C++20) and `print` (C++23) still need dedicated review. | Read | 2/5 | 0 | 0 |
| <a id="c26"></a>[Coroutines and generators](cpp/yield_interview.md) (language: C++20; `generator`: C++23) | Read | 4/5 | 0 | 0 |
| <a id="c27"></a>[**Current topic** — `co_await`, suspension and frame lifetime](cpp/coroutines_study.md) (C++20). Cancellation is still open. | InProgress | 5/5 | 0 | 1 |
| <a id="c28"></a>Headers, linkage, build boundaries and modules (modules: C++20) | Pending | 3/5 | 0 | 0 |
| <a id="c29"></a>[`expected` and explicit error results](cpp/cpp26_expected.md) (C++23) | InProgress | 3/5 | 0 | 1 |
| <a id="c30"></a>Other modern APIs: `any`, attributes, comparisons, chrono/bit, `scope_exit` and callable wrappers | Pending | 3/5 | 0 | 0 |
| <a id="c31"></a>CMake, warnings, tests, debugging and sanitizers | Pending | 3/5 | 0 | 0 |

### Numerical and parallel programming

| Topic | Status | Difficulty | Rereads | Practice |
|---|---|---|---|---|
| <a id="n01"></a>Integer overflow, floating-point error and stable accumulation | Pending | 4/5 | 0 | 0 |
| <a id="n02"></a>Random numbers, sampling, RTP, variance and uncertainty (`random`: C++11) | Pending | 4/5 | 0 | 0 |
| <a id="n03"></a>Threads, mutexes, futures and coordination (C++11); [`jthread` and cancellation](cpp/cpp26_stop_token_jthread_interview.md) (C++20); [`thread_local`](cpp/thread_local_interview.md) (C++11) | InProgress | 4/5 | 0 | 1 |
| <a id="n04"></a>[Atomics and memory ordering](cpp/cpp26_atomics_memory_order_seq_cst_mutex.md) (C++11); wait/notify (C++20) | InProgress | 5/5 | 0 | 1 |
| <a id="n05"></a>Parallel algorithms, batches and reductions (C++17/20) | Pending | 4/5 | 0 | 0 |
| <a id="n06"></a>Profiling, benchmarks and scaling | Pending | 4/5 | 0 | 0 |

### Embedded programming

| Topic | Status | Difficulty | Rereads | Practice |
|---|---|---|---|---|
| <a id="b01"></a>YD-RP2040: Pico SDK, cross-compilation, flashing and C interoperability | Pending | 3/5 | 0 | 0 |
| <a id="b02"></a>[`volatile` and device-register access](cpp/cpp26_volatile.md) in a host model. GPIO, timers and nonblocking state machines on the board are still open. | InProgress | 3/5 | 0 | 1 |
| <a id="b03"></a>Interrupts, bounded buffers, DMA and PIO | Pending | 4/5 | 0 | 0 |
| <a id="b04"></a>Multicore coordination, timing budgets and RTOS basics | Pending | 5/5 | 0 | 0 |

### After the core-language reading

| Topic | Status | Difficulty | Rereads | Practice |
|---|---|---|---|---|
| <a id="a01"></a>Static polymorphism: constrained templates, policies, CRTP and explicit object parameters (C++23) | Pending | 4/5 | 0 | 0 |
| <a id="a02"></a>L1/L2/L3, locality, working sets, layout, blocking, alignment and false sharing | Pending | 4/5 | 0 | 0 |
| <a id="a03"></a>Arenas, fixed-size pools and `pmr` (C++17): lifetime, fragmentation, retained memory and exhaustion | Pending | 4/5 | 0 | 0 |
| <a id="a04"></a>Numerical accuracy, conditioning, dense/sparse storage, `mdspan` (C++23) and `linalg` (C++26) | Pending | 5/5 | 0 | 0 |
| <a id="a05"></a>Auto-vectorization and SIMD (standard library: C++26) | Pending | 4/5 | 0 | 0 |
| <a id="a06"></a>Expression templates, temporary elimination, aliasing and lifetime | Pending | 5/5 | 0 | 0 |

### C++26 additions

| Topic | Status | Difficulty | Rereads | Practice |
|---|---|---|---|---|
| <a id="x01"></a>[Static reflection](cpp/cpp26_reflection_interview.md), splicing and expansion statements | Read | 5/5 | 0 | 0 |
| <a id="x02"></a>Contracts | Pending | 3/5 | 0 | 0 |
| <a id="x03"></a>[Pack indexing and structured-binding extensions](cpp/cpp26_structured_bindings_and_matching.md) | Read | 3/5 | 0 | 0 |
| <a id="x04"></a>[Inplace vector](cpp/inplace_vector_interview.md) | Read | 3/5 | 0 | 0 |
| <a id="x05"></a>[Hive](cpp/std_hive_interview.md) | Read | 3/5 | 0 | 0 |
| <a id="x06"></a>`#embed` for binary resources | Pending | 2/5 | 0 | 0 |
| <a id="x07"></a>Execution control: senders, receivers and scheduling | Pending | 5/5 | 0 | 0 |

### Interview practice

| Topic | Status | Difficulty | Rereads | Practice |
|---|---|---|---|---|
| <a id="i01"></a>[Maximum digital sum](../tasks/max_digital_sum_task/task.md): complexity and integer arithmetic | Pending | 3/5 | 0 | 0 |
| <a id="i02"></a>Hashing, searching, two pointers, sliding windows, stacks and heaps | Pending | 3/5 | 0 | 0 |
| <a id="i03"></a>Trees, graphs, traversal and shortest paths | Pending | 4/5 | 0 | 0 |
| <a id="i04"></a>Dynamic programming, greedy algorithms and correctness arguments | Pending | 4/5 | 0 | 0 |

### Projects

| Topic | Status | Difficulty | Rereads | Practice |
|---|---|---|---|---|
| <a id="p01"></a>Slot-game maths simulator | Pending | 4/5 | 0 | 0 |
| <a id="p02"></a>YD-RP2040 demonstration | Pending | 4/5 | 0 | 0 |
| <a id="p03"></a>Modernize the convex-optimization project | Pending | 5/5 | 0 | 0 |

The [existing notes](cpp/) and [task examples](../tasks/) are available for review. Additional reading: [deque questions](cpp/deque_interview_question.md) and [reflection with type deduction](cpp/reflection_auto_decltype_interview.md).

<a id="practice"></a>
## Practice

Use one small example when a topic needs clarification. Reuse the existing tasks, explain one difference from C#, and return to the topic later without the solution in front of you.

### Next two weeks

In **week 1**, trace which coroutine resumes after the child finishes. Then build the small generator and check an empty sequence and an early loop exit. Revisit ownership or borrowed views wherever the lifetime is hard to explain.

In **week 2**, try the generator again from memory. Continue the core lessons with modules and `<=>`. For short reviews, predict how the parser handles trailing text and which member functions a `volatile` device permits.

Move unfinished topics forward at a comfortable pace. This is a starting sequence, not a deadline.

### Project direction

Work on one main project at a time:

1. **YD-RP2040:** start with the [Pico SDK](https://www.raspberrypi.com/documentation/microcontrollers/c_sdk.html), GPIO and timers. Continue with bounded buffers, interrupts and multicore coordination. Use the board's supported language and library features.
2. **Game Math Social Slot simulator:** start with fixed C# input/output cases and a correct sequential payout calculation. Then add sampling, RTP, variance and uncertainty; profile before adding parallel batches. Check overflow and document reproducibility. Identical seeds alone do not guarantee matching C# and C++ random sequences.
3. **Convex optimization:** after core reading, preserve a numerical and performance baseline and modernize one part at a time. Compare convergence, residuals, tolerances, allocation counts and timing. Use this project for the later static-polymorphism, cache, pool, SIMD and expression-template topics.

The C# simulator and old convex project remain external references until their source is supplied. Small embedded experiments can fit between project blocks. Completing the curriculum is not a prerequisite for job applications.

### C# comparisons to keep in mind

- RAII and copy/move versus `IDisposable`, `using` and reference assignment.
- `string_view`/`span` versus `ReadOnlySpan`/`Span`: ownership and lifetime rules.
- Templates and concepts versus generics and constraints.
- Ranges versus LINQ: deferred work and the lifetime of the source.
- Coroutines versus `yield return` and `async`/`await`.
- Threads, atomics and parallel algorithms versus Tasks, `Parallel` and `Interlocked`.

<a id="review-routine"></a>
## Review routine

Aim for **60–90 minutes on five days**, with one optional longer session and one day off. In a busy week, use **three 30-minute sessions**.

Start with up to **15 minutes of recall**, then spend the rest on the current topic or a small example. Try to explain the idea before rereading it.

Revisit a newly learned topic after roughly **1, 3, 7, 14, 30 and 60 days**. If it is difficult, return in 1–3 days. If a review is missed, resume at the next available session without catch-up debt.

Once a week, mix an older topic with a recent one. Once a month, rebuild a small example from memory. A short explanation or video can replace a review session.

After a session, update the counts and add a short log entry. Mark Done only after independent explanation and application, followed by another successful check at least seven days later. Hints or a copied solution mean more practice is needed. When a topic first becomes Done, save its date and counts in the log; keep that note even if the topic later returns to InProgress.

<a id="study-log"></a>
## Study log

Append a short entry after studying; add corrections as new entries so the history stays visible.

The December 1 entries give the date the evidence was reviewed. The staged examples have no recorded study dates or independent results.

| Date | Topic | What I did and how it went | Next review |
|---|---|---|---|
| 2026-10-07 | [Type deduction](#c06) | Read the [last-commit note](cpp/cpp26_decltype_value_categories_interview.md) on `decltype((x))` and value categories and the staged [expanded `auto` notes](cpp/auto_deduction.md). Counted one topic reread; independent recall has not been checked. | 2026-10-08: predict `auto` and `decltype` types without notes. |
| 2026-10-07 | [Type traits and SFINAE](#c13) | Staged [trait examples](../tasks/traits_task.cpp) using `is_constructible_v`, `enable_if_t` and a concept. Recorded one practice session; results have not been checked. | 2026-10-08: explain when substitution fails and compare the concept constraint. |
| 2026-10-07 | [Concepts and `requires`](#c23) | Staged [concept examples](../tasks/concept_task.cpp) and [constrained factory](../tasks/concept_inheritance.cpp). Recorded one practice session; results have not been checked. | 2026-10-08: write a `requires` expression from memory. |
| 2026-10-07 | [Ranges and views](#c24) | Staged [range examples](../tasks/range_task.cpp) covering lazy views and source lifetime. Recorded one practice session; results have not been checked. | 2026-10-08: explain when a returned view dangles. |
| 2026-10-07 | [Threads, `jthread`, cancellation and `thread_local`](#n03) | Read the staged [`jthread`/stop-token](cpp/cpp26_stop_token_jthread_interview.md) and [`thread_local`](cpp/thread_local_interview.md) notes; staged thread, cancellation, condition-variable and per-thread-state examples. Recorded one practice session; results have not been checked. | 2026-10-08: explain stop requests, waiting and per-thread lifetime. |
| 2026-10-07 | [Atomics and memory ordering](#n04) | Read the staged [atomics note](cpp/cpp26_atomics_memory_order_seq_cst_mutex.md) and staged a [`seq_cst`/relaxed example](../tasks/atomic_seq_task.cpp). Recorded one practice session; results have not been checked. | 2026-10-08: explain what `seq_cst` adds to atomic operations. |
| 2026-12-01 | [Core lessons](#c26) | On September 28 the discussion covered filtering before sorting and borrowing storage with `span`. October follow-ups covered lock-guard destruction, atomic loads and memory ordering. The October 11 lesson reached coroutine frames, promises and suspension. [Shared chat](https://chatgpt.com/share/6b0ec623-65b0-83eb-9ac9-007ba3302ec3) | Write the custom generator and explain when its owner destroys the frame. |
| 2026-12-01 | [Awaiting a task](#c27) | One practice entry covers the [two-worker scheduler](../tasks/coroutine_await_task.cpp), [nested task](../tasks/coroutine_nested_task.cpp), [interview example](../tasks/coroutines_interview.cpp) and [child-failure example](../tasks/coroutines_study.cpp). [Interview Q&A](cpp/coroutines_interview.md) | Trace the child’s final suspension, the parent’s resumption and who destroys each frame. |
| 2026-12-01 | [Explicit error results](#c29) | One practice entry covers full-input integer parsing, a typed error, `expected<void, E>` and a chain of `and_then`, `transform`, `transform_error` and `or_else`. The parsing rules also cover part of [text conversion](#c25). [Parser example](../tasks/expected_task.cpp) | Predict the path for `"12x"` and `"0"`, then check each prediction. |
| 2026-12-01 | [Volatile registers](#b02) | One practice entry covers a host-side register model, `const volatile` reads and cv-qualified member functions. The board exercise is still open. [Register example](../tasks/volatile_task.cpp) | Explain why a `volatile Device` can call a `const volatile` member and when a thread needs an atomic. |

A note can be as simple as: “Recalled the lifetime rule, but needed a hint for the temporary-string case.” Mention help used and link an example when useful.

For a recurring mistake, write **what I expected → the correct rule → a small example**.

Optional AI quiz prompt:

> Ask me one question at a time about [topic]. Wait for my answer before explaining. Include one code-prediction question and one C# comparison. Clearly label hints, and finish with the one thing I should practise next.

<a id="references"></a>
## References

<details>
<summary>Published usage research</summary>

These findings give context for a few topics. They do not determine study priority. Code measurements and self-reported surveys measure different things; standard adoption does not establish use of every feature in that standard.

- **Containers:** a study of 30 applications, 379 historical revisions and about 149 million C++ lines found greater use-site shares for containers, utilities and strings than for the other library categories. The category comparison uses each application's category count divided by all its standard-library uses, with latest revisions from the end of **2014**. This is historical category evidence, not a percentage of projects using a particular container. [Wu et al., 2015](https://ksiresearch.org/seke/seke15paper/seke15paper_9.pdf).
- **Templates and lambdas:** in **20 selected C/C++ projects**, templates appear in all 20, counted from the positive entries in Tables II–III; lambdas appear in 10. This is historical source-code analysis, published in **2020**. Histories include 2019; an exact common collection cutoff is not established in the inspected text. These figures do not measure concepts, CRTP or individual capture forms. [Kim and Ho, 2020](https://ksiresearch.org/seke/seke20paper/paper121.pdf).
- **Concurrency:** a study of **492 open-source concurrent applications**, about 131 million C++ lines, found thread-based constructs used more than atomic/task-based constructs, and lock-based synchronization more than the compared alternatives. Published **2016**; the accessible abstract does not establish the collection cutoff. No current feature percentage is inferred. [Wu et al., 2016](https://doi.org/10.1016/j.infsof.2016.04.004).
- **Other individual topics:** **Unknown — no suitable published measurement found** in the reviewed sources.

For separate **self-reported standard adoption**, the [JetBrains 2025 survey](https://lp.jetbrains.com/the-state-of-cpp-2025/) reports regular use of C++17 at 43%, C++20 at 34%, C++23 at 21% and C++26 at 7%. Respondents could report multiple standards; the question-specific sample size is not stated on the report page. These are regular-use answers, not permitted-use or planned-adoption figures.

The [ISO C++ 2025 survey announcement](https://isocpp.org/blog/2025/05/results-summary-2025-annual-cpp-developer-survey-lite) is also available. Its linked result tables could not be verified during preparation, so no figures from it are included.

</details>

<details>
<summary>C++ version guide and compiler support</summary>

- **C++11:** move/forwarding, smart pointers, lambdas, `auto`/`decltype`, variadic templates, `constexpr`, threads, atomics and random numbers.
- **C++14:** `make_unique`, generic lambdas, init-capture, `decltype(auto)`, variable templates and relaxed `constexpr`.
- **C++17:** folds, `if constexpr`, CTAD, structured bindings, `optional`/`variant`/`any`/`string_view`, `pmr`, filesystem and parallel algorithms.
- **C++20:** concepts, ranges, `span`, coroutines, modules, `consteval`/`constinit`, designated initializers, comparisons, bit utilities, chrono extensions, `format` and `jthread`.
- **C++23:** `expected`, `generator`, `print`, `mdspan`, more ranges operations, `if consteval`, `scope_exit`, explicit object parameters and `move_only_function`.
- **C++26:** reflection, contracts, pack/binding extensions, `inplace_vector`, `hive`, `#embed`, execution control, SIMD/linear-algebra facilities and callable wrappers such as `function_ref` and `copyable_function`.

A feature's standard version and its compiler/library availability are separate. Check [GCC support](https://gcc.gnu.org/projects/cxx-status.html) and [libc++ C++26 support](https://libcxx.llvm.org/Status/Cxx26.html) when trying an example. Embedded targets may support a smaller subset.

</details>

<details>
<summary>Notes for reviewing the existing examples</summary>

- [std_hive_task.cpp](../tasks/std_hive_task.cpp) currently contains a shared-pointer cycle example, not `hive` practice.
- [cppcore_task.cpp](../tasks/cppcore_task.cpp) includes modifying a truly const object through `const_cast`; that is undefined behaviour.
- A moved-from string is valid, but it is not guaranteed to be empty.

</details>
