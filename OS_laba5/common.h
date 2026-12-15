#pragma once

#define NOMINMAX
#include <windows.h>
#include <cstring>
#include <string>

constexpr const char* PIPE_NAME = "\\\\.\\pipe\\EmployeePipe";

struct employee {
    int num;
    char name[10];
    double hours;
};

enum class CommandType {
    READ_REQUEST,
    MODIFY_REQUEST,
    MODIFY_COMMIT,
    FINISH_ACCESS,
    EXIT
};

struct Request {
    CommandType type;
    int employeeId;
    employee data;
};

struct Response {
    bool found;
    employee data;
};

inline void setEmployeeName(employee& emp, const std::string& s) {
    std::memset(emp.name, 0, sizeof(emp.name));
    size_t len = s.size() < sizeof(emp.name) - 1 ? s.size() : sizeof(emp.name) - 1;
    std::memcpy(emp.name, s.data(), len);
    emp.name[len] = '\0';
}