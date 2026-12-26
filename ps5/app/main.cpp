// Native startup follows the platform contract used by the working PS5 ports.
#include "native/platform.h"
#include "../module/game_module.h"
#include <SDL3/SDL.h>
#include <rex/cvar.h>
#include <rex/chrono/clock.h>
#include <time.h>
#include <rex/thread/fiber.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <cstdint>
#include <rex/rex_app.h>
#include <rex/ui/windowed_app_context_sdl.h>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <memory>
#include <string>
#include <sys/stat.h>

extern "C" void ps5_input_initialize();
extern "C" void ps5_input_shutdown();
extern "C" void catchReturnFromMain(int);
extern "C" [[noreturn]] void __wrap_exit(int status) {
    catchReturnFromMain(status);
    for (;;) {}
}
extern "C" [[noreturn]] void __wrap__Exit(int status) { __wrap_exit(status); }
extern "C" [[noreturn]] void __wrap__exit(int status) { __wrap_exit(status); }
extern "C" [[noreturn]] void __wrap_abort() {
    say("Naruto fatal error; inspect the runtime log");
    __wrap_exit(1);
}

class BrokenBondApp final : public rex::ReXApp {
public:
    explicit BrokenBondApp(rex::ui::WindowedAppContext& context)
        : rex::ReXApp(context, "broken_bond", broken_bond_module::MainImage()) {}
    void OnConfigurePaths(rex::PathConfig& paths) override {
        paths.game_data_root = "/app0/game";
        paths.user_data_root = "/app0/user";
        paths.cache_root = "/app0/user/cache";
        paths.metadata_root = "/app0/metadata";
        // Shipped with the app (replaced on update); saves and caches stay in user/.
        paths.config_path = "/app0/broken_bond.toml";
        paths.update_data_root.clear();
    }
};

struct FiberCheck {
    rex::thread::Fiber* parent;
    int step;
};

static void check_fiber_entry(void* arg) {
    auto* check = static_cast<FiberCheck*>(arg);
    for (int i = 1; i <= 3; i++) {
        check->step = i;
        rex::thread::Fiber::SwitchTo(check->parent);
    }
    std::abort();
}

static bool check_fibers() {
    startup_checkpoint("TBB 07: before ConvertCurrentThread");
    auto* parent = rex::thread::Fiber::ConvertCurrentThread();
    startup_checkpoint("TBB 08: after ConvertCurrentThread");
    if (!parent) return false;
    FiberCheck check{parent, 0};
    startup_checkpoint("TBB 09: before Fiber::Create");
    auto* child = rex::thread::Fiber::Create(256 * 1024, check_fiber_entry, &check);
    startup_checkpoint("TBB 10: after Fiber::Create");
    if (!child) {
        parent->Destroy();
        return false;
    }
    bool passed = true;
    for (int i = 1; i <= 3; i++) {
        startup_checkpoint("TBB 11: before Fiber::SwitchTo");
        rex::thread::Fiber::SwitchTo(child);
        startup_checkpoint("TBB 12: after Fiber::SwitchTo");
        if (check.step != i) passed = false;
    }
    startup_checkpoint("TBB 13: before fiber cleanup");
    child->Destroy();
    parent->Destroy();
    say("native fiber round-trip check: %s", passed ? "passed" : "failed");
    return passed;
}

// Isolated backend regression probe. No guest address or game data is used.
static bool check_memory_backend() {
    using namespace rex::memory;
    constexpr size_t block = 64 * 1024;
    constexpr size_t bytes = 3 * block;
    constexpr size_t words = block / sizeof(uint32_t);
    startup_checkpoint("VM selftest: begin");
    auto handle = CreateFileMappingHandle({}, bytes, PageAccess::kNoAccess, false);
    if (handle == kFileMappingHandleInvalid) {
        startup_checkpoint("VM selftest: FAIL create mapping");
        return false;
    }
    struct MappingGuard {
        FileMappingHandle handle;
        ~MappingGuard() { CloseFileMappingHandle(handle, {}); }
    } guard{handle};
    auto* a = static_cast<unsigned char*>(
        MapFileView(handle, nullptr, bytes, PageAccess::kNoAccess, 0));
    auto* b = static_cast<unsigned char*>(
        MapFileView(handle, nullptr, bytes, PageAccess::kNoAccess, 0));
    if (!a || !b || a == b) {
        startup_checkpoint("VM selftest: FAIL reserve two views");
        return false;
    }
    auto pattern = [](size_t index, size_t word) -> uint32_t {
        return 0x71B3A501u ^ (uint32_t(index + 1) * 0x01010101u) ^ uint32_t(word);
    };
    for (size_t i = 0; i < 3; ++i) {
        startup_checkpoint("VM selftest: before commit");
        if (AllocFixed(a + i * block, block, AllocationType::kCommit,
                       PageAccess::kReadWrite) != a + i * block ||
            AllocFixed(b + i * block, block, AllocationType::kCommit,
                       PageAccess::kReadWrite) != b + i * block) {
            startup_checkpoint("VM selftest: FAIL commit");
            return false;
        }
        // Volatile access forces real writes and reads across both views.
        auto* write = reinterpret_cast<volatile uint32_t*>(a + i * block);
        for (size_t j = 0; j < words; ++j) write[j] = pattern(i, j);
        // Ensure newly committed blocks do not alias or erase older ones.
        for (size_t k = 0; k <= i; ++k) {
            auto* primary = reinterpret_cast<volatile uint32_t*>(a + k * block);
            auto* alias = reinterpret_cast<volatile uint32_t*>(b + k * block);
            for (size_t j = 0; j < words; ++j) {
                if (primary[j] != pattern(k, j) || alias[j] != pattern(k, j)) {
                    startup_checkpoint("VM selftest: FAIL write persistence or alias");
                    return false;
                }
            }
        }
        startup_checkpoint("VM selftest: block verified");
    }
    startup_checkpoint("VM selftest: PASS");
    return true;
}

int main() {
    startup_checkpoint("TBB 00: main entry (diagnostic build)");
    platform_init("Naruto: The Broken Bond");
    startup_checkpoint("TBB 06: before fiber check");
    if (!check_fibers()) return 1;
    startup_checkpoint("TBB 14: fiber check passed");
    if (!check_memory_backend()) return 1;
    // The game code is a private module prepared by the desktop setup; load it
    // before anything else, as static initialization would have run.
    {
        std::string error;
        startup_checkpoint("TBB 15: before module load");
        if (!broken_bond_module::Load(broken_bond_module::kPath, error)) {
            say("Naruto game module not loaded: %s", error.c_str());
            return 1;
        }
    }
    startup_checkpoint("TBB 16: module loaded; before clock check");
    timespec clock_resolution{};
    clock_getres(CLOCK_MONOTONIC, &clock_resolution);
    const auto tick_start = rex::chrono::Clock::host_tick_count_platform();
    const timespec clock_check_delay{0, 100000000};
    nanosleep(&clock_check_delay, nullptr);
    const auto tick_elapsed = rex::chrono::Clock::host_tick_count_platform() - tick_start;
    const auto tick_frequency = rex::chrono::Clock::host_tick_frequency_platform();
    startup_checkpoint("TBB 17: clock calls completed");
    say("clock check: resolution=%ld ns frequency=%llu elapsed=%.6f seconds",
        clock_resolution.tv_nsec, static_cast<unsigned long long>(tick_frequency),
        double(tick_elapsed) / double(tick_frequency));
    mkdir("/app0/user", 0777);
    mkdir("/app0/user/cache", 0777);
    // Prepare the full persistent shader path before the GPU worker starts.
    // Avoid recursive directory creation during shader storage initialization.
    mkdir("/app0/user/cache/shaders", 0777);
    mkdir("/app0/user/cache/shaders/shareable", 0777);
    startup_checkpoint("TBB 18: before SDL environment");
    SDL_Environment* environment = SDL_GetEnvironment();
    SDL_SetEnvironmentVariable(environment, "SDL_VIDEODRIVER", "dummy", true);
    SDL_SetEnvironmentVariable(environment, "SDL_AUDIODRIVER", "ps5", true);
    char executable[] = "/app0/eboot.bin";
    char gpu[] = "--gpu_plugin=xenos";
    char video[] = "--video_driver=dummy";
    // Native-title sandboxes reject chdir; optional files use absolute paths.
    char mappings[] = "--hid_mappings_file=/app0/gamecontrollerdb.txt";
    char* arguments[] = {executable, gpu, video, mappings, nullptr};
    startup_checkpoint("TBB 19: before runtime configuration");
    rex::cvar::Init(4, arguments);
    rex::cvar::ApplyEnvironment();
    rex::InitLoggingEarly();
    try {
        startup_checkpoint("TBB 20: before SDL context");
        rex::ui::SDLWindowedAppContext context;
        if (!context.Initialize()) return 1;
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
            say("Controller initialization failed: %s", SDL_GetError());
            return 1;
        }
        startup_checkpoint("TBB 21: before input initialization");
        ps5_input_initialize();
        int result = 1;
        {
            startup_checkpoint("TBB 22: before app construction");
            BrokenBondApp app(context);
            startup_checkpoint("TBB 23: before app initialization");
            if (static_cast<rex::ui::WindowedApp&>(app).OnInitialize()) result = context.RunMainMessageLoop();
            app.InvokeOnDestroy();
        }
        ps5_input_shutdown();
        return result;
    } catch (const std::exception& error) {
        say("Naruto startup failed: %s", error.what());
        return 1;
    }
}
