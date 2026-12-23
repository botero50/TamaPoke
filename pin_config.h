#pragma once
// One codebase, two boards. The 1.75 round ball is the default; the 2.06 watch is
// built with -DTP_BOARD_206 (see docs/BOARD-2.06.md). Everything that differs
// between the boards lives in the two board_*.h files and in touchdrv.h.
#ifdef TP_BOARD_206
#include "board_206.h"
#else
#include "board_175.h"
#endif
