#include <swampchain/swampchain.h>

#include <print>

int main()
{
    auto device = swamp::Device::create({
        .enable_validation = true,
        .message_handler = [](swamp::Severity, std::string_view msg) {
            std::println("[VALIDATION]: {}", msg);
        }
    });
    if (!device) {
        std::fprintf(stderr, "Device creation failed (error %d)\n",
                     static_cast<int>(device.error().code()));
        return 1;
    }

    swamp::Window window = device->createWindow({});
    sleep(3);
}
