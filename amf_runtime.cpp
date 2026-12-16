#include "amf_runtime.h"

#include <dlfcn.h>

#include <mutex>

namespace IOPlugin {

namespace {

struct RuntimeState {
    std::once_flag once;
    void* library{nullptr};
    amf::AMFFactory* factory{nullptr};
    amf_uint64 version{0};
    std::string error;
};

RuntimeState& State() {
    static RuntimeState state;
    return state;
}

void LoadRuntime(RuntimeState& state) {
    const char* candidates[] = {AMF_DLL_NAMEA, "libamfrt64.so"};
    for (const char* name : candidates) {
        state.library = dlopen(name, RTLD_NOW | RTLD_LOCAL);
        if (state.library != nullptr) break;
    }
    if (state.library == nullptr) {
        const char* reason = dlerror();
        state.error = std::string("Could not load the AMD AMF runtime (") + AMF_DLL_NAMEA +
                      "). Install amf-amdgpu-pro (or your distribution's AMF runtime package). " +
                      (reason != nullptr ? reason : "");
        return;
    }

    auto queryVersion =
        reinterpret_cast<AMFQueryVersion_Fn>(dlsym(state.library, AMF_QUERY_VERSION_FUNCTION_NAME));
    if (queryVersion != nullptr) {
        amf_uint64 version = 0;
        if (queryVersion(&version) == AMF_OK) state.version = version;
    }

    auto init = reinterpret_cast<AMFInit_Fn>(dlsym(state.library, AMF_INIT_FUNCTION_NAME));
    if (init == nullptr) {
        state.error = "The AMD AMF runtime does not export AMFInit.";
        return;
    }

    // Ask for the header version we were built with, but accept an older runtime:
    // every property we use beyond the 1.4 baseline is optional.
    amf_uint64 requested = AMF_FULL_VERSION;
    if (state.version != 0 && state.version < requested) requested = state.version;
    const AMF_RESULT result = init(requested, &state.factory);
    if (result != AMF_OK || state.factory == nullptr) {
        state.factory = nullptr;
        state.error = "AMFInit failed with AMF result " + std::to_string(static_cast<int>(result)) + ".";
    }
}

}  // namespace

amf::AMFFactory* GetAmfFactory(std::string& error) {
    RuntimeState& state = State();
    std::call_once(state.once, [&state] { LoadRuntime(state); });
    if (state.factory == nullptr) error = state.error;
    return state.factory;
}

amf_uint64 GetAmfRuntimeVersion() {
    std::string ignored;
    GetAmfFactory(ignored);
    return State().version;
}

}
