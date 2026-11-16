#pragma once

#include <cstdint>

namespace wechat4page
{
inline constexpr int PageSize = 4096;
inline constexpr int SaltSize = 16;
inline constexpr int ReserveSize = 80;
inline constexpr int IvOffset = PageSize - ReserveSize;
inline constexpr int IvSize = 16;
inline constexpr unsigned char Header[8] = {0x10, 0x00, 0x02, 0x02, 0x50, 0x40, 0x20, 0x20};
}
