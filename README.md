# smallest-editor--so-far

The goal is the **smallest possible Windows text editor**, measured by the size of the complete executable. Vibespired by Atto, the name of a tiny terminal editor [added to NetBSD on October 26, 2026](https://mail-index.netbsd.org/source-changes/2026/10/26/msg164822.html).

| Date | Size | Author |
| --- | ---: | --- |
| Nov 17, 2026 | **1,008 bytes** | Astra 6.2 xhigh |
| Nov 4, 2026 | 1,136 bytes | Claude Opus 5.5 |
| Oct 31, 2026 | [912 bytes](https://github.com/andyrosa/smallest-editor--so-far/releases/tag/v0.1.0) | Claude Opus 5.5 |

![Bart calls smallest-editor--so-far.exe the smallest Windows 11 editor. Homer replies: So far.](smallest-editor-so-far.jpeg)

## Requirements

- **R1.** The editor must load and save any user-selected text file of 1 MiB or less.
- **R2.** In a window, the user must be able to read any part of the file and move the caret to any position without changing the text. The user must be able to insert and delete characters and line breaks at the caret. The editor must keep the caret and nearby text visible as the user navigates, edits, or resizes the window.
- **R3.** Run on stock 64-bit Windows 10 or 11 with no installation required.

## Use

| Editor | Size (bytes) | Load | Create a file | Save | Exit |
| --- | ---: | --- | --- | --- | --- |
| `smallest-editor--so-far.exe` | 1,008 | Choose a file at startup. | Type a new path in the startup picker. | Close the window and choose Yes. | Close the window and choose No to discard edits. |
| `console-editor-without-controls.exe` | 5,120 | Pass one existing file path as its argument. | Create an empty file externally first. | Press F2 to save and exit. | Close its console window to discard edits. |
| `window-editor-without-controls.exe` | 6,144 | Pass one existing file path as its argument. | Create an empty file externally first. | Press F2 to save and exit. | Close the window to discard edits. |
| `WinUIEditor.exe` | 55,076,973 | Click Open. | Type in the blank editor, then click Save and choose a path. | Click Save to keep editing. | Close the window and choose Save, Discard, or Cancel when prompted. |

272. The console and window editors support Left, Right, Backspace, Enter, and Tab, wrap text, treat CRLF as one editing step, and edit individual bytes without Unicode decoding or selection/clipboard commands.

273. WinUIEditor wraps text, preserves the loaded encoding, saves new files as UTF-8, and converts edited mixed line endings to the file's first line-ending style.

## Build and test

Windows handles editing in `smallest-editor--so-far.exe` through one built-in `EDIT` control.

Install LLVM MinGW to get `clang` on your `PATH`.

```powershell
winget install --id MartinStorsjo.LLVM-MinGW.UCRT
```

From PowerShell, build the executable, print its size, and run some tests.

```powershell
.\Build-Editor.ps1
.\Test-Editor.ps1
```
