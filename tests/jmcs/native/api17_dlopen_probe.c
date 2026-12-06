/*
 * API 17 Bionic smoke probe for the independently authored JMCS bridge.
 * This verifies dynamic loading, symbol lookup, one fail-closed bridge call,
 * and unload. The null bindings are intentional: this is not a Honda ABI
 * adapter and cannot authorize or create a production Type111 stream.
 */
#include "honda_setup_bridge.h"

#include <dlfcn.h>
#include <string.h>
#include <unistd.h>

typedef CLHondaBridgeCode (*BridgeCall)(
    const CLHondaSetupBridgeBindings *, int32_t, void *, const void *,
    CLHondaSetupBridgeResult *);

static void emit(const char *text) {
  (void)write(STDOUT_FILENO, text, strlen(text));
}

int main(void) {
  void *handle = dlopen("/tmp/libcl_jmcs_native_41_proof.so", RTLD_NOW);
  if (!handle) {
    emit("CL42_DLOPEN_FAIL\n");
    return 20;
  }

  BridgeCall call = (BridgeCall)dlsym(handle, "cl_honda_setup_bridge_call");
  if (!call) {
    emit("CL42_DLSYM_FAIL\n");
    (void)dlclose(handle);
    return 21;
  }

  CLHondaSetupBridgeResult result;
  memset(&result, 0, sizeof(result));
  CLHondaBridgeCode code = call(NULL, 0, NULL, NULL, &result);
  if (code != CL_HONDA_BRIDGE_BINDING_UNAVAILABLE || result.code != code) {
    emit("CL42_FAIL_CLOSED_CALL_FAIL\n");
    (void)dlclose(handle);
    return 22;
  }
  emit("CL42_DLOPEN_DLSYM_FAIL_CLOSED_CALL_OK\n");

  if (dlclose(handle) != 0) {
    emit("CL42_DLCLOSE_FAIL\n");
    return 23;
  }
  emit("CL42_DLCLOSE_OK\n");
  return 0;
}
