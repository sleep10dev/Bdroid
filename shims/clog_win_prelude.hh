// Prelúdio exclusivo do `intern/clog/clog.cc` no build host com MinGW.
//
// O clog do Blender inclui <Windows.h>/<VersionHelpers.h> e declara
// `DWORD`/`GetStdHandle` só sob `_MSC_VER`, e chama `gettimeofday` sem incluir
// <sys/time.h> (no MSVC ela vem de outro lugar). Como não alteramos a árvore
// do Blender, fornecemos o necessário aqui.

#pragma once

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <VersionHelpers.h>
#  include <sys/time.h>

#  ifndef gettimeofday
#    define gettimeofday mingw_gettimeofday
#  endif
#endif
