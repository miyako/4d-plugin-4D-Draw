// The entry point 4D calls: lifecycle and dispatch only.
#include "SdkHost.h"
#include "../render/Renderer.h"

void PluginMain(PA_long32 selector, PA_PluginParameters params) {
    try {
        switch (selector) {
            case kInitPlugin: case kServerInitPlugin: dr::plugin::start(); return;
            case kDeinitPlugin: case kServerDeinitPlugin: dr::plugin::stop(); return;
            case kCloseProcess: dr::processClosed(PA_GetCurrentProcessNumber()); return;
            default: break;
        }
        dr::render::install();
        if (selector == 1) dr::plugin::areaEvent(params);
        else dr::plugin::dispatch(selector, params);
    } catch (...) {}                                                              // no exception may reach 4D
}
