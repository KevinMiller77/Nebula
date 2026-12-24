#pragma once

#include <cassert>

//Common type defs
typedef char                int8;
typedef short               int16;
typedef int                 int32;
typedef long long           int64;
typedef unsigned char       uint8;
typedef unsigned short int  uint16;
typedef unsigned int        uint32;
typedef unsigned long long  uint64;
typedef float               float32;
typedef double              float64;
typedef long double         float96;

typedef unsigned char byte;

#define Str(name) namespace Str { inline constexpr char name[] = #name; }
#define StrKey(name) namespace StrKey { inline constexpr char name[] = #name; }
