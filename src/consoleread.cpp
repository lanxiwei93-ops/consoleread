//////////////////////////////////////////////////////////////////////////////
//
//  Console Reader Tool (consoleread.cpp)
//
//  Read console output from another process by PID
//  Based on Microsoft Research Detours Package
//
//  Usage: consoleread.exe -pid <PID> [-head <N>] [-tail <N>] [-h]
//
//////////////////////////////////////////////////////////////////////////////

#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

//////////////////////////////////////////////////////////////////////////////
// Configuration

struct Config {
    DWORD pid;
    int headLines;
    int tailLines;
    bool showHelp;
    bool hasError;
    char errorMsg[256];
};

// Line data structure
struct LineData {
    int lineNum;
    wchar_t* text;
};

// Result structure
struct ReadResult {
    bool success;
    char errorMsg[256];
    DWORD pid;
    int totalLines;
    int displayedLines;
    const char* mode;
    LineData* lines;
    int lineCount;
};

//////////////////////////////////////////////////////////////////////////////
// Helper Functions

// Trim trailing whitespace from a wide string
void TrimRight(wchar_t* str, int len) {
    while (len > 0 && (str[len - 1] == L' ' || str[len - 1] == L'\0')) {
        len--;
    }
    str[len] = L'\0';
}

// Escape special characters for JSON and print
void PrintJsonString(const wchar_t* str) {
    printf("\"");
    for (const wchar_t* p = str; *p; p++) {
        switch (*p) {
            case L'"':  printf("\\\""); break;
            case L'\\': printf("\\\\"); break;
            case L'\b': printf("\\b"); break;
            case L'\f': printf("\\f"); break;
            case L'\n': printf("\\n"); break;
            case L'\r': printf("\\r"); break;
            case L'\t': printf("\\t"); break;
            default:
                if (*p >= 32 && *p < 127) {
                    printf("%c", (char)*p);
                } else if (*p >= 127) {
                    char utf8[8];
                    int len = WideCharToMultiByte(CP_UTF8, 0, p, 1, utf8, sizeof(utf8), NULL, NULL);
                    if (len > 0) {
                        utf8[len] = '\0';
                        printf("%s", utf8);
                    } else {
                        printf("\\u%04x", (unsigned int)*p);
                    }
                } else {
                    printf("\\u%04x", (unsigned int)*p);
                }
                break;
        }
    }
    printf("\"");
}

// Print error as JSON
void PrintError(const char* msg) {
    printf("{\"error\": \"%s\"}\n", msg);
}

// Print help message
void PrintHelp() {
    printf("Console Reader Tool - Read console output from another process\n\n");
    printf("Usage: consoleread.exe -pid <PID> [-head <N>] [-tail <N>] [-h]\n\n");
    printf("Arguments:\n");
    printf("  -pid <PID>    Target process ID (required)\n");
    printf("  -head <N>     Display first N lines\n");
    printf("  -tail <N>     Display last N lines\n");
    printf("  -h, --help    Show this help message\n\n");
    printf("Note: -head and -tail cannot be used together.\n");
    printf("      If neither is specified, all content is displayed.\n\n");
    printf("Output: JSON format with line numbers and text content.\n");
}

// Free result memory
void FreeResult(ReadResult* result) {
    if (result->lines) {
        for (int i = 0; i < result->lineCount; i++) {
            if (result->lines[i].text) {
                free(result->lines[i].text);
            }
        }
        free(result->lines);
        result->lines = NULL;
    }
}

// Print result as JSON
void PrintResult(const ReadResult* result) {
    if (!result->success) {
        PrintError(result->errorMsg);
        return;
    }

    printf("{\n");
    printf("  \"pid\": %lu,\n", result->pid);
    printf("  \"total_lines\": %d,\n", result->totalLines);
    printf("  \"displayed_lines\": %d,\n", result->displayedLines);
    printf("  \"mode\": \"%s\",\n", result->mode);
    printf("  \"lines\": [\n");

    for (int i = 0; i < result->lineCount; i++) {
        printf("    {\"num\": %d, \"text\": ", result->lines[i].lineNum);
        PrintJsonString(result->lines[i].text);
        printf("}%s\n", (i < result->lineCount - 1) ? "," : "");
    }

    printf("  ]\n");
    printf("}\n");
}

//////////////////////////////////////////////////////////////////////////////
// Argument Parsing

bool ParseArgs(int argc, char* argv[], Config* config) {
    memset(config, 0, sizeof(Config));
    config->pid = 0;
    config->headLines = -1;
    config->tailLines = -1;
    config->showHelp = false;
    config->hasError = false;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            config->showHelp = true;
            return true;
        }
        else if (strcmp(argv[i], "-pid") == 0) {
            if (i + 1 >= argc) {
                config->hasError = true;
                strcpy_s(config->errorMsg, "-pid requires a value");
                return false;
            }
            config->pid = (DWORD)atoi(argv[++i]);
            if (config->pid == 0) {
                config->hasError = true;
                strcpy_s(config->errorMsg, "Invalid PID value");
                return false;
            }
        }
        else if (strcmp(argv[i], "-head") == 0) {
            if (i + 1 >= argc) {
                config->hasError = true;
                strcpy_s(config->errorMsg, "-head requires a value");
                return false;
            }
            config->headLines = atoi(argv[++i]);
            if (config->headLines <= 0) {
                config->hasError = true;
                strcpy_s(config->errorMsg, "Invalid -head value, must be positive");
                return false;
            }
        }
        else if (strcmp(argv[i], "-tail") == 0) {
            if (i + 1 >= argc) {
                config->hasError = true;
                strcpy_s(config->errorMsg, "-tail requires a value");
                return false;
            }
            config->tailLines = atoi(argv[++i]);
            if (config->tailLines <= 0) {
                config->hasError = true;
                strcpy_s(config->errorMsg, "Invalid -tail value, must be positive");
                return false;
            }
        }
        else {
            config->hasError = true;
            sprintf_s(config->errorMsg, "Unknown argument: %s", argv[i]);
            return false;
        }
    }

    // Validate
    if (!config->showHelp && config->pid == 0) {
        config->hasError = true;
        strcpy_s(config->errorMsg, "Missing required argument: -pid");
        return false;
    }

    if (config->headLines > 0 && config->tailLines > 0) {
        config->hasError = true;
        strcpy_s(config->errorMsg, "-head and -tail cannot be used together");
        return false;
    }

    return true;
}

//////////////////////////////////////////////////////////////////////////////
// Console Reading - Collect data to memory first

void ReadConsoleContent(const Config* config, ReadResult* result) {
    memset(result, 0, sizeof(ReadResult));
    result->pid = config->pid;

    // Free current console if attached
    FreeConsole();

    // Attach to target process console
    if (!AttachConsole(config->pid)) {
        DWORD err = GetLastError();
        result->success = false;
        if (err == ERROR_INVALID_HANDLE) {
            sprintf_s(result->errorMsg, "Process %lu does not have a console", config->pid);
        } else if (err == ERROR_ACCESS_DENIED) {
            sprintf_s(result->errorMsg, "Access denied to process %lu console", config->pid);
        } else if (err == ERROR_INVALID_PARAMETER) {
            sprintf_s(result->errorMsg, "Process %lu not found", config->pid);
        } else {
            sprintf_s(result->errorMsg, "Failed to attach to console (error %lu)", err);
        }
        // Reattach to parent console
        AttachConsole(ATTACH_PARENT_PROCESS);
        return;
    }

    // Get console output handle
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hConsole == INVALID_HANDLE_VALUE || hConsole == NULL) {
        FreeConsole();
        AttachConsole(ATTACH_PARENT_PROCESS);
        result->success = false;
        strcpy_s(result->errorMsg, "Failed to get console handle");
        return;
    }

    // Get console screen buffer info
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    if (!GetConsoleScreenBufferInfo(hConsole, &csbi)) {
        FreeConsole();
        AttachConsole(ATTACH_PARENT_PROCESS);
        result->success = false;
        strcpy_s(result->errorMsg, "Failed to get console buffer info");
        return;
    }

    int bufferWidth = csbi.dwSize.X;
    int cursorY = csbi.dwCursorPosition.Y;

    // Calculate actual content lines (up to cursor position)
    int totalLines = cursorY + 1;

    // Calculate start and count based on head/tail
    int startLine = 0;
    int lineCount = totalLines;
    const char* mode = "all";

    if (config->headLines > 0) {
        lineCount = min(config->headLines, totalLines);
        mode = "head";
    }
    else if (config->tailLines > 0) {
        lineCount = min(config->tailLines, totalLines);
        startLine = totalLines - lineCount;
        mode = "tail";
    }

    // Allocate lines array
    result->lines = (LineData*)malloc(lineCount * sizeof(LineData));
    if (!result->lines) {
        FreeConsole();
        AttachConsole(ATTACH_PARENT_PROCESS);
        result->success = false;
        strcpy_s(result->errorMsg, "Memory allocation failed");
        return;
    }
    memset(result->lines, 0, lineCount * sizeof(LineData));

    // Allocate buffer for reading one line
    wchar_t* lineBuffer = (wchar_t*)malloc((bufferWidth + 1) * sizeof(wchar_t));
    if (!lineBuffer) {
        free(result->lines);
        result->lines = NULL;
        FreeConsole();
        AttachConsole(ATTACH_PARENT_PROCESS);
        result->success = false;
        strcpy_s(result->errorMsg, "Memory allocation failed");
        return;
    }

    // Read each line into memory
    for (int i = 0; i < lineCount; i++) {
        int lineNum = startLine + i;
        COORD coord = { 0, (SHORT)lineNum };
        DWORD charsRead = 0;

        memset(lineBuffer, 0, (bufferWidth + 1) * sizeof(wchar_t));

        if (ReadConsoleOutputCharacterW(hConsole, lineBuffer, bufferWidth, coord, &charsRead)) {
            lineBuffer[charsRead] = L'\0';
            TrimRight(lineBuffer, (int)charsRead);

            // Store line data
            result->lines[i].lineNum = lineNum + 1;
            size_t textLen = wcslen(lineBuffer) + 1;
            result->lines[i].text = (wchar_t*)malloc(textLen * sizeof(wchar_t));
            if (result->lines[i].text) {
                wcscpy_s(result->lines[i].text, textLen, lineBuffer);
            }
        } else {
            result->lines[i].lineNum = lineNum + 1;
            result->lines[i].text = (wchar_t*)malloc(sizeof(wchar_t));
            if (result->lines[i].text) {
                result->lines[i].text[0] = L'\0';
            }
        }
    }

    // Free temp buffer
    free(lineBuffer);

    // Store result metadata
    result->success = true;
    result->totalLines = totalLines;
    result->displayedLines = lineCount;
    result->mode = mode;
    result->lineCount = lineCount;

    // Disconnect from target console and reattach to parent
    FreeConsole();
    AttachConsole(ATTACH_PARENT_PROCESS);
}

//////////////////////////////////////////////////////////////////////////////
// Main

int main(int argc, char* argv[]) {
    // Set console output to UTF-8
    SetConsoleOutputCP(CP_UTF8);

    Config config;
    
    if (!ParseArgs(argc, argv, &config)) {
        if (config.hasError) {
            PrintError(config.errorMsg);
        }
        return 1;
    }

    if (config.showHelp) {
        PrintHelp();
        return 0;
    }

    ReadResult result;
    ReadConsoleContent(&config, &result);
    
    // Now output (after reattaching to parent console)
    PrintResult(&result);
    
    int exitCode = result.success ? 0 : 1;
    FreeResult(&result);
    
    return exitCode;
}

//////////////////////////////////////////////////////////////////////////////
// End of File
