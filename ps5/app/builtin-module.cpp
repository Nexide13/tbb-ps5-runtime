// No additional guest DLL in the Broken Bond manifest.
#include <rex/hook.h>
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

// Xbox 360 USB camera is not available on this PS5 runtime.
// Xenia's no-camera behavior initializes successfully, then reports state 0.
// See https://github.com/xenia-project/xenia/blob/master/src/xenia/kernel/xboxkrnl/xboxkrnl_usbcam.cc
// Keep the module's existing import ABI; do not touch guest camera buffers.
namespace {
constexpr uint32_t kCameraNotConnected = 0xC000009Du; // STATUS_DEVICE_NOT_CONNECTED
}

REX_EXPORT_STUB_RETURN(__imp__XUsbcamCreate, 0u);
REX_EXPORT_STUB_RETURN(__imp__XUsbcamDestroy, 0u);
REX_EXPORT_STUB_RETURN(__imp__XUsbcamGetState, 0u);
REX_EXPORT_STUB_RETURN(__imp__XUsbcamReadFrame, kCameraNotConnected);
REX_EXPORT_STUB_RETURN(__imp__XUsbcamSetCaptureMode, kCameraNotConnected);
REX_EXPORT_STUB_RETURN(__imp__XUsbcamSetConfig, kCameraNotConnected);
REX_EXPORT_STUB_RETURN(__imp__XUsbcamSetView, kCameraNotConnected);
