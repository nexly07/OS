#include "common.h"

#include <iostream>
#include <limits>
#include <string>

void waitForEnter(const std::string& prompt) {
    std::cout << prompt;
    std::string dummy;
    std::getline(std::cin, dummy);
}

void clearInputLine() {
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
}

void printEmployee(const employee& emp) {
    std::cout << "\nПолучена запись:\n"
        << "  ID:   " << emp.num << "\n"
        << "  Имя:  " << emp.name << "\n"
        << "  Часы: " << emp.hours << "\n\n";
}

int main() {
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);

    HANDLE hPipe = INVALID_HANDLE_VALUE;
    while (true) {
        hPipe = CreateFileA(
            PIPE_NAME,
            GENERIC_READ | GENERIC_WRITE,
            0,
            nullptr,
            OPEN_EXISTING,
            0,
            nullptr
        );

        if (hPipe != INVALID_HANDLE_VALUE) {
            break;
        }

        if (GetLastError() != ERROR_PIPE_BUSY) {
            std::cerr << "Не удалось подключиться к каналу. Код: " << GetLastError() << "\n";
            system("pause");
            return 1;
        }

        if (!WaitNamedPipeA(PIPE_NAME, 5000)) {
            std::cerr << "Таймаут ожидания канала.\n";
            system("pause");
            return 1;
        }
    }

    DWORD mode = PIPE_READMODE_MESSAGE;
    SetNamedPipeHandleState(hPipe, &mode, nullptr, nullptr);

    std::cout << "Подключение к серверу установлено.\n";

    while (true) {
        std::cout << "\nВыберите операцию:\n"
            << "  1 - Модификация записи файла\n"
            << "  2 - Чтение записи файла\n"
            << "  3 - Выход\n"
            << "Ваш выбор: ";

        int choice = 0;
        if (!(std::cin >> choice)) {
            std::cin.clear();
            clearInputLine();
            continue;
        }

        if (choice == 3) {
            Request req{};
            req.type = CommandType::EXIT;
            DWORD bytesWritten = 0;
            WriteFile(hPipe, &req, sizeof(Request), &bytesWritten, nullptr);
            break;
        }

        if (choice == 1) {
            int id = 0;
            std::cout << "Введите ID сотрудника: ";
            std::cin >> id;

            Request req{};
            req.type = CommandType::MODIFY_REQUEST;
            req.employeeId = id;

            DWORD bytesWritten = 0;
            DWORD bytesRead = 0;
            std::cout << "Отправка запроса на сервер (ожидание доступа к записи)\n";
            if (!WriteFile(hPipe, &req, sizeof(Request), &bytesWritten, nullptr)) {
                std::cerr << "Ошибка отправки запроса.\n";
                break;
            }

            Response resp{};
            if (!ReadFile(hPipe, &resp, sizeof(Response), &bytesRead, nullptr) ||
                bytesRead != sizeof(Response)) {
                std::cerr << "Ошибка получения ответа от сервера.\n";
                break;
            }

            if (!resp.found) {
                std::cout << "Сотрудник с ID " << id << " не найден.\n";
                continue;
            }

            printEmployee(resp.data);

            employee updated{};
            std::string nameStr;
            std::cout << "Введите новые значения полей:\n";
            std::cout << "  Новый ID: ";
            std::cin >> updated.num;
            std::cout << "  Новое имя (до 9 символов): ";
            std::cin >> nameStr;
            setEmployeeName(updated, nameStr);
            std::cout << "  Новое количество часов: ";
            std::cin >> updated.hours;
            clearInputLine();

            waitForEnter("Нажмите Enter для отправки измененной записи на сервер");

            Request commitReq{};
            commitReq.type = CommandType::MODIFY_COMMIT;
            commitReq.employeeId = id;
            commitReq.data = updated;

            if (!WriteFile(hPipe, &commitReq, sizeof(Request), &bytesWritten, nullptr)) {
                std::cerr << "Ошибка отправки измененной записи.\n";
                break;
            }

            Response ack{};
            if (!ReadFile(hPipe, &ack, sizeof(Response), &bytesRead, nullptr)) {
                std::cerr << "Ошибка подтверждения записи от сервера.\n";
                break;
            }
            std::cout << "Запись успешно обновлена на сервере.\n";

            waitForEnter("Нажмите Enter для завершения доступа к записи");

            Request finishReq{};
            finishReq.type = CommandType::FINISH_ACCESS;
            WriteFile(hPipe, &finishReq, sizeof(Request), &bytesWritten, nullptr);

        }
        else if (choice == 2) {
            int id = 0;
            std::cout << "Введите ID сотрудника: ";
            std::cin >> id;
            clearInputLine();

            Request req{};
            req.type = CommandType::READ_REQUEST;
            req.employeeId = id;

            DWORD bytesWritten = 0;
            DWORD bytesRead = 0;
            std::cout << "Отправка запроса на сервер (ожидание доступа к записи)\n";
            if (!WriteFile(hPipe, &req, sizeof(Request), &bytesWritten, nullptr)) {
                std::cerr << "Ошибка отправки запроса.\n";
                break;
            }

            Response resp{};
            if (!ReadFile(hPipe, &resp, sizeof(Response), &bytesRead, nullptr) ||
                bytesRead != sizeof(Response)) {
                std::cerr << "Ошибка получения ответа от сервера.\n";
                break;
            }

            if (!resp.found) {
                std::cout << "Сотрудник с ID " << id << " не найден.\n";
                continue;
            }

            printEmployee(resp.data);

            waitForEnter("Нажмите Enter для завершения доступа к записи");

            Request finishReq{};
            finishReq.type = CommandType::FINISH_ACCESS;
            WriteFile(hPipe, &finishReq, sizeof(Request), &bytesWritten, nullptr);
        }
        else {
            std::cout << "Некорректный выбор.\n";
        }
    }

    CloseHandle(hPipe);
    return 0;
}