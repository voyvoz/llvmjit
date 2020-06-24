#ifndef NV_UTIL
#define NV_UTIL

#include <cstdint>
#include <unistd.h>

#define CREATE_MODE_RW (S_IWUSR | S_IRUSR)

static inline int file_exists(const char *file) {
	        return access(file, F_OK);
}

static inline int check_last_bit(uint64_t v) {
	        return 64 - __builtin_clzll(v) - 1;
}

#endif
