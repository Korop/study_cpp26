
#include <charconv>
#include <expected>
#include <print>
#include <string_view>
#include <type_traits>

enum class Error
{
    invalid_number,
    division_by_zero,
    negative_value
};

using IntResult = std::expected<int, Error>;

// Convert text into an integer without throwing.
IntResult parse_int(std::string_view text)
{
    int value{};

    const auto [ptr, ec] =
        std::from_chars(text.data(), text.data() + text.size(), value);

    if (ec != std::errc{} || ptr != text.data() + text.size())
        return std::unexpected(Error::invalid_number);

    return value;
}

// Return an expected value or a typed error.
IntResult reciprocal_scaled(int value)
{
    if (value == 0)
        return std::unexpected(Error::division_by_zero);

    return 100 / value;
}

// A successful operation does not always return a value.
std::expected<void, Error> validate_nonnegative(int value)
{
    if (value < 0)
        return std::unexpected(Error::negative_value);

    return {}; // Success.
}

int main()
{
    static_assert(std::is_same_v<IntResult::value_type, int>);
    static_assert(std::is_same_v<IntResult::error_type, Error>);

    for (std::string_view text : {"4", "0", "oops", "-2"})
    {
        auto result = parse_int(text)
            // Runs only if parsing succeeds.
            .and_then(reciprocal_scaled)

            // Transform the successful integer.
            .transform([](int n) { return n + 1; })

            // Convert Error enum to int.
            .transform_error([](Error e) {
                return static_cast<int>(e);
            })

            // Invoked only if an error exists.
            .or_else([](int e) -> std::expected<int, int> {
                std::println("Handling error code: {}", e);
                return std::unexpected(e);
            });

        if (result)
            std::println("Input {} -> {}", text, *result);
        else
            std::println("Input {} -> error {}", text, result.error());
    }

    auto check = validate_nonnegative(42);
    std::println("Validation succeeded: {}", check.has_value());
}
