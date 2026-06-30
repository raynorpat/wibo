#include "user32.h"

#include "common.h"
#include "context.h"
#include "errors.h"
#include "kernel32/internal.h"
#include "modules.h"
#include "resources.h"
#include "strutil.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace user32 {

constexpr uint32_t RT_STRING_ID = 6;
constexpr HKL kDefaultKeyboardLayout = 0x04090409;
constexpr int UOI_FLAGS = 1;
constexpr DWORD WSF_VISIBLE = 0x0001;

struct USEROBJECTFLAGS {
	BOOL fInherit;
	BOOL fReserved;
	DWORD dwFlags;
};

int WINAPI LoadStringA(HMODULE hInstance, UINT uID, LPSTR lpBuffer, int cchBufferMax) {
	HOST_CONTEXT_GUARD();
	DEBUG_LOG("LoadStringA(%p, %u, %p, %d)\n", hInstance, uID, lpBuffer, cchBufferMax);
	if (!lpBuffer || cchBufferMax <= 0) {
		return 0;
	}
	wibo::Executable *mod = wibo::executableFromModule((HMODULE)hInstance);
	if (!mod) {
		return 0;
	}
	wibo::ResourceIdentifier type = wibo::ResourceIdentifier::fromID(RT_STRING_ID);
	wibo::ResourceIdentifier table = wibo::ResourceIdentifier::fromID((uID >> 4) + 1);
	wibo::ResourceLocation loc;
	if (!mod->findResource(type, table, std::nullopt, loc)) {
		return 0;
	}
	const uint16_t *cursor = reinterpret_cast<const uint16_t *>(loc.data);
	const uint16_t *end = cursor + (loc.size / sizeof(uint16_t));
	unsigned int entryIndex = uID & 0x0Fu;
	for (unsigned int i = 0; i < entryIndex; ++i) {
		if (cursor >= end) {
			return 0;
		}
		uint16_t length = *cursor++;
		if (cursor + length > end) {
			return 0;
		}
		cursor += length;
	}
	if (cursor >= end) {
		return 0;
	}
	uint16_t length = *cursor++;
	if (cursor + length > end) {
		return 0;
	}
	int copyLength = length;
	if (copyLength > cchBufferMax - 1) {
		copyLength = cchBufferMax - 1;
	}
	for (int i = 0; i < copyLength; ++i) {
		lpBuffer[i] = static_cast<char>(cursor[i] & 0xFF);
	}
	lpBuffer[copyLength] = 0;
	DEBUG_LOG("LoadStringA -> %.*s\n", copyLength, lpBuffer);
	return copyLength;
}

int WINAPI LoadStringW(HMODULE hInstance, UINT uID, LPWSTR lpBuffer, int cchBufferMax) {
	HOST_CONTEXT_GUARD();
	DEBUG_LOG("LoadStringW(%p, %u, %p, %d)\n", hInstance, uID, lpBuffer, cchBufferMax);
	wibo::Executable *mod = wibo::executableFromModule((HMODULE)hInstance);
	if (!mod) {
		return 0;
	}
	wibo::ResourceIdentifier type = wibo::ResourceIdentifier::fromID(RT_STRING_ID);
	wibo::ResourceIdentifier table = wibo::ResourceIdentifier::fromID((uID >> 4) + 1);
	wibo::ResourceLocation loc;
	if (!mod->findResource(type, table, std::nullopt, loc)) {
		return 0;
	}
	const uint16_t *cursor = reinterpret_cast<const uint16_t *>(loc.data);
	const uint16_t *end = cursor + (loc.size / sizeof(uint16_t));
	unsigned int entryIndex = uID & 0x0Fu;
	for (unsigned int i = 0; i < entryIndex; ++i) {
		if (cursor >= end) {
			return 0;
		}
		uint16_t length = *cursor++;
		if (cursor + length > end) {
			return 0;
		}
		cursor += length;
	}
	if (cursor >= end) {
		return 0;
	}
	uint16_t length = *cursor++;
	if (cursor + length > end) {
		return 0;
	}
	if (cchBufferMax == 0) {
		if (lpBuffer) {
			*reinterpret_cast<uint16_t **>(lpBuffer) = const_cast<uint16_t *>(cursor);
		}
		return length;
	}
	if (!lpBuffer || cchBufferMax <= 0) {
		return 0;
	}
	int copyLength = length;
	if (copyLength > cchBufferMax - 1) {
		copyLength = cchBufferMax - 1;
	}
	for (int i = 0; i < copyLength; ++i) {
		lpBuffer[i] = cursor[i];
	}
	lpBuffer[copyLength] = 0;
	DEBUG_LOG("LoadStringW -> length %d\n", copyLength);
	return copyLength;
}

int WINAPI MessageBoxA(HWND hwnd, LPCSTR lpText, LPCSTR lpCaption, UINT uType) {
	HOST_CONTEXT_GUARD();
	(void)hwnd;
	(void)uType;
	printf("MESSAGE BOX: [%s] %s\n", lpCaption, lpText);
	fflush(stdout);
	return 1;
}

HKL WINAPI GetKeyboardLayout(DWORD idThread) {
	HOST_CONTEXT_GUARD();
	DEBUG_LOG("STUB: GetKeyboardLayout(%u)\n", idThread);
	(void)idThread;
	return kDefaultKeyboardLayout;
}

HWINSTA WINAPI GetProcessWindowStation() {
	DEBUG_LOG("STUB: GetProcessWindowStation()\n");
	return NO_HANDLE;
}

BOOL WINAPI GetUserObjectInformationA(HANDLE hObj, int nIndex, PVOID pvInfo, DWORD nLength, LPDWORD lpnLengthNeeded) {
	DEBUG_LOG("GetUserObjectInformationA(%p, %d, %p, %u, %p)\n", hObj, nIndex, pvInfo, nLength, lpnLengthNeeded);
	(void)hObj;

	if (lpnLengthNeeded) {
		*lpnLengthNeeded = sizeof(USEROBJECTFLAGS);
	}

	if (nIndex != UOI_FLAGS) {
		kernel32::setLastError(ERROR_CALL_NOT_IMPLEMENTED);
		return FALSE;
	}

	if (!pvInfo || nLength < sizeof(USEROBJECTFLAGS)) {
		kernel32::setLastError(ERROR_INSUFFICIENT_BUFFER);
		return FALSE;
	}

	auto *flags = reinterpret_cast<USEROBJECTFLAGS *>(pvInfo);
	flags->fInherit = FALSE;
	flags->fReserved = FALSE;
	flags->dwFlags = WSF_VISIBLE;
	return TRUE;
}

HWND WINAPI GetActiveWindow() {
	DEBUG_LOG("GetActiveWindow()\n");
	return NO_HANDLE;
}

// SBCS character navigation (correct for the C-locale text NT4 build tools
// process; DBCS lead-byte handling is not needed here).
LPSTR WINAPI CharNextA(LPCSTR lpsz) {
	if (!lpsz || *lpsz == '\0') {
		return const_cast<LPSTR>(lpsz);
	}
	return const_cast<LPSTR>(lpsz + 1);
}

LPSTR WINAPI CharPrevA(LPCSTR lpszStart, LPCSTR lpszCurrent) {
	if (!lpszCurrent || !lpszStart || lpszCurrent <= lpszStart) {
		return const_cast<LPSTR>(lpszStart);
	}
	return const_cast<LPSTR>(lpszCurrent - 1);
}

LPWSTR WINAPI CharNextW(LPCWSTR lpsz) {
	if (!lpsz || *lpsz == u'\0') {
		return const_cast<LPWSTR>(lpsz);
	}
	return const_cast<LPWSTR>(lpsz + 1);
}

LPWSTR WINAPI CharPrevW(LPCWSTR lpszStart, LPCWSTR lpszCurrent) {
	if (!lpszCurrent || !lpszStart || lpszCurrent <= lpszStart) {
		return const_cast<LPWSTR>(lpszStart);
	}
	return const_cast<LPWSTR>(lpszCurrent - 1);
}

// Variadic, cdecl (WINAPIV). The codegen tail-jmps variadic cdecl functions,
// so the guest's varargs arrive on the stack and a host va_list reads them.
// Pre-XP wsprintf caps output at 1024 bytes; tool callers (rc.exe) size for it.
namespace {

// Minimal Win32 wsprintf-family formatter. The variadic trampoline delivers the
// guest's cdecl arguments through the host va_list, so va_arg works here. We
// can't just defer to host vsnprintf: MS semantics differ. In the ANSI build
// %S/%ws/%ls are wide (2-byte guest UTF-16) and must be converted to ANSI, and
// wsprintf supports no floating-point conversions. Integer args are 32-bit.
void wsprintfFormat(std::string &out, const char *fmt, va_list ap) {
	for (const char *p = fmt; *p;) {
		if (*p != '%') {
			out.push_back(*p++);
			continue;
		}
		const char *start = p++;
		if (*p == '%') {
			out.push_back('%');
			p++;
			continue;
		}

		std::string spec = "%";
		while (*p && std::strchr("-+ #0", *p)) {
			spec.push_back(*p++);
		}
		if (*p == '*') {
			spec += std::to_string(va_arg(ap, int));
			p++;
		} else {
			while (*p >= '0' && *p <= '9') spec.push_back(*p++);
		}
		if (*p == '.') {
			spec.push_back(*p++);
			if (*p == '*') {
				spec += std::to_string(va_arg(ap, int));
				p++;
			} else {
				while (*p >= '0' && *p <= '9') spec.push_back(*p++);
			}
		}
		// Size prefix (h/l/w/I/I32/I64). We always read a 32-bit arg, so these
		// only steer ANSI vs wide for strings/chars.
		bool wideMod = false, narrowMod = false;
		for (bool more = true; more;) {
			switch (*p) {
			case 'w': wideMod = true; p++; break;
			case 'l': wideMod = true; p++; if (*p == 'l') p++; break;
			case 'h': narrowMod = true; p++; if (*p == 'h') p++; break;
			case 'I': p++; if (p[0] == '6' && p[1] == '4') p += 2; else if (p[0] == '3' && p[1] == '2') p += 2; break;
			default: more = false; break;
			}
		}
		char type = *p ? *p++ : '\0';

		auto emit = [&](const char *hostSpec, auto value) {
			int need = std::snprintf(nullptr, 0, hostSpec, value);
			if (need < 0) return;
			std::vector<char> buf(static_cast<size_t>(need) + 1);
			std::snprintf(buf.data(), buf.size(), hostSpec, value);
			out.append(buf.data(), static_cast<size_t>(need));
		};

		switch (type) {
		case 'd':
		case 'i':
			spec.push_back('d');
			emit(spec.c_str(), va_arg(ap, int));
			break;
		case 'u':
		case 'o':
		case 'x':
		case 'X':
			spec.push_back(type);
			emit(spec.c_str(), va_arg(ap, unsigned int));
			break;
		case 'c':
		case 'C': {
			int ch = va_arg(ap, int); // ANSI output: low byte either way
			spec.push_back('c');
			emit(spec.c_str(), ch & 0xFF);
			break;
		}
		case 's':
		case 'S': {
			bool wide = (type == 'S') ? !narrowMod : wideMod;
			const void *arg = va_arg(ap, const void *);
			std::string s = wide ? wideStringToString(reinterpret_cast<const uint16_t *>(arg))
								 : (arg ? std::string(reinterpret_cast<const char *>(arg)) : std::string());
			spec.push_back('s');
			emit(spec.c_str(), s.c_str());
			break;
		}
		default:
			// Unknown conversion: emit verbatim rather than silently dropping it.
			out.append(start, static_cast<size_t>(p - start));
			break;
		}
	}
}

} // namespace

int CDECL_NO_CONV wsprintfA(LPSTR lpOut, LPCSTR lpFmt, ...) {
	if (!lpOut || !lpFmt) {
		return 0;
	}
	std::string out;
	va_list args;
	va_start(args, lpFmt);
	wsprintfFormat(out, lpFmt, args);
	va_end(args);
	// wsprintf takes no caller size; the documented output cap is 1024 bytes.
	size_t n = out.size() < 1024 ? out.size() : 1024;
	std::memcpy(lpOut, out.data(), n);
	lpOut[n] = '\0';
	return static_cast<int>(n);
}

// In-place uppercase of a wide buffer; returns count processed. rc.exe calls
// this on resource strings. ASCII + Latin-1 coverage is enough for our tools.
DWORD WINAPI CharUpperBuffW(LPWSTR lpsz, DWORD cchLength) {
	if (!lpsz) {
		return 0;
	}
	for (DWORD i = 0; i < cchLength; i++) {
		WCHAR c = lpsz[i];
		if ((c >= u'a' && c <= u'z') || (c >= 0x00E0 && c <= 0x00FE && c != 0x00F7)) {
			lpsz[i] = static_cast<WCHAR>(c - 0x20);
		}
	}
	return cchLength;
}

} // namespace user32

#include "user32_trampolines.h"

extern const wibo::ModuleStub lib_user32 = {
	(const char *[]){
		"user32",
		nullptr,
	},
	user32ThunkByName,
	nullptr,
};
