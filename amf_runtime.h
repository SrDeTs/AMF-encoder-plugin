#pragma once

#include <string>

#include <AMF/core/Factory.h>

namespace IOPlugin {

// Loads the AMD AMF runtime (libamfrt64.so.1) on first use and returns its factory.
// The library is opened with dlopen, so the plugin itself still loads when the
// runtime is missing and Resolve can show a clear error at export time.
amf::AMFFactory* GetAmfFactory(std::string& error);

// Runtime version reported by AMFQueryVersion, or 0 when unknown.
amf_uint64 GetAmfRuntimeVersion();

}
