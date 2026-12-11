// Реализация построчного ввода. Подключается в конце console_input.hpp.
// Функции не шаблонные, поэтому помечены inline (файл подключается во многие единицы трансляции).

inline InputClosedException::InputClosedException()
    : std::runtime_error("input closed") {}

inline std::string ReadLine()
{
    std::string line;
    if (!std::getline(std::cin, line))
        throw InputClosedException();

    if (!line.empty() && line.back() == '\r')
        line.pop_back();
    return line;
}

inline std::string Trim(const std::string& text)
{
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && (text[begin] == ' ' || text[begin] == '\t'))
        begin++;
    while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t'))
        end--;
    return text.substr(begin, end - begin);
}

inline bool TryParseInt(const std::string& text, int& value)
{
    try
    {
        std::size_t used = 0;
        value = std::stoi(text, &used);
        return used == text.size();
    }
    catch (const std::exception&)
    {
        return false;
    }
}

inline int ReadInt()
{
    while (true)
    {
        int value;
        if (TryParseInt(Trim(ReadLine()), value))
            return value;

        std::cout << "Invalid input. Enter number: ";
    }
}

inline int ReadIntInRange(int low, int high)
{
    while (true)
    {
        int value = ReadInt();
        if (value >= low && value <= high)
            return value;

        std::cout << "Enter number from " << low << " to " << high << ": ";
    }
}

inline long long ReadNonnegativeLongLong()
{
    while (true)
    {
        const auto text = Trim(ReadLine());
        long long value = 0;
        const char* end = text.data() + text.size();
        const auto result = std::from_chars(text.data(), end, value);
        if (result.ec == std::errc{} && result.ptr == end && value >= 0)
            return value;

        std::cout << "Invalid input. Enter a nonnegative integer: ";
    }
}

inline double ReadNonnegativeDouble()
{
    while (true)
    {
        const auto text = Trim(ReadLine());
        try
        {
            std::size_t used = 0;
            const double value = std::stod(text, &used);
            if (used == text.size() && std::isfinite(value) && value >= 0.0)
                return value;
        }
        catch (const std::invalid_argument&)
        {
            // После обработки ошибки повторяем запрос.
        }
        catch (const std::out_of_range&)
        {
            // После обработки ошибки повторяем запрос.
        }

        std::cout << "Invalid input. Enter a finite nonnegative number (use a decimal point): ";
    }
}

inline int ReadIntOrDefault(int default_value)
{
    while (true)
    {
        std::string line = Trim(ReadLine());
        if (line.empty())
            return default_value;

        int value;
        if (TryParseInt(line, value))
            return value;

        std::cout << "Invalid input. Enter number (or empty for " << default_value << "): ";
    }
}

inline std::string ReadNonEmptyLine()
{
    while (true)
    {
        std::string line = Trim(ReadLine());
        if (!line.empty())
            return line;

        std::cout << "Value must not be empty: ";
    }
}

inline bool ReadYesNo()
{
    while (true)
    {
        std::string line = Trim(ReadLine());
        if (line == "y" || line == "Y")
            return true;
        if (line == "n" || line == "N")
            return false;

        std::cout << "Enter y or n: ";
    }
}
