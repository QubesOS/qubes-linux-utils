#define _FILE_OFFSET_BITS 64
#include <unistd.h>
#include <string.h>
#include "ioall.h"
#include "libqubes-rpc-filecopy.h"
#include "crc32.h"

notify_progress_t *notify_progress_func = NULL;
void register_notify_progress(notify_progress_t *func)
{
    notify_progress_func = func;
}

int copy_file(int outfd, int infd, long long size, unsigned long *crc32)
{
    return copy_file_internal(outfd, infd, size, crc32, 0);
}

int copy_file_internal(int outfd, int infd, long long size,
                       unsigned long *crc32, int sparse)
{
    char buf[4096];
    static const char zeros[sizeof buf];
    long long hole = 0;
    long long written = 0;
    int ret;
    int count;
    while (written < size) {
        if (size - written > (int)sizeof(buf))
            count = sizeof buf;
        else
            count = size - written;
        /* Keep sparse blocks aligned even on short pipe reads. */
        ret = 0;
        do {
            ssize_t n = read(infd, buf + ret, count - ret);
            if (!n)
                return COPY_FILE_READ_EOF;
            if (n < 0)
                return COPY_FILE_READ_ERROR;
            ret += n;
        } while (sparse && ret < count);
        /* accumulate crc32 if requested */
        if (crc32)
            *crc32 = Crc32_ComputeBuf(*crc32, buf, ret);
        if (sparse && !memcmp(buf, zeros, ret)) {
            hole += ret;
        } else {
            if (hole && lseek(outfd, hole, SEEK_CUR) == -1)
                return COPY_FILE_WRITE_ERROR;
            hole = 0;
            if (!write_all(outfd, buf, ret))
                return COPY_FILE_WRITE_ERROR;
        }
        if (notify_progress_func != NULL)
            notify_progress_func(ret, 0);
        written += ret;
    }
    /* Seeking alone would leave a trailing hole outside the file. */
    if (hole && ftruncate(outfd, size) == -1)
        return COPY_FILE_WRITE_ERROR;
    return COPY_FILE_OK;
}

const char * copy_file_status_to_str(int status)
{
    switch (status) {
        case COPY_FILE_OK: return "OK";
        case COPY_FILE_READ_EOF: return "Unexpected end of data while reading";
        case COPY_FILE_READ_ERROR: return "Error reading";
        case COPY_FILE_WRITE_ERROR: return "Error writing";
        default: return "????????";
    }
} 
