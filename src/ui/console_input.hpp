#pragma once

// Построчный ввод с клавиатуры и проверка значений.
// Читаем и разбираем строку целиком. Такой ввод позволяет чередовать числа
// и текст с пробелами без вызова cin.ignore.

#include <charconv>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

// Конец ввода. Например, Ctrl+Z в Windows, Ctrl+D в Unix или конец файла.
class InputClosedException : public std::runtime_error
{
public:
    InputClosedException();
};

inline std::string ReadLine();

// Убирает пробелы и знаки табуляции по краям строки.
inline std::string Trim(const std::string& text);

inline bool TryParseInt(const std::string& text, int& value);

inline int ReadInt();

inline int ReadIntInRange(int low, int high);

inline long long ReadNonnegativeLongLong();

inline double ReadNonnegativeDouble();

// Для пустой строки возвращаем значение по умолчанию.
inline int ReadIntOrDefault(int default_value);

inline std::string ReadNonEmptyLine();

inline bool ReadYesNo();

#include "console_input.tpp"
