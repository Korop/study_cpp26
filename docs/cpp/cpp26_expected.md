# `std::expected<T, E>` — C++26 Interview Study Notes

> **Timeline:** `std::expected` and its monadic operations are **C++23** features, studied here in a **C++26** context. `std::from_chars` and structured bindings arrived in **C++17**. The main runnable example requires **C++23** and `<print>` support.

## Questions covered (from this chat)

1. What is `std::expected<T, E>`? How does it differ from exceptions, `std::optional`, and Rust's `Result`?
2. How is its success/error state represented internally? Does it use heap allocations or exceptions?
3. How do `std::unexpected`, `value()`, `operator*`, `error()`, and `value_or()` work?
4. How do the monadic functions `and_then`, `transform`, `or_else`, and `transform_error` work?
5. Why do `expected<void, E>` and support for move-only `T` matter?
6. What does `const auto [ptr, ec] = std::from_chars(...)` declare? Are `ptr` and `ec` independent copies?
7. How does `std::from_chars` parse `[first, last)`, and what do its return values mean?
8. Why does `ec != std::errc{}` mean failure? Is `std::errc{}` an "OK" object?
9. Why check both `ec` and `ptr == last`? What changes in C++26?

## 1. What is `std::expected<T, E>`?

`std::expected<T, E>` represents **exactly one** of two alternatives:

- **Success:** an object of type `T`.
- **Failure:** an error object of type `E`.

```cpp
using IntResult = std::expected<int, Error>;

IntResult divide(int x, int y) {
    if (y == 0) return std::unexpected(Error::division_by_zero);
    return x / y; // implicit construction of successful expected<int, Error>
}
```

`std::unexpected(e)` marks an error unambiguously, even if `T` and `E` have the same type. `std::expected<int, int>{42}` holds success; `std::expected<int, int>{std::unexpected(42)}` holds failure.

| Mechanism | Normal missing/failure information | When useful |
|---|---|---|
| `std::optional<T>` | No value, **no typed reason** | Lookup where absence is normal |
| `std::expected<T, E>` | Value **or typed error** | Parsing, validation, recoverable I/O/API failures |
| Exceptions | Separate exception path; propagates via stack unwinding | Exceptional failures, constructor failure, APIs designed around exceptions |

For C# developers: similar to a conventional `Result<T, E>` type. For Rust developers: similar to `Result<T, E>`.

### Internal object lifetime and cost

Conceptually, an implementation contains an **overlapping storage region** for `T` or `E` plus a discriminator:

```cpp
// Illustration ONLY: not a conforming implementation.
union Storage { T value; E error; };
bool has_value;
```

- The active `T` or `E` lives **inside the `expected` object**. No separate heap allocation is intrinsically required; a stored `std::string` may itself allocate.
- Constructing success constructs `T`; constructing failure constructs `E`. Destruction calls the destructor of **the active alternative only** (RAII).
- `std::expected` is **never valueless**, although construction, copy, move, assignment, or callbacks involving `T`/`E` can still throw.
- It is **not** secretly based on `try/catch`. Normal error propagation has no exception unwinding.
- Size, padding, destructor implementation, and layout are **implementation-dependent**.
- An `expected` containing an error does **not** force a caller to inspect it; consider `[[nodiscard]]` for fallible APIs.

## 2. Access and safety

| Expression | Meaning | Wrong-state behavior |
|---|---|---|
| `if (r)` / `r.has_value()` | `true` if holding `T` | Safe |
| `*r`, `r->member` | Unchecked access to `T` | Violated precondition; UB for non-hardened implementations |
| `r.value()` | Checked access to `T` | Throws `std::bad_expected_access<E>` |
| `r.error()` | Unchecked access to `E` | Violated precondition; UB for non-hardened implementations |
| `r.value_or(fallback)` | Return value or fallback **by value** | Safe; requires appropriate copy/move |
| `r.error_or(fallback)` | Return error or fallback **by value** | Safe; requires appropriate copy/move |

**C++26 nuance:** a hardened implementation may report a contract violation for invalid `*r`/`r.error()` access. Never rely on that as a portable check. Test `has_value()` first, or call checked `value()`.

## 3. Monadic operations: composition without repeated `if` checks

| Method | Invokes callback on | Callback shape | Result |
|---|---|---|---|
| `and_then(f)` | Success `T` | `T -> expected<U, E>` | `expected<U, E>` |
| `transform(f)` | Success `T` | `T -> U` | `expected<U, E>` |
| `or_else(f)` | Error `E` | `E -> expected<T, G>` | `expected<T, G>` |
| `transform_error(f)` | Error `E` | `E -> G` | `expected<T, G>` |

Callbacks run **only for their matching state**. The other alternative is propagated, without running the callback. `and_then` does **not** wrap the returned `expected` again. Its callback must retain the current error type `E`; use `transform_error` if you want to change errors to `G`.

```cpp
// parse_int: string_view -> expected<int, Error>
// reciprocal_scaled: int -> expected<int, Error>
auto result = parse_int("4")
    .and_then(reciprocal_scaled)         // expected<int, Error>
    .transform([](int n) { return n + 1; }); // expected<int, Error>
```

`or_else` can return another error **or recover** with a successful value. `transform_error` merely maps the error representation (e.g., enum -> string).

## 4. What is `const auto [ptr, ec]`? (C++17 structured binding)

`std::from_chars` returns an aggregate:

```cpp
struct from_chars_result { // Conceptual representation of standard return type
    const char* ptr;
    std::errc ec;
};
```

Therefore:

```cpp
const auto [ptr, ec] = std::from_chars(first, last, value);
```

is conceptually a hidden `const std::from_chars_result` object with two names **bound to its members**. Not necessarily two independently copied locals:

```cpp
const auto hidden = std::from_chars(first, last, value);
// ptr denotes hidden.ptr; ec denotes hidden.ec
```

`ptr` denotes a **read-only pointer** to chars; the chars were already read-only. `ec` denotes a read-only enum member:

```cpp
static_assert(std::is_same_v<decltype(ptr), const char* const>);
static_assert(std::is_same_v<decltype(ec), const std::errc>);
```

**`auto [x, y]` vs `auto& [x, y]`:** the first introduces an owned hidden object (copying from an lvalue initializer); the second binds a hidden reference to the original lvalue. Structured binding names refer to elements/subobjects of whichever object is used. For this `from_chars` prvalue return, `const auto [...]` owns the small result object.

## 5. How `std::from_chars` works

```cpp
int value{};
const char* first = text.data();
const char* last  = first + text.size();
const auto [ptr, ec] = std::from_chars(first, last, value);
```

- Parses a **half-open character range** `[first, last)`; `last` is *one past* the final character (not necessarily a `\0` terminator).
- `value` is an **output reference**: on success it becomes the parsed number; on invalid input or overflow it remains **unchanged**.
- `ptr` points to the **first unconsumed character**, or `last` if everything was consumed.
- `ec` is a `std::errc` conversion status.
- Does not throw, does not allocate itself, is locale-independent, and does not skip leading whitespace.
- For integer conversion, **leading `+` is rejected**, leading `-` is allowed for signed targets. Bases from 2 to 36 are supported; `0x` is **not** recognized for `base == 16`.

### What does `ec != std::errc{}` mean?

`std::errc` is an **enum**, not an `std::error_code` class. `{}` value-initializes that enum to its underlying **zero** value. `std::from_chars` specifies this zero-valued state to mean **success**; there is no `std::errc::success` enumerator.

```cpp
static_assert(static_cast<int>(std::errc{}) == 0);
// ec == std::errc{}             -> conversion succeeded
// ec == std::errc::invalid_argument   -> no numeric prefix
// ec == std::errc::result_out_of_range -> numeric value exceeds target range
```

**Not the same type:** `std::error_code{}` is a class object with a zero code (and its own error category). `std::errc{}` is an enum value. Do not assume zero universally means "OK" for every enum; here it is the conversion API's documented contract.

### Why check both status and pointer?

```cpp
if (ec != std::errc{} || ptr != last)
    return std::unexpected(Error::invalid_number);
```

`ec == std::errc{}` means **a valid numeric prefix was parsed**, not necessarily that the **whole string** is numeric.

| Input | `ec` | `value` after call | `ptr` | Full integer? |
|---|---|---|---|---|
| `"123"` | Success | 123 | `last` | Yes |
| `"123abc"` | Success | 123 | `'a'` | **No** |
| `"abc"` | `invalid_argument` | Unchanged | `first` | No |
| `" 123"` | `invalid_argument` | Unchanged | `first` | No |
| `"+123"` | `invalid_argument` | Unchanged | `first` | No |
| `"2147483648"` (32-bit `int`) | `result_out_of_range` | Unchanged | `last` | No |
| `"-42"` | Success | -42 | `last` | Yes |

Don't blindly print `ptr` as a C string: it can point into non-null-terminated text, or one past the parsed range. Construct a bounded `std::string_view(ptr, last - ptr)` **when pointers refer to the same valid range**.

## 6. Other `expected` details to remember

- **`std::expected<void, E>`**: success has no payload: `return {};`; error still carries `E`. Good for validation, save, or other command-like operations.
- **Move-only success values**: `std::expected<std::unique_ptr<int>, E>` is valid. Pass an rvalue `std::move(result)` to operations that need to consume a move-only `T`.
- **References**: `std::expected<T&, E>` is not allowed. Use `std::reference_wrapper<T>` (and manage the referenced object's lifetime) or a pointer if appropriate.
- **Same success/error type**: valid (`expected<int, int>`), since `std::unexpected` distinguishes errors.
- **Exceptions are still possible**: constructors, copies/moves, user callbacks and `.value()` can throw. `expected` doesn't turn all execution into `noexcept`.

## 7. C++ versions and feature-test macros

| Feature | Standard / macro |
|---|---|
| Structured bindings | C++17 (`__cpp_structured_bindings >= 201606L`) |
| `std::from_chars` | C++17 (`__cpp_lib_to_chars >= 201611L`) |
| `constexpr` integer `from_chars` | C++23 (`__cpp_lib_constexpr_charconv >= 202207L`) |
| `std::expected<T, E>` | C++23 (`__cpp_lib_expected >= 202202L`) |
| Monadic `expected` methods | C++23 (`__cpp_lib_expected >= 202211L`) |
| `explicit operator bool()` in `from_chars_result` | C++26 (`__cpp_lib_to_chars >= 202306L`) |

```cpp
#if defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 202306L
// C++26: if (std::from_chars(first, last, value)) { ... }
// IMPORTANT: this tests only ec == std::errc{}, NOT ptr == last.
#endif
```

If a compiler has incomplete C++26 library support, use `result.ec == std::errc{}` and verify `result.ptr == last` explicitly.

## 8. Complete runnable study example (`expected_task.cpp`)

**Compile:** `g++ -std=c++23 -Wall -Wextra -Wpedantic expected_task.cpp -o expected_task`

All features used in this standalone example remain valid for C++26. The example intentionally uses portable C++23 APIs so you do not require an experimental C++26 standard library.

```cpp
#include <charconv>
#include <expected>
#include <memory>
#include <print>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>

enum class Error {
    invalid_number,
    out_of_range,
    trailing_characters,
    division_by_zero,
    negative_value
};

using IntResult = std::expected<int, Error>;

std::string_view error_name(Error e) {
    switch (e) {
        case Error::invalid_number:     return "invalid number";
        case Error::out_of_range:       return "out of range";
        case Error::trailing_characters: return "trailing characters";
        case Error::division_by_zero:   return "division by zero";
        case Error::negative_value:     return "negative value";
    }
    return "unknown";
}

// Accept only an entire decimal integer, not a numeric prefix.
[[nodiscard]] IntResult parse_int(std::string_view text) {
    if (text.empty()) return std::unexpected(Error::invalid_number);
    int value{};
    const char* last = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(text.data(), last, value);
    static_assert(std::is_same_v<decltype(ptr), const char* const>);
    static_assert(std::is_same_v<decltype(ec), const std::errc>);

    if (ec == std::errc::invalid_argument)
        return std::unexpected(Error::invalid_number);
    if (ec == std::errc::result_out_of_range)
        return std::unexpected(Error::out_of_range);
    if (ptr != last)
        return std::unexpected(Error::trailing_characters);
    return value;
}

[[nodiscard]] IntResult reciprocal_scaled(int value) {
    if (value == 0)
        return std::unexpected(Error::division_by_zero);
    return 100 / value;
}

[[nodiscard]] std::expected<void, Error> validate_nonnegative(int value) {
    if (value < 0)
        return std::unexpected(Error::negative_value);
    return {}; // Successful void state.
}

void process(std::string_view text) {
    auto result = parse_int(text)
        .and_then(reciprocal_scaled) // T -> expected<U, Error>
        .transform([](int n) { return n + 1; }) // T -> U
        .transform_error([](Error e) { return std::string{error_name(e)}; })
        .or_else([](std::string message) -> std::expected<int, std::string> {
            std::println("  error handler: {}", message);
            return std::unexpected(std::move(message));
        });

    static_assert(std::is_same_v<decltype(result), std::expected<int, std::string>>);
    if (result)
        std::println("input '{}' -> {}", text, *result);
    else
        std::println("input '{}' -> error: {}", text, result.error());
}

int main() {
    static_assert(std::is_same_v<IntResult::value_type, int>);
    static_assert(std::is_same_v<IntResult::error_type, Error>);
    static_assert(static_cast<int>(std::errc{}) == 0);

    for (std::string_view text : {"4", "0", "oops", "123abc", "-2", "2147483648"})
        process(text);

    auto bad = parse_int("oops");
    std::println("fallback: {}", bad.value_or(-1));
    try {
        (void)bad.value(); // Checked access throws std::bad_expected_access<Error>.
    } catch (const std::bad_expected_access<Error>& ex) {
        std::println("caught: {}", error_name(ex.error()));
    }

    std::println("validation: {}", validate_nonnegative(42).has_value());

    // std::expected can contain move-only types; move before consuming the value.
    std::expected<std::unique_ptr<int>, Error> owned = std::make_unique<int>(7);
    auto unwrapped = std::move(owned).transform([](std::unique_ptr<int> p) { return *p; });
    std::println("move-only value: {}", *unwrapped);
}
```

### Expected output (GCC with 32-bit `int`)

```text
input '4' -> 26
  error handler: division by zero
input '0' -> error: division by zero
  error handler: invalid number
input 'oops' -> error: invalid number
  error handler: trailing characters
input '123abc' -> error: trailing characters
input '-2' -> -49
  error handler: out of range
input '2147483648' -> error: out of range
fallback: -1
caught: invalid number
validation: true
move-only value: 7
```

## 9. Interview questions: compact answers

**Q1. Why does `std::unexpected(Error::x)` exist?**  
To explicitly construct the error alternative, including when `T` and `E` could otherwise be confused.

**Q2. Does `std::expected` allocate or catch exceptions?**  
Neither is inherent to its state machine. `T`/`E` may allocate or throw internally. The active object lives within the `expected` object and is destroyed through RAII.

**Q3. `value()` vs `*result`?**  
`value()` checks and throws `std::bad_expected_access<E>` on error; `operator*` is unchecked and requires a successful state.

**Q4. How does `std::expected` differ from `std::optional`?**  
`expected` preserves typed failure details; `optional` represents presence/absence only.

**Q5. `and_then` vs `transform`?**  
`and_then` expects a callable returning an `expected`; `transform` wraps an ordinary return value in `expected`.

**Q6. What happens to the chain when one step fails?**  
Subsequent success callbacks are skipped, and the error is propagated until a matching error handler runs.

**Q7. What is `const auto [ptr, ec]`?**  
A C++17 structured binding of the two data members of `from_chars_result`, through a hidden const result object, not simply two unrelated locals.

**Q8. Why is `std::errc{}` success?**  
It is a zero-initialized enum; `from_chars` defines that status as success. It isn't a separate success class.

**Q9. Why must we check `ptr == last`?**  
Successful conversion may parse only a prefix (`"123abc"` -> `123`), leaving trailing text.

**Q10. Does C++26 `from_chars_result::operator bool()` validate all input?**  
No. It checks only the error code. Check `ptr == last` for full-string validation.

**Q11. Can `std::expected` contain `void`, reference, or move-only `T`?**  
`void` and move-only types: yes. Reference types: no; use `reference_wrapper` or a pointer when sensible.

## Interview answer in ~30 seconds

> `std::expected<T, E>` (C++23, still used in C++26) stores either an in-place success object or an in-place typed error and is never valueless. It exposes state checks, checked and unchecked access, and monadic chaining through `and_then`, `transform`, `or_else`, and `transform_error`. For parsing, `std::from_chars` converts a pointer range without throwing and returns `{ptr, ec}`. We can unpack these using structured bindings. `std::errc{}` is the zero-valued success status; we check both `ec` and `ptr == last` because parsing a valid numeric prefix is not necessarily parsing the entire string.

## Cheat sheet

```text
expected<T,E>: success T | error E; never empty
return T            -> success
return unexpected(E)-> error
if (r)              -> success?
*r / r.error()      -> unchecked access (guard state first)
r.value()           -> checked access; throws if error
and_then            -> T -> expected<U,E>
transform           -> T -> U
or_else             -> E -> expected<T,G>
transform_error     -> E -> G
from_chars          -> parse [first,last) into output reference
result.ptr          -> first unconsumed char
result.ec           -> std::errc{} means success
Full-string parse   -> ec == std::errc{} && ptr == last
```

## References

- [`std::expected` — cppreference](https://en.cppreference.com/w/cpp/utility/expected)
- [`std::expected::and_then` — cppreference](https://en.cppreference.com/w/cpp/utility/expected/and_then)
- [`std::from_chars` — cppreference](https://en.cppreference.com/w/cpp/utility/from_chars)
- [`std::from_chars_result` — cppreference](https://en.cppreference.com/w/cpp/utility/from_chars_result)
- [Structured bindings — cppreference](https://en.cppreference.com/w/cpp/language/structured_binding)
