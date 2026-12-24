#include <windows.h>
#include <string.h>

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
