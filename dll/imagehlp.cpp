#include "imagehlp.h"

#include "common.h"
#include "context.h"
#include "files.h"
#include "modules.h"

#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

namespace {

constexpr DWORD CHECKSUM_SUCCESS = 0;
constexpr DWORD CHECKSUM_OPEN_FAILURE = 1;
constexpr DWORD CHECKSUM_MAPVIEW_FAILURE = 3;

// Offset of OptionalHeader.CheckSum within IMAGE_NT_HEADERS32:
// signature(4) + IMAGE_FILE_HEADER(20) + CheckSum offset in optional header(64).
constexpr uint32_t kCheckSumFieldOffset = 4 + 20 + 64;

// 16-bit ones-complement additive checksum with carry fold, matching the NT
// imagehlp ChkSum routine.
USHORT chkSum(uint32_t partialSum, const uint16_t *source, uint32_t length) {
	while (length-- != 0) {
		partialSum += *source++;
		partialSum = (partialSum >> 16) + (partialSum & 0xffff);
	}
	return static_cast<USHORT>(((partialSum >> 16) + partialSum) & 0xffff);
}

// Locate the IMAGE_NT_HEADERS within a mapped image, returning nullptr if the
// data is not a valid PE32 file. fileLength bounds every read.
uint8_t *imageNtHeader(uint8_t *base, uint32_t fileLength) {
	if (base == nullptr || fileLength < 0x40)
		return nullptr;
	if (base[0] != 'M' || base[1] != 'Z')
		return nullptr;
	uint32_t lfanew = 0;
	std::memcpy(&lfanew, base + 0x3C, sizeof(lfanew));
	if (lfanew + 4 > fileLength)
		return nullptr;
	if (std::memcmp(base + lfanew, "PE\0\0", 4) != 0)
		return nullptr;
	return base + lfanew;
}

// Shared core for both entry points; no context guard so it can be reused.
PVOID checkSumCore(uint8_t *base, DWORD fileLength, LPDWORD headerSum, LPDWORD checkSum) {
	DWORD storedSum = 0;
	USHORT partialSum = chkSum(0, reinterpret_cast<const uint16_t *>(base), (fileLength + 1) >> 1);

	uint8_t *ntHeaders = imageNtHeader(base, fileLength);
	if (ntHeaders != nullptr) {
		uint32_t fieldOffset = static_cast<uint32_t>(ntHeaders - base) + kCheckSumFieldOffset;
		if (fieldOffset + sizeof(DWORD) <= fileLength) {
			uint16_t adjust[2];
			std::memcpy(adjust, base + fieldOffset, sizeof(adjust));
			std::memcpy(&storedSum, base + fieldOffset, sizeof(storedSum));
			// The stored checksum words were included in the full-file sum but
			// must be treated as zero, so back them out.
			partialSum -= (partialSum < adjust[0]);
			partialSum -= adjust[0];
			partialSum -= (partialSum < adjust[1]);
			partialSum -= adjust[1];
		} else {
			ntHeaders = nullptr;
		}
	}

	if (headerSum)
		*headerSum = storedSum;
	if (checkSum)
		*checkSum = static_cast<DWORD>(partialSum) + fileLength;
	return ntHeaders;
}

} // namespace

namespace imagehlp {

PVOID WINAPI CheckSumMappedFile(LPVOID BaseAddress, DWORD FileLength, LPDWORD HeaderSum, LPDWORD CheckSum) {
	HOST_CONTEXT_GUARD();
	DEBUG_LOG("CheckSumMappedFile(%p, %u)\n", BaseAddress, FileLength);
	if (HeaderSum)
		*HeaderSum = 0;
	if (CheckSum)
		*CheckSum = 0;
	if (BaseAddress == nullptr)
		return nullptr;
	return checkSumCore(reinterpret_cast<uint8_t *>(BaseAddress), FileLength, HeaderSum, CheckSum);
}

DWORD WINAPI MapFileAndCheckSumA(LPSTR Filename, LPDWORD HeaderSum, LPDWORD CheckSum) {
	HOST_CONTEXT_GUARD();
	DEBUG_LOG("MapFileAndCheckSumA(%s)\n", Filename ? Filename : "(null)");
	if (HeaderSum)
		*HeaderSum = 0;
	if (CheckSum)
		*CheckSum = 0;
	if (Filename == nullptr)
		return CHECKSUM_OPEN_FAILURE;

	std::filesystem::path hostPath = files::pathFromWindows(Filename);
	std::ifstream file(hostPath, std::ios::binary);
	if (!file)
		return CHECKSUM_OPEN_FAILURE;

	std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	if (data.empty())
		return CHECKSUM_MAPVIEW_FAILURE;

	checkSumCore(data.data(), static_cast<DWORD>(data.size()), HeaderSum, CheckSum);
	return CHECKSUM_SUCCESS;
}

} // namespace imagehlp

#include "imagehlp_trampolines.h"

extern const wibo::ModuleStub lib_imagehlp = {
	(const char *[]){
		"imagehlp",
		nullptr,
	},
	imagehlpThunkByName,
	nullptr,
};
