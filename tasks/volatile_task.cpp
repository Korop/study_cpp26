#include <cstdint>
#include <print>
#include <type_traits>

struct HardwareRegisters
{
    // Software can read and write.
    volatile std::uint32_t control{0};

    // Software can read and write.
    volatile std::uint32_t data{0};

    // Software can read, but cannot write.
    // Hardware may change this value externally.
    const volatile std::uint32_t status{0x01};
};

class Device
{
public:
    explicit Device(int value)
        : value_{value}
    {
    }

    // Normal const member function.
    int read() const
    {
        return value_;
    }

    // Can be called on a volatile Device.
    int readVolatile() volatile
    {
        return value_;
    }

    // Can be called on a const volatile Device.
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
    // 1. Basic volatile variable
    // ------------------------------------------------------------

    volatile int sensorValue = 10;

    // Each access is a volatile read.
    const int firstRead = sensorValue;
    const int secondRead = sensorValue;

    std::println(
        "sensorValue reads: {}, {}",
        firstRead,
        secondRead
    );

    static_assert(std::is_volatile_v<decltype(sensorValue)>);


    // ------------------------------------------------------------
    // 2. const volatile
    // ------------------------------------------------------------

    const volatile int hardwareStatus = 42;

    const int status = hardwareStatus;

    std::println("hardwareStatus: {}", status);

    // Not allowed:
    //
    // hardwareStatus = 100;
    //
    // const:
    //     this code cannot modify the object
    //
    // volatile:
    //     something external may modify it


    // ------------------------------------------------------------
    // 3. Hardware / memory-mapped-register style
    // ------------------------------------------------------------

    HardwareRegisters registers{};

    registers.control = 0x01; // volatile write
    registers.data = 123;     // volatile write

    const std::uint32_t control = registers.control; // volatile read
    const std::uint32_t data = registers.data;       // volatile read
    const std::uint32_t state = registers.status;    // const volatile read

    std::println(
        "registers: control={}, data={}, status={}",
        control,
        data,
        state
    );

    // Not allowed:
    //
    // registers.status = 10;
    //
    // status is const volatile.


    // ------------------------------------------------------------
    // 4. Normal object
    // ------------------------------------------------------------

    const Device normalDevice{100};

    std::println(
        "normal Device: {}",
        normalDevice.read()
    );

    const int volatileValueBad = normalDevice.readConstVolatile();

    // ------------------------------------------------------------
    // 5. volatile object + volatile member function
    // ------------------------------------------------------------

    volatile Device volatileDevice{200};

    const int volatileValue =
        volatileDevice.readVolatile();

    //ToDo: Why it is allowed?
    const int volatileConstValue =
        volatileDevice.readConstVolatile();
        

    std::println(
        "volatile Device: {}",
        volatileValue
    );

    // Not allowed:
    //
    // volatileDevice.read();
    //
    // read() is:
    //
    //     int read() const;
    //
    // but volatileDevice requires a function that accepts
    // a volatile-qualified *this.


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


    // ------------------------------------------------------------
    // Member-function qualification mental model
    // ------------------------------------------------------------
    //
    // int f()
    //     this ~= Device*
    //
    // int f() const
    //     this ~= const Device*
    //
    // int f() volatile
    //     this ~= volatile Device*
    //
    // int f() const volatile
    //     this ~= const volatile Device*
    //


    // ------------------------------------------------------------
    // IMPORTANT:
    //
    // volatile is NOT for thread synchronization.
    // ------------------------------------------------------------
    //
    // Wrong:
    //
    // volatile bool stop = false;
    //
    // volatile does NOT provide:
    //
    //   - atomicity
    //   - happens-before
    //   - memory ordering
    //   - thread synchronization
    //
    // For threads use:
    //
    // std::atomic<bool> stop{false};
}