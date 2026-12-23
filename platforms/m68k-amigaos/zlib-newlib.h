/* AmigaOS 3 newlib declares these flags but does not implement fcntl().
 * Hide the two optional gzopen modes from zlib's file descriptor code.
 * MilkyTracker opens gzip files for ordinary blocking reads. */
#include <fcntl.h>
#undef O_NONBLOCK
#undef O_CLOEXEC
