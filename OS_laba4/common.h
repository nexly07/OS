#pragma once
#define NOMINMAX
#include <windows.h>

constexpr int MAX_MSG_LEN = 20;

constexpr const char* MUTEX_NAME = "Lab4_QueueMutex";
constexpr const char* EMPTY_SEM_NAME = "Lab4_EmptySem";
constexpr const char* FULL_SEM_NAME = "Lab4_FullSem";
constexpr const char* READY_SEM_NAME = "Lab4_ReadySem";

struct QueueHeader {
    int capacity;
    int head;
    int tail;
};

struct Message {
    char text[MAX_MSG_LEN];
};

inline bool readHeader(HANDLE hFile, QueueHeader& header) {
    DWORD bytesRead = 0;
    SetFilePointer(hFile, 0, NULL, FILE_BEGIN);
    return ReadFile(hFile, &header, sizeof(QueueHeader), &bytesRead, NULL) &&
        bytesRead == sizeof(QueueHeader);
}

inline bool writeHeader(HANDLE hFile, const QueueHeader& header) {
    DWORD bytesWritten = 0;
    SetFilePointer(hFile, 0, NULL, FILE_BEGIN);
    return WriteFile(hFile, &header, sizeof(QueueHeader), &bytesWritten, NULL) &&
        bytesWritten == sizeof(QueueHeader);
}

inline bool readMessageAt(HANDLE hFile, int index, Message& msg) {
    DWORD bytesRead = 0;
    LONG offset = static_cast<LONG>(sizeof(QueueHeader) + index * sizeof(Message));
    SetFilePointer(hFile, offset, NULL, FILE_BEGIN);
    return ReadFile(hFile, &msg, sizeof(Message), &bytesRead, NULL) &&
        bytesRead == sizeof(Message);
}

inline bool writeMessageAt(HANDLE hFile, int index, const Message& msg) {
    DWORD bytesWritten = 0;
    LONG offset = static_cast<LONG>(sizeof(QueueHeader) + index * sizeof(Message));
    SetFilePointer(hFile, offset, NULL, FILE_BEGIN);
    return WriteFile(hFile, &msg, sizeof(Message), &bytesWritten, NULL) &&
        bytesWritten == sizeof(Message);
}