#pragma once
/* ESP-IDF expects the BSD names. Use Linux libc's definitions when exposed. */
#ifdef __linux__
#include <endian.h>
#endif

/* MinGW and strict language modes can expose only the compiler constants. */
#ifndef LITTLE_ENDIAN
#define LITTLE_ENDIAN __ORDER_LITTLE_ENDIAN__
#endif
#ifndef BIG_ENDIAN
#define BIG_ENDIAN __ORDER_BIG_ENDIAN__
#endif
#ifndef BYTE_ORDER
#define BYTE_ORDER __BYTE_ORDER__
#endif
