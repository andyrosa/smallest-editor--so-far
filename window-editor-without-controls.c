/* Build-EditorsWithoutControls.ps1 compiles this file on its own.
 * The byte buffer keeps file contents intact without encoding detection.
 * A Windows CRLF is one editing step. */
#define UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

enum { limit = 1024 * 1024, capacity = limit + 1 };
static WCHAR *path;
static BYTE text[capacity];
static int length, caret, columns, rows, top, visualRow;
static int starts[capacity + 2], rowCount;
static HWND owner;

static void error(const WCHAR *message) {
    MessageBoxW(owner, message, path, MB_ICONERROR);
}

static int load(void) {
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                              OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return 0;
    DWORD count;
    BOOL ok = ReadFile(file, text, sizeof text, &count, NULL);
    if (!CloseHandle(file) || !ok || count > limit) return 0;
    length = count;
    return 1;
}

static int save(void) {
    DWORD written;
    HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return 0;
    BOOL ok = WriteFile(file, text, length, &written, NULL) && written == (DWORD)length && SetEndOfFile(file);
    return CloseHandle(file) && ok;
}

static int lineBreak(int offset) {
    return text[offset] == '\r' || text[offset] == '\n';
}

static int pair(int offset) {
    return offset + 1 < length && text[offset] == '\r' && text[offset + 1] == '\n';
}

static int next(int offset) {
    return offset < length ? offset + 1 + pair(offset) : offset;
}

static int back(int offset) {
    return offset ? offset - 1 - (offset >= 2 && pair(offset - 2)) : 0;
}

/* Each visual row reserves a cell for the caret at a full line's end.
   Record soft wraps separately from the text so resizing cannot edit it. */
static void layout(int width, int height) {
    width = max(1, width);
    rows = max(1, height);
    if (width != columns) {
        columns = width;
        rowCount = 1;
        int column = 0;
        for (int offset = 0; offset < length; ) {
            int end = next(offset);
            if (lineBreak(offset)) {
                starts[rowCount++] = end;
                column = 0;
            } else {
                if (column && column + end - offset >= columns) {
                    starts[rowCount++] = offset;
                    column = 0;
                }
                column += end - offset;
            }
            offset = end;
        }
        starts[rowCount] = length;
    }
    while (visualRow && (visualRow >= rowCount || starts[visualRow] > caret)) --visualRow;
    while (visualRow + 1 < rowCount && starts[visualRow + 1] <= caret) ++visualRow;
    top = max(0, min(max(top, visualRow - rows + 1), min(visualRow, rowCount - rows)));
}

static int rowEnd(int row) {
    int end = starts[row + 1];
    if (row + 1 == rowCount) return end;
    int last = back(end);
    return lineBreak(last) ? last : end;
}

static void character(WCHAR value) {
    if (value == '\b') {
        int first = back(caret);
        if (first == caret) return;
        length -= caret - first;
        for (int offset = first; offset < length; ++offset)
            text[offset] = text[offset + caret - first];
        caret = first;
    } else {
        if (value < ' ' && value != '\r' && value != '\t') return;
        int count = value == '\r' ? 2 : 1;
        if (value > 255) {
            error(L"Only single-byte characters fit.");
            return;
        }
        if (length + count > limit) {
            error(L"Buffer full.");
            return;
        }
        for (int offset = length; offset > caret; --offset)
            text[offset + count - 1] = text[offset - 1];
        text[caret++] = value;
        if (count == 2) text[caret++] = '\n';
        length += count;
    }
    if (caret && pair(caret - 1)) ++caret;
    columns = 0;
}

static int key(int code) {
    if (code == VK_LEFT) caret = back(caret);
    if (code == VK_RIGHT) caret = next(caret);
    if (code == VK_F2) {
        if (save()) return 1;
        error(L"Cannot save file.");
    }
    return 0;
}

/* Keep tabs in the file and display each in one cell. */
static WCHAR line[32768];
static int prepareLine(int row) {
    int count = 0;
    if (row < rowCount) {
        int end = rowEnd(row);
        for (int offset = starts[row]; offset < end; ++offset) {
            WCHAR value = text[offset];
            line[count++] = value < ' ' ? ' ' : value;
        }
    }
    return count;
}

static int cellWidth, cellHeight;
static HFONT font;

static void refresh(HWND window) {
    RECT area;
    GetClientRect(window, &area);
    layout(area.right / cellWidth, area.bottom / cellHeight);
    SetCaretPos((caret - starts[visualRow]) * cellWidth, (visualRow - top) * cellHeight);
    InvalidateRect(window, NULL, TRUE);
}

static LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM parameter, LPARAM data) {
    switch (message) {
    case WM_CREATE: {
        HDC context = GetDC(window);
        font = GetStockObject(ANSI_FIXED_FONT);
        SelectObject(context, font);
        TEXTMETRICW metrics;
        BOOL ok = GetTextMetricsW(context, &metrics);
        ReleaseDC(window, context);
        if (!ok) return -1;
        cellWidth = metrics.tmAveCharWidth;
        cellHeight = metrics.tmHeight;
        break;
    }
    case WM_SIZE: break;
    case WM_SETFOCUS:
        CreateCaret(window, NULL, 2, cellHeight);
        ShowCaret(window);
        break;
    case WM_KILLFOCUS: DestroyCaret(); return 0;
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC context = BeginPaint(window, &paint);
        SelectObject(context, font);
        for (int index = 0; index < rows && top + index < rowCount; ++index) {
            int count = prepareLine(top + index);
            TextOutW(context, 0, index * cellHeight, line, count);
        }
        EndPaint(window, &paint);
        return 0;
    }
    case WM_CHAR: character((WCHAR)parameter); break;
    case WM_KEYDOWN:
        if (key(parameter)) DestroyWindow(window);
        else refresh(window);
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    default: return DefWindowProcW(window, message, parameter, data);
    }
    refresh(window);
    return 0;
}

static int run(void) {
    WNDCLASSW windowClass = {0};
    windowClass.lpfnWndProc = procedure;
    windowClass.hInstance = GetModuleHandleW(NULL);
    windowClass.hCursor = LoadCursorW(NULL, IDC_IBEAM);
    windowClass.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    windowClass.lpszClassName = L"EditorWithoutControls";
    if (!RegisterClassW(&windowClass)) return 1;
    owner = CreateWindowExW(0, windowClass.lpszClassName, path, WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                            CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                            NULL, NULL, windowClass.hInstance, NULL);
    if (!owner) return 1;
    MSG message;
    int status;
    while ((status = GetMessageW(&message, NULL, 0, 0)) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return status < 0;
}

void start(void) {
    int count;
    WCHAR **arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!arguments || count != 2) {
        error(L"Supply one file path.");
        ExitProcess(1);
    }
    path = arguments[1];
    if (!load()) {
        error(L"Cannot read file. Supply a file of at most 1 MiB.");
        ExitProcess(1);
    }
    int status = run();
    if (status) error(L"Cannot use the editor window or console.");
    ExitProcess(status);
}
