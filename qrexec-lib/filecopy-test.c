#include <stddef.h>
#include <string.h>

#include "crc32.h"
#ifdef NDEBUG
// without assertions this test program would not test anything
# error "File copy test program does not work without assertions."
#endif
#include <assert.h>

int main(void)
{
    static const char data[] = "123456789";
    const size_t len = strlen(data);
    const unsigned long check = 0xCBF43926;

    for (size_t i = 0; i <= len; i++)
        assert(Crc32_ComputeBuf(Crc32_ComputeBuf(0, data, i),
                                data + i, len - i) == check);
    assert(Crc32_ComputeBuf(check, NULL, 0) == check);
    return 0;
}
