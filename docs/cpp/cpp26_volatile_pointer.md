# C++26: `int* volatile` — Volatile Pointer

## 1. What does a volatile pointer mean?

`int* volatile p` declares a volatile pointer to a non-volatile integer. The qualifier applies to the stored address, not the pointed-to object.

| Declaration | Pointer | Pointee |
|---|---|---|
| `int* p` | Ordinary | Ordinary |
| `volatile int* p` | Ordinary | Volatile |
| `int* volatile p` | Volatile | Ordinary |
| `volatile int* volatile p` | Volatile | Volatile |
| `const int* volatile p` | Volatile | Read-only access |
| `int* const volatile p` | Const and volatile | Ordinary |

For `int value = *p;`, two operations occur:

1. Read the address stored in `p` (volatile access).
2. Read the integer at that address (ordinary access).

Evaluated volatile accesses must be preserved according to the abstract machine rules. The compiler cannot simply replace repeated volatile reads of `p` with a single cached address. The exact hardware access semantics are implementation-defined.

`volatile` does not itself change the pointer, make its accesses atomic, or guarantee that its target remains valid.

## 2. How do we read a volatile pointer?

```cpp
#include <print>
#include <type_traits>

int main()
{
    int a = 10, b = 20;
    int* volatile p = &a;

    static_assert(std::is_volatile_v<decltype(p)>);
    static_assert(std::is_same_v<decltype(*p), int&>);

    std::println("First: {}", *p); // 10
    p = &b;                        // volatile write to pointer
    std::println("Second: {}", *p); // 20

    auto snapshot = p; // one volatile read; ordinary local pointer
    static_assert(std::is_same_v<decltype(snapshot), int*>);

    p = &a;
    std::println("Current: {}, snapshot: {}", *p, *snapshot); // 10, 20
    *snapshot = 100;
    std::println("a = {}, b = {}", a, b); // 10, 100
}
```

An ordinary pointer would also work in this demonstration. It illustrates semantics, not a requirement for volatile.

### Why take a snapshot?

```cpp
// Two reads: p could change between the check and dereference.
if (p != nullptr)
    std::println("{}", *p);

// One read: check and dereference the same address.
if (auto* snapshot = p; snapshot != nullptr)
    std::println("{}", *snapshot);
```

A snapshot avoids inconsistent repeated pointer reads. It does not prevent torn reads, dangling pointers, data races or concurrent changes to the pointee. Appropriate platform guarantees or synchronization are still required.

## 3. Real-world usages

### Embedded interrupt: switching an active configuration

```cpp
struct Configuration { int frequency; int timeout; };

const Configuration normal{1000, 500};
const Configuration emergency{500, 100};
const Configuration* volatile active = &normal;

// Called by a platform-specific interrupt mechanism.
void hardwareInterruptHandler() { active = &emergency; }

void process()
{
    const auto* config = active; // snapshot selected configuration
    std::println("{} Hz, {} ms", config->frequency, config->timeout);
}
```

The interrupt changes the pointer, not the immutable configurations. Their static storage duration avoids dangling targets.

This pattern requires a suitable embedded compiler/interrupt model and indivisible pointer loads/stores. Interrupt masking or other synchronization may be required. It is not guaranteed safe by ISO C++ alone and is not a portable C++ signal-handler example.

### Hardware-controlled addresses (DMA)

A DMA controller may automatically update its current read/write address. Hardware SDKs usually expose such MMIO registers as volatile integers rather than C++ pointers, for example the RP2040 DMA address registers.

```cpp
// Illustrative 32-bit hardware register layout, not a real mapping.
struct DmaRegisters
{
    volatile std::uint32_t readAddress;
    volatile std::uint32_t writeAddress;
};
```

The concept of a volatile address is real, even when represented by an integer register. Converting a hardware address to a C++ pointer requires platform-specific address mapping, alignment, object lifetime and DMA/cache synchronization guarantees.

### `setjmp` / `longjmp`: a standard C++ use case

Modified non-volatile automatic local variables in the function containing `setjmp` have indeterminate values after `longjmp`. Volatile locals are exempt from that rule.

```cpp
#include <csetjmp>
#include <print>

int main()
{
    std::jmp_buf env;
    int a = 10, b = 20;
    int* volatile p = &a;

    if (setjmp(env) == 0)
    {
        p = &b;
        std::longjmp(env, 1);
    }

    std::println("After longjmp: {}", *p); // 20
}
```

Conceptually, restoring a saved execution context might restore old CPU register values. The volatile qualification ensures the modified pointer value remains usable under the language rules.

Prefer exceptions and RAII in modern C++. `longjmp` can cause undefined behavior if it bypasses required non-trivial destructors.

## 4. Why not use a volatile pointer between threads?

Concurrent unsynchronized reads and writes of `int* volatile` can cause a data race (undefined behavior). Use `std::atomic<int*>` instead.

```cpp
#include <atomic>
#include <print>
#include <thread>

int main()
{
    int a = 10, b = 20;
    std::atomic<int*> p{&a};

    std::jthread writer([&] { p.store(&b, std::memory_order_release); });
    std::jthread reader([&] {
        auto* snapshot = p.load(std::memory_order_acquire);
        std::println("{}", *snapshot); // 10 or 20
    });
}
```

Both targets remain alive until the threads finish. Atomic pointer access does not make the pointee atomic or manage its lifetime. For shared ownership, consider `std::atomic<std::shared_ptr<T>>`.

## 5. Cheat sheet

| Requirement | Type / mechanism |
|---|---|
| Ordinary address | `T*` |
| Fixed pointer to volatile register | `volatile T* const` |
| Externally changing pointer | `T* volatile` (platform-dependent) |
| Externally changing pointer and pointee | `volatile T* volatile` |
| Preserve modified local pointer across `longjmp` | `T* volatile` |
| Thread-safe pointer loads/stores | `std::atomic<T*>` |
| Atomic shared ownership | `std::atomic<std::shared_ptr<T>>` |

## Interview answer in ~30 seconds

> `int* volatile` qualifies the pointer itself, not the integer it points to. Volatile accesses to the stored address must be preserved. A local snapshot lets me use one address consistently, but does not guarantee atomicity or target lifetime. Practical uses include platform-specific embedded interrupt handling, hardware-controlled addresses and preserving modified local pointers across `longjmp`. For inter-thread communication, I use `std::atomic<T*>`, not a volatile pointer.

## References

- [C++ draft: cv-qualifiers](https://eel.is/c++draft/dcl.type.cv)
- [C++ draft: abstract machine](https://eel.is/c++draft/intro.abstract)
- [C++ draft: runtime support](https://eel.is/c++draft/support.runtime)
- [cppreference: longjmp](https://en.cppreference.com/w/cpp/utility/program/longjmp)
