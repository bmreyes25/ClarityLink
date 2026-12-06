/*
 * Test-only callback used by CL-JMCS-FUNCTIONAL-INTEGRATION-43.
 * It records an opaque Honda display-info object pointer and status received
 * from an offline JMCS return-path hook. It does not interpret Honda data or
 * authorize any production media/session operation.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>

#define CL_JMCS_PROBE_MAGIC 0x434c3433u

struct cl_jmcs_probe_record {
  uint32_t magic;
  uintptr_t display_info;
  int32_t status;
};

__attribute__((visibility("default")))
int cl_jmcs_probe_display_info(void *display_info, int32_t status) {
  const char *path = getenv("CL_JMCS_PROBE_MARKER");
  if (path == NULL || path[0] == '\0' || display_info == NULL || status != 0) {
    return -1;
  }

  const struct cl_jmcs_probe_record record = {
      CL_JMCS_PROBE_MAGIC, (uintptr_t)display_info, status};
  int fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0600);
  if (fd < 0) return -2;

  const unsigned char *bytes = (const unsigned char *)&record;
  size_t remaining = sizeof(record);
  while (remaining != 0) {
    ssize_t written = write(fd, bytes, remaining);
    if (written < 0 && errno == EINTR) continue;
    if (written <= 0) {
      close(fd);
      return -3;
    }
    bytes += (size_t)written;
    remaining -= (size_t)written;
  }
  if (close(fd) != 0) return -4;
  return 0;
}
