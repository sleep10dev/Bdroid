// Prelúdio para o build **host** no Windows/MinGW (não entra no Android nem no
// MSVC). Injetado com `-include` em todas as unidades C++ do CMake do núcleo.
//
// Resolve duas incompatibilidades do código do Blender com o MinGW:
//  - `BLI_winstuff.hh` declara `typedef unsigned int mode_t`, mas o
//    `sys/types.h` do UCRT declara `unsigned short`. Fixamos o tipo do Blender
//    antes de qualquer include e bloqueamos a redeclaração do CRT.
//  - `BLI_index_range.hh` usa `int64_t` sem incluir <cstdint> (funciona com
//    libc++/MSVC por inclusão transitiva, não com a libstdc++).

#pragma once

#include <cstdint>

#ifdef _WIN32
#  ifndef _MODE_T_
#    define _MODE_T_
typedef unsigned int mode_t;
#  endif

/* BLI_endian_defines.hh exige __LITTLE_ENDIAN__/__BIG_ENDIAN__; o MinGW só
 * define __BYTE_ORDER__. */
#  if !defined(__LITTLE_ENDIAN__) && defined(__BYTE_ORDER__) && \
      (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
#    define __LITTLE_ENDIAN__ 1
#  endif
#endif
