#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <vector>
#include "common.h"

int main() {
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);

    std::string filename;
    int capacity = 0;
    int senderCount = 0;

    int mode = 0;
    while (mode != 1 && mode != 2) {
        std::cout << "Выберите способ задания имени файла:\n"
            << "  1. Ввести с консоли\n"
            << "  2. Получить из переменной среды\n> ";
        if (!(std::cin >> mode)) {
            std::cin.clear();
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            mode = 0;
            continue;
        }
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    }

    if (mode == 1) {
        std::cout << "Введите имя бинарного файла: ";
        std::getline(std::cin, filename);
        if (filename.empty()) {
            std::cerr << "Ошибка: имя файла не может быть пустым.\n";
            return 1;
        }
    }
    else {
        const char* envName = "Starinskiy";
        char* envBuf = nullptr;
        size_t envLen = 0;

        errno_t err = _dupenv_s(&envBuf, &envLen, envName);
        if (err != 0 || envBuf == nullptr || envBuf[0] == '\0') {
            std::cerr << "Ошибка: переменная среды \"" << envName
                << "\" не существует или пуста.\n";
            if (envBuf != nullptr) {
                free(envBuf);
            }
            return 1;
        }

        filename = envBuf;
        free(envBuf);
        std::cout << "Имя файла из переменной среды \"" << envName
            << "\": " << filename << "\n";
    }

    std::cout << "Введите количество записей в бинарном файле: ";
    std::cin >> capacity;
    if (capacity <= 0) {
        std::cerr << "Ошибка: количество записей должно быть > 0.\n";
        return 1;
    }

    HANDLE hFile = CreateFileA(
        filename.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );
    if (hFile == INVALID_HANDLE_VALUE) {
        std::cerr << "Не удалось создать файл. Код ошибки: " << GetLastError() << "\n";
        return 1;
    }

    QueueHeader initHeader{ capacity, 0, 0 };
    writeHeader(hFile, initHeader);

    Message emptyMsg{};
    for (int i = 0; i < capacity; ++i) {
        writeMessageAt(hFile, i, emptyMsg);
    }

    std::cout << "Введите количество процессов Sender: ";
    std::cin >> senderCount;
    if (senderCount <= 0) {
        std::cerr << "Ошибка: количество процессов Sender должно быть > 0.\n";
        CloseHandle(hFile);
        return 1;
    }

    HANDLE hMutex = CreateMutexA(NULL, FALSE, MUTEX_NAME);
    HANDLE hEmptySem = CreateSemaphoreA(NULL, capacity, capacity, EMPTY_SEM_NAME);
    HANDLE hFullSem = CreateSemaphoreA(NULL, 0, capacity, FULL_SEM_NAME);
    HANDLE hReadySem = CreateSemaphoreA(NULL, 0, senderCount, READY_SEM_NAME);

    if (!hMutex || !hEmptySem || !hFullSem || !hReadySem) {
        std::cerr << "Ошибка создания объектов синхронизации.\n";
        CloseHandle(hFile);
        return 1;
    }

    std::vector<PROCESS_INFORMATION> senders;
    std::string cmdStr = "Sender.exe \"" + filename + "\"";

    for (int i = 0; i < senderCount; ++i) {
        STARTUPINFOA si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};

        std::vector<char> cmdBuf(cmdStr.begin(), cmdStr.end());
        cmdBuf.push_back('\0');

        if (!CreateProcessA(
            NULL,
            cmdBuf.data(),
            NULL,
            NULL,
            FALSE,
            CREATE_NEW_CONSOLE,
            NULL,
            NULL,
            &si,
            &pi)) {
            std::cerr << "Не удалось запустить Sender #" << (i + 1)
                << ". Код ошибки: " << GetLastError() << "\n";
        }
        else {
            senders.push_back(pi);
        }
    }

    std::cout << "Ожидание готовности всех процессов Sender...\n";
    for (size_t i = 0; i < senders.size(); ++i) {
        WaitForSingleObject(hReadySem, INFINITE);
    }
    std::cout << "Все процессы Sender готовы к работе.\n";

    while (true) {
        std::cout << "\nКоманды Receiver: [1] Прочитать сообщение  [2] Выход\n> ";
        int choice = 0;
        if (!(std::cin >> choice)) {
            std::cin.clear();
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            continue;
        }

        if (choice == 1) {
            std::cout << "Ожидание поступления сообщения...\n";
            WaitForSingleObject(hFullSem, INFINITE);
            WaitForSingleObject(hMutex, INFINITE);

            QueueHeader header{};
            Message msg{};
            readHeader(hFile, header);
            readMessageAt(hFile, header.head, msg);
            header.head = (header.head + 1) % header.capacity;
            writeHeader(hFile, header);

            ReleaseMutex(hMutex);
            ReleaseSemaphore(hEmptySem, 1, NULL);

            std::cout << "Получено сообщение: " << msg.text << "\n";
        }
        else if (choice == 2) {
            break;
        }
        else {
            std::cout << "Неизвестная команда.\n";
        }
    }

    for (auto& pi : senders) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    CloseHandle(hReadySem);
    CloseHandle(hFullSem);
    CloseHandle(hEmptySem);
    CloseHandle(hMutex);
    CloseHandle(hFile);

    return 0;
}
//   [Environment]::SetEnvironmentVariable("Starinskiy", "data.bin", "Machine")
//   [Environment]::SetEnvironmentVariable("Starinskiy", $null, "Machine")