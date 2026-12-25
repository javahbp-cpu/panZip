#include <windows.h>
#include <string.h>
#include "libdeflate.h"

// 页写入可能抛出 Windows 结构化异常。只处理映射 I/O 错误，其他异常交给系统。
int panZipCopyView(void *view, const void *data, DWORD size) {
    __try {
        memcpy(view, data, size);
        return 1;
    } __except (GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ?
                EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        return 0;
    }
}

// 在暂存文件内直接解码。映射页读写（含 CRC）都必须在异常保护范围内。
int panZipInflateView(void *view, DWORD size, struct libdeflate_decompressor *decoder,
                      const void *input, DWORD packed, DWORD crc) {
    __try {
        size_t used = 0;
        if (libdeflate_deflate_decompress_ex(decoder, input, packed, view, size,
                                             &used, NULL) != LIBDEFLATE_SUCCESS || used != packed)
            return -1;
        return libdeflate_crc32(0, view, size) == crc ? 1 : -2;
    } __except (GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ?
                EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        return 0;
    }
}
