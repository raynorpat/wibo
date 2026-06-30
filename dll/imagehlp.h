#pragma once

#include "types.h"

namespace imagehlp {

PVOID WINAPI CheckSumMappedFile(LPVOID BaseAddress, DWORD FileLength, LPDWORD HeaderSum, LPDWORD CheckSum);
DWORD WINAPI MapFileAndCheckSumA(LPSTR Filename, LPDWORD HeaderSum, LPDWORD CheckSum);

} // namespace imagehlp
