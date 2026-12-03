# C++26 `volatile` — Interview Study Notes

## 1. What problem does `volatile` solve?

### Question
What does `volatile` mean in modern C++? Which problem does it solve?

### Answer
`volatile` tells the implementation that an object's value may change by means that normal program analysis cannot detect.

A volatile access therefore has special observable semantics and cannot simply be removed as an irrelevant access.

Typical use:

- memory-mapped hardware registers;
- state changed by hardware or another external agent;
- communication with a signal handler in appropriate cases.

It is **not** a thread-synchronization primitive.

```cpp
volatile int sensorValue = 10;

int a = sensorValue; // volatile read
int b = sensorValue; // another volatile read
```

The compiler cannot simply assume that the two reads must observe the same externally controlled value.

---

## 2. Main mental model

```text
const
    I cannot modify the object through this access path.

volatile
    the value may change through means the compiler cannot see.

const volatile
    I cannot modify it,
    but something external may change it.
```

Example:

```cpp
volatile std::uint32_t control;       // read/write hardware register
const volatile std::uint32_t status; // read-only from software's perspective
```

---

## 3. Why is `const volatile` useful?

### Question
Is `const volatile` contradictory?

### Answer
No. `const` and `volatile` describe different properties.

```cpp
const volatile std::uint32_t status = 0;
```

- `const` means software cannot modify `status` through this access path.
- `volatile` means its value may nevertheless change externally.

This is a natural model for a hardware status register:

```text
hardware ---> status register ---> program reads it
                ^
                |
         program cannot write
```

---

## 4. Typical hardware / MMIO usage

A real embedded system may expose device registers at fixed addresses:

```cpp
struct HardwareRegisters
{
    volatile std::uint32_t control;
    volatile std::uint32_t data;
    const volatile std::uint32_t status;
};
```

Conceptually:

```cpp
constexpr std::uintptr_t deviceAddress = 0x40010000;

auto* device =
    reinterpret_cast<HardwareRegisters*>(deviceAddress);
```

Then:

```cpp
device->control = 1;       // volatile write
auto status = device->status; // volatile read
```

The exact semantics of accesses to volatile objects are implementation-defined, which matters for real hardware targets. Always follow the compiler/platform/MCU documentation.

---

## 5. `volatile` is not `std::atomic`

### Question
Can `volatile` be used as a flag between threads?

### Wrong

```cpp
volatile bool stop = false;

// thread 1
while (!stop)
{
}

// thread 2
stop = true;
```

`volatile` does **not** provide:

- atomicity;
- happens-before relationships;
- memory ordering;
- protection from data races;
- inter-thread synchronization.

### Correct

```cpp
#include <atomic>

std::atomic<bool> stop{false};
```

Use `std::atomic`, mutexes, condition variables, latches, semaphores, etc. for concurrency.

### Interview rule

```text
volatile   -> external / hardware-visible state
std::atomic -> inter-thread communication
```

---

## 6. `volatile` member functions

### Question
What does `volatile` after a member function mean?

```cpp
class Device
{
public:
    int read() const volatile;
};
```

The cv-qualifiers after the parameter list qualify the object on which the method is called.

Useful mental model:

```text
int f()                -> this refers to Device
int f() const          -> this refers to const Device
int f() volatile       -> this refers to volatile Device
int f() const volatile -> this refers to const volatile Device
```

For example:

```cpp
class Device
{
public:
    int readVolatile() volatile
    {
        return value_;
    }

    int readConstVolatile() const volatile
    {
        return value_;
    }

private:
    int value_{};
};
```

Now:

```cpp
volatile Device device{};

device.readVolatile(); // OK
```

A non-volatile member function generally cannot be called through a volatile object.

---

## 7. Pointer qualification

These declarations mean different things:

```cpp
volatile int* p1;             // pointer to volatile int
int* volatile p2 = nullptr;   // volatile pointer to int
const volatile int* p3;       // pointer to const volatile int
```

Read declarations from the identifier outward.

For hardware access, the common form is:

```cpp
const volatile std::uint32_t* status;
```

The pointer itself is ordinary; the pointed-to object is `const volatile`.

---

## 8. Deprecated uses in modern C++

Since C++20, several historical uses of `volatile` are deprecated and remain deprecated in the current C++ draft.

Examples include:

```cpp
volatile int value = 0;

++value; // deprecated
```

Volatile-qualified by-value parameters and return types are also deprecated:

```cpp
void f(volatile int value); // deprecated volatile parameter type
volatile int g();           // deprecated volatile return type
```

Certain assignment expressions and volatile structured bindings are deprecated as well.

Do not treat `volatile` as a general-purpose "disable optimization" keyword.

Its useful modern role is intentionally narrow.

---

# Full C++26 Example

```cpp
#include <cstdint>
#include <print>
#include <type_traits>

struct HardwareRegisters
{
    // Software can read and write.
    volatile std::uint32_t control{0};

    // Software can read and write.
    volatile std::uint32_t data{0};

    // Software can read but cannot write.
    // Hardware may change it externally.
    const volatile std::uint32_t status{0x01};
};

class Device
{
public:
    explicit Device(int value)
        : value_{value}
    {
    }

    int read() const
    {
        return value_;
    }

    // Callable through a volatile Device.
    int readVolatile() volatile
    {
        return value_;
    }

    // Callable through a const volatile Device.
    int readConstVolatile() const volatile
    {
        return value_;
    }

private:
    int value_{};
};

int main()
{
    // ------------------------------------------------------------
    // 1. Basic volatile object
    // ------------------------------------------------------------

    volatile int sensorValue = 10;

    static_assert(std::is_volatile_v<decltype(sensorValue)>);

    const int firstRead = sensorValue;
    const int secondRead = sensorValue;

    std::println(
        "sensorValue reads: {}, {}",
        firstRead,
        secondRead
    );

    // ------------------------------------------------------------
    // 2. const volatile
    // ------------------------------------------------------------

    const volatile int hardwareStatus = 42;

    static_assert(
        std::is_const_v<decltype(hardwareStatus)> &&
        std::is_volatile_v<decltype(hardwareStatus)>
    );

    const int status = hardwareStatus;

    std::println("hardwareStatus: {}", status);

    // Error:
    // hardwareStatus = 100;

    // ------------------------------------------------------------
    // 3. Hardware-register model
    // ------------------------------------------------------------

    HardwareRegisters registers{};

    registers.control = 0x01; // volatile write
    registers.data = 123;     // volatile write

    const auto control = registers.control; // volatile read
    const auto data = registers.data;       // volatile read
    const auto state = registers.status;    // const volatile read

    std::println(
        "registers: control={}, data={}, status={}",
        control,
        data,
        state
    );

    // Error:
    // registers.status = 10;

    // ------------------------------------------------------------
    // 4. Normal object
    // ------------------------------------------------------------

    const Device normalDevice{100};

    std::println(
        "normal Device: {}",
        normalDevice.read()
    );

    // ------------------------------------------------------------
    // 5. volatile object
    // ------------------------------------------------------------

    volatile Device volatileDevice{200};

    const int volatileValue =
        volatileDevice.readVolatile();

    std::println(
        "volatile Device: {}",
        volatileValue
    );

    // Error:
    // volatileDevice.read();

    // ------------------------------------------------------------
    // 6. const volatile object
    // ------------------------------------------------------------

    const volatile Device hardwareDevice{300};

    const int hardwareValue =
        hardwareDevice.readConstVolatile();

    std::println(
        "const volatile Device: {}",
        hardwareValue
    );
}
```

---

# Core points to remember

1. `volatile` means the object may be affected by something the compiler cannot normally observe.
2. Volatile reads/writes cannot simply be optimized away as ordinary irrelevant accesses.
3. Its main modern use is low-level hardware/external-state access.
4. `const volatile` is useful for externally changing, software-read-only state.
5. `volatile` does **not** make an operation atomic.
6. `volatile` does **not** make shared state thread-safe.
7. Use `std::atomic` or synchronization primitives for threads.
8. A `volatile` member function can be called on a volatile object.
9. `const volatile` member functions work with const-volatile objects.
10. Several old uses of `volatile` have been deprecated since C++20.

---

# Interview answer in ~30 seconds

> `volatile` tells the C++ implementation that an object's value may change through mechanisms it cannot normally detect, so volatile accesses have observable semantics and must not simply be optimized away. Its main modern use is memory-mapped hardware or other externally controlled state. `const volatile` means my code cannot modify the value, but an external agent such as hardware may still change it. `volatile` provides neither atomicity nor inter-thread synchronization, so for communication between threads I would use `std::atomic` or another synchronization primitive.

---

# Cheat Sheet

```text
T
    ordinary object

const T
    cannot modify through this access path

volatile T
    externally observable/changeable state

const volatile T
    cannot modify through this access path,
    but external state may change

volatile != atomic
volatile != mutex
volatile != thread synchronization
```

```cpp
volatile int* p;           // pointer to volatile int
int* volatile p2;          // volatile pointer to int
const volatile int* p3;    // pointer to const volatile int
```

```cpp
void f();
void f() const;
void f() volatile;
void f() const volatile;
```

---

## References

- Current C++ draft, cv-qualifiers: https://eel.is/c++draft/dcl.type.cv
- Current C++ draft, deprecated volatile types: https://eel.is/c++draft/depr.volatile.type
- cppreference, const/volatile qualifiers: https://en.cppreference.com/w/cpp/language/cv
