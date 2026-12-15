#include "common.h"

#include <deque>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <thread>
#include <vector>

struct SharedState {
    std::fstream file;
    std::mutex fileMutex;
    std::vector<int> recordIds;
    std::deque<std::shared_mutex> recordLocks;
};

void printFile(const std::string& filename) {
    std::ifstream in(filename, std::ios::binary);
    if (!in) {
        std::cerr << "Ошибка открытия файла для чтения.\n";
        return;
    }

    std::cout << "\n Содержимое файла \"" << filename << "\"\n";
    std::cout << std::left << std::setw(10) << "ID"
        << std::setw(15) << "Имя"
        << std::setw(10) << "Часы" << "\n";

    employee emp{};
    while (in.read(reinterpret_cast<char*>(&emp), sizeof(employee))) {
        std::cout << std::left << std::setw(10) << emp.num
            << std::setw(15) << emp.name
            << std::setw(10) << emp.hours << "\n";
    }
}

int findRecordIndex(SharedState& state, int id) {
    std::lock_guard<std::mutex> lock(state.fileMutex);
    for (size_t i = 0; i < state.recordIds.size(); ++i) {
        if (state.recordIds[i] == id) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

employee readRecordFromFile(SharedState& state, int index) {
    std::lock_guard<std::mutex> lock(state.fileMutex);
    employee emp{};
    state.file.clear();
    state.file.seekg(static_cast<std::streamoff>(index) * sizeof(employee), std::ios::beg);
    state.file.read(reinterpret_cast<char*>(&emp), sizeof(employee));
    return emp;
}

void writeRecordToFile(SharedState& state, int index, const employee& emp) {
    std::lock_guard<std::mutex> lock(state.fileMutex);
    state.file.clear();
    state.file.seekp(static_cast<std::streamoff>(index) * sizeof(employee), std::ios::beg);
    state.file.write(reinterpret_cast<const char*>(&emp), sizeof(employee));
    state.file.flush();
    state.recordIds[index] = emp.num;
}

void handleClient(HANDLE hPipe, SharedState* state) {
    BOOL connected = ConnectNamedPipe(hPipe, nullptr)
        ? TRUE
        : (GetLastError() == ERROR_PIPE_CONNECTED);

    if (!connected) {
        CloseHandle(hPipe);
        return;
    }

    while (true) {
        Request req{};
        DWORD bytesRead = 0;
        if (!ReadFile(hPipe, &req, sizeof(Request), &bytesRead, nullptr) ||
            bytesRead != sizeof(Request)) {
            break;
        }

        if (req.type == CommandType::EXIT) {
            break;
        }

        if (req.type == CommandType::READ_REQUEST) {
            int idx = findRecordIndex(*state, req.employeeId);
            Response resp{};
            DWORD bytesWritten = 0;

            if (idx == -1) {
                resp.found = false;
                WriteFile(hPipe, &resp, sizeof(Response), &bytesWritten, nullptr);
                continue;
            }

            std::shared_lock<std::shared_mutex> readLock(state->recordLocks[idx]);
            resp.found = true;
            resp.data = readRecordFromFile(*state, idx);

            if (!WriteFile(hPipe, &resp, sizeof(Response), &bytesWritten, nullptr)) {
                break;
            }

            Request finishReq{};
            if (!ReadFile(hPipe, &finishReq, sizeof(Request), &bytesRead, nullptr) ||
                bytesRead != sizeof(Request)) {
                break;
            }
        }
        else if (req.type == CommandType::MODIFY_REQUEST) {
            int idx = findRecordIndex(*state, req.employeeId);
            Response resp{};
            DWORD bytesWritten = 0;

            if (idx == -1) {
                resp.found = false;
                WriteFile(hPipe, &resp, sizeof(Response), &bytesWritten, nullptr);
                continue;
            }

            std::unique_lock<std::shared_mutex> writeLock(state->recordLocks[idx]);
            resp.found = true;
            resp.data = readRecordFromFile(*state, idx);

            if (!WriteFile(hPipe, &resp, sizeof(Response), &bytesWritten, nullptr)) {
                break;
            }

            Request commitReq{};
            if (!ReadFile(hPipe, &commitReq, sizeof(Request), &bytesRead, nullptr) ||
                bytesRead != sizeof(Request)) {
                break;
            }

            if (commitReq.type == CommandType::MODIFY_COMMIT) {
                writeRecordToFile(*state, idx, commitReq.data);
                Response ack{ true, commitReq.data };
                if (!WriteFile(hPipe, &ack, sizeof(Response), &bytesWritten, nullptr)) {
                    break;
                }
            }

            Request finishReq{};
            if (!ReadFile(hPipe, &finishReq, sizeof(Request), &bytesRead, nullptr) ||
                bytesRead != sizeof(Request)) {
                break;
            }
        }
    }

    FlushFileBuffers(hPipe);
    DisconnectNamedPipe(hPipe);
    CloseHandle(hPipe);
}

int main() {
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);

    std::string filename;
    std::cout << "Введите имя бинарного файла: ";
    std::cin >> filename;

    int empCount = 0;
    std::cout << "Введите количество сотрудников: ";
    std::cin >> empCount;

    SharedState state;
    {
        std::ofstream out(filename, std::ios::binary | std::ios::trunc);
        if (!out) {
            std::cerr << "Не удалось создать файл.\n";
            return 1;
        }

        for (int i = 0; i < empCount; ++i) {
            employee emp{};
            std::string nameStr;
            std::cout << "\nСотрудник #" << (i + 1) << ":\n";
            std::cout << "  ID: ";
            std::cin >> emp.num;
            std::cout << "  Имя (до 9 символов): ";
            std::cin >> nameStr;
            setEmployeeName(emp, nameStr);
            std::cout << "  Отработанные часы: ";
            std::cin >> emp.hours;

            out.write(reinterpret_cast<const char*>(&emp), sizeof(employee));
            state.recordIds.push_back(emp.num);
            state.recordLocks.emplace_back();
        }
    }

    printFile(filename);

    state.file.open(filename, std::ios::binary | std::ios::in | std::ios::out);
    if (!state.file) {
        std::cerr << "Не удалось открыть файл для работы.\n";
        return 1;
    }

    int clientCount = 0;
    std::cout << "Введите количество процессов-клиентов: ";
    std::cin >> clientCount;

    std::vector<std::thread> workerThreads;
    workerThreads.reserve(clientCount);

    for (int i = 0; i < clientCount; ++i) {
        HANDLE hPipe = CreateNamedPipeA(
            PIPE_NAME,
            PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES,
            sizeof(Response),
            sizeof(Request),
            0,
            nullptr
        );

        if (hPipe == INVALID_HANDLE_VALUE) {
            std::cerr << "Ошибка CreateNamedPipe. Код: " << GetLastError() << "\n";
            return 1;
        }

        workerThreads.emplace_back(handleClient, hPipe, &state);
    }

    std::vector<HANDLE> clientProcesses;
    for (int i = 0; i < clientCount; ++i) {
        STARTUPINFOA si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        char cmdLine[] = "Client.exe";

        if (!CreateProcessA(
            nullptr,
            cmdLine,
            nullptr,
            nullptr,
            FALSE,
            CREATE_NEW_CONSOLE,
            nullptr,
            nullptr,
            &si,
            &pi)) {
            std::cerr << "Не удалось запустить Client.exe. Код: " << GetLastError() << "\n";
            continue;
        }

        CloseHandle(pi.hThread);
        clientProcesses.push_back(pi.hProcess);
    }

    std::cout << "Сервер запущен и обслуживает клиентов\n";

    for (HANDLE hProc : clientProcesses) {
        WaitForSingleObject(hProc, INFINITE);
        CloseHandle(hProc);
    }
    for (auto& t : workerThreads) {
        if (t.joinable()) {
            t.join();
        }
    }

    state.file.close();

    std::cout << "\nВсе клиенты завершили работу.";
    printFile(filename);

    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    std::cout << "Нажмите Enter для завершения работы сервера";
    std::cin.get();

    return 0;
}