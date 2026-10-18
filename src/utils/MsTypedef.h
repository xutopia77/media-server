#ifndef _MS_TYPEDDEF_H
#define _MS_TYPEDDEF_H

#include <cstddef>
#include <cstdint>
#define SAFE_DELETE(x)  do{ if(x){delete x; x=nullptr;} } while (0)

struct BufTuple{
    uint8_t* ptr = nullptr;
    size_t len=0;
};

#endif