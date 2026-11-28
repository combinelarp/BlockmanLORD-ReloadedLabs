#include <cstdio>
#include <cstdint>

namespace Core
{
    inline void writeUi16Varint(uint16_t value, unsigned char* dst)
    {
        dst[0] = static_cast<unsigned char>((value & 0x7F) | 0x80);
        dst[1] = static_cast<unsigned char>((value >> 7) & 0x7F);
    }
}

int main()
{
    for (int pid : {2, 4, 15, 21, 22, 68, 194})
    {
        unsigned char buf[2];
        Core::writeUi16Varint(static_cast<uint16_t>(pid), buf);
        std::printf("pid %d varint bytes: [%u] 0x%02X, [%u] 0x%02X\n",
                     pid, 0, buf[0], 1, buf[1]);
    }
    return 0;
}
