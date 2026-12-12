/*
 * API 17 Bionic runtime probe for the independently authored JMCS companion.
 * The test entry is the existing synthetic CF fixture, linked against and
 * executed through the built shared library. This is laboratory behavior,
 * not a Honda ABI adapter or production Type111 authorization.
 */
#include "honda_setup_bridge.h"

#include <dlfcn.h>
#include <string.h>
#include <unistd.h>

typedef CLHondaBridgeCode (*BridgeCall)(
    const CLHondaSetupBridgeBindings *, int32_t, void *, const void *,
    CLHondaSetupBridgeResult *);

extern int32_t cl_native_lab_producer_test_entry(void);

static void emit(const char *text) {
  (void)write(STDOUT_FILENO, text, strlen(text));
}

int main(int argc, char **argv) {
  const char *library_path = argc == 2 ? argv[1] :
      "/tmp/libcl_jmcs_native_41_proof.so";
  void *handle = dlopen(library_path, RTLD_NOW);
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

  if (cl_native_lab_producer_test_entry() != 0) {
    emit("CL67_NATIVE_PRODUCER_RUNTIME_FAIL\n");
    (void)dlclose(handle);
    return 24;
  }
  emit("CL67_NATIVE_PRODUCER_RUNTIME_PASS init=PASS descriptor=PASS advertisement=PASS primary_preserved=PASS capability_withdrawal=PASS session_replacement=PASS cleanup=PASS authority=LAB_ONLY\n");

  if (dlclose(handle) != 0) {
    emit("CL42_DLCLOSE_FAIL\n");
    return 23;
  }
  emit("CL42_DLCLOSE_OK\n");
  return 0;
}
