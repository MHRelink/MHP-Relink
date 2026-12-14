#pragma once

#include <io.h>
#include <stdio.h>

extern "C" int gettid(void);

#ifndef STDERR_FILENO
#define STDERR_FILENO 2
#endif
#ifndef dup2
#define dup2 _dup2
#endif
#ifndef fileno
#define fileno _fileno
#endif
