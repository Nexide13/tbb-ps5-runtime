// No additional guest DLL in the Broken Bond manifest.
#include <rex/image_info.h>
#include <rex/system/function_dispatcher.h>

#include "../module/game_module.h"

extern "C" bool rex_ps5_resolve_builtin_module(
    const char* name,
    rex::runtime::FunctionDispatcher::RegisterFn* register_fn,
    const rex::PPCImageInfo* (**image_info_fn)()) {
    if (!name || !register_fn || !image_info_fn) return false;
    *register_fn = nullptr;
    *image_info_fn = nullptr;
    return false;
}
