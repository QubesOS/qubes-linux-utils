#include <zlib.h>

#include "crc32.h"

unsigned long Crc32_ComputeBuf(unsigned long inCrc32, const void *buf,
                               size_t bufLen)
{
    /* crc32_z(x, NULL, 0) returns 0, but an empty buffer must keep the CRC */
    if (bufLen == 0)
        return inCrc32;
    return crc32_z(inCrc32, buf, bufLen);
}
