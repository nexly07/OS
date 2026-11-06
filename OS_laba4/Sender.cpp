#include <cstring>
#include <iostream>
#include <limits>
#include <string>
#include "common.h"

int main(int argc, char* argv[]) {
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);

    if (argc < 2) {
        std::cerr << "Использование: Sender.exe <имя_файла>\n";
        system("pause");
        return 1;
    }

    std::string filename = argv[1];

    HANDLE hFile = CreateFileA(
        filename.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );
    if (hFile == INVALID_HANDLE_VALUE) {
        std::cerr << "Не удалось открыть файл \"" << filename
            << "\". Код ошибки: " << GetLastError() << "\n";
        system("pause");
        return 1;
    }

    HANDLE hMutex = OpenMutexA(SYNCHRONIZE, FALSE, MUTEX_NAME);
    HANDLE hEmptySem = OpenSemaphoreA(SYNCHRONIZE, FALSE, EMPTY_SEM_NAME);
    HANDLE hFullSem = OpenSemaphoreA(SEMAPHORE_MODIFY_STATE, FALSE, FULL_SEM_NAME);
    HANDLE hReadySem = OpenSemaphoreA(SEMAPHORE_MODIFY_STATE, FALSE, READY_SEM_NAME);

    if (!hMutex || !hEmptySem || !hFullSem || !hReadySem) {
        std::cerr << "Не удалось открыть объекты синхронизации.\n";
        CloseHandle(hFile);
        system("pause");
        return 1;
    }

    ReleaseSemaphore(hReadySem, 1, NULL);
    std::cout << "Sender подключён к файлу: " << filename << "\n";

    while (true) {
        std::cout << "\nКоманды Sender: [1] Отправить сообщение  [2] Выход\n> ";
        int choice = 0;
        if (!(std::cin >> choice)) {
            std::cin.clear();
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            continue;
        }
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');

        if (choice == 1) {
            std::string input;
            std::cout << "Введите сообщение (меньше " << MAX_MSG_LEN << " символов): ";
            std::getline(std::cin, input);

            if (input.length() >= MAX_MSG_LEN) {
                std::cout << "Ошибка: длина сообщения должна быть меньше "
                    << MAX_MSG_LEN << " символов.\n";
                continue;
            }

            Message msg{};
            std::memset(msg.text, 0, MAX_MSG_LEN);
            std::memcpy(msg.text, input.c_str(), input.size());

            std::cout << "Ожидание свободного места в файле...\n";
            WaitForSingleObject(hEmptySem, INFINITE);
            WaitForSingleObject(hMutex, INFINITE);

            QueueHeader header{};
            readHeader(hFile, header);
            writeMessageAt(hFile, header.tail, msg);
            header.tail = (header.tail + 1) % header.capacity;
            writeHeader(hFile, header);

            ReleaseMutex(hMutex);
            ReleaseSemaphore(hFullSem, 1, NULL);

            std::cout << "Сообщение отправлено.\n";
        }
        else if (choice == 2) {
            break;
        }
        else {
            std::cout << "Неизвестная команда.\n";
        }
    }

    CloseHandle(hReadySem);
    CloseHandle(hFullSem);
    CloseHandle(hEmptySem);
    CloseHandle(hMutex);
    CloseHandle(hFile);

    return 0;
}