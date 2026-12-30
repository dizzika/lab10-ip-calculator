// Лабораторна робота № 10. Калькулятор IP-мереж.
// Виконав: Чирва В. І., гр. КІ-23-2/9-80
// Компіляція: g++ -std=c++20 calc.cpp -o calc
#include "subnet.hpp"

#include <iomanip>
#include <iostream>
#include <vector>

struct Settings {
    std::string network = "192.168.1.0/24";  // значення за замовчуванням
    std::string subnetMask = "26";
    bool help = false;
};

void printHelp() {
    const Settings def;
    std::cout << "Калькулятор ділить мережу IPv4 на підмережі.\n\n"
                 "Запуск:\n"
                 "  ./calc 10.0.0.0/22 26\n"
                 "  ./calc --network=10.0.0.0/22 --subnetMask=26\n\n"
                 "Прапори:\n"
                 "  --network=...     мережа з маскою, типово " << def.network << "\n"
                 "  --subnetMask=...  нова маска, типово " << def.subnetMask << "\n"
                 "  --help            ця довідка, типово вимкнена\n\n"
                 "Маску можна писати як 26 або як 255.255.255.192.\n";
}

// Якщо arg має вигляд name=значення, записує значення у target.
bool readFlag(std::string_view arg, std::string_view name, std::string& target) {
    if (!arg.starts_with(name) || !arg.substr(name.size()).starts_with('=')) return false;
    target = arg.substr(name.size() + 1);
    return true;
}

Settings readSettings(const std::vector<std::string_view>& args) {
    Settings s;
    std::vector<std::string_view> plain;  // аргументи без прапорів
    for (std::string_view arg : args) {
        if (arg == "--help") s.help = true;
        else if (readFlag(arg, "--network", s.network)) continue;
        else if (readFlag(arg, "--subnetMask", s.subnetMask)) continue;
        else if (arg.starts_with("--"))
            throw std::invalid_argument("невідомий прапор " + std::string(arg));
        else plain.push_back(arg);
    }
    if (s.help || plain.empty()) return s;
    if (plain.size() != 2 || args.size() != 2)
        throw std::invalid_argument("потрібні два аргументи: мережа і нова маска");
    s.network = plain[0];
    s.subnetMask = plain[1];
    return s;
}

void printReport(const Subnet& big, int newPrefix) {
    const std::string line(34, '-');
    const std::uint64_t count = subnetCount(big, newPrefix);
    std::cout << "Вхідна мережа: " << big.text()
              << "\nНова маска підмережі: /" << newPrefix << '\n' << line
              << "\nКількість підмереж: " << count
              << "\nКількість хостів в одній підмережі: "
              << Subnet{big.net, newPrefix}.hosts() << '\n' << line << '\n';

    // Заголовок вирівняно пробілами: setw рахує байти, а кирилиця займає по два.
    std::cout << "Підмережа           Перший Хост      Останній Хост    Broadcast\n"
              << std::string(68, '-') << '\n' << std::left;
    forEachSubnet(big, newPrefix, [](const Subnet& s) {
        std::cout << std::setw(20) << s.text()
                  << std::setw(17) << toText(s.firstHost())
                  << std::setw(17) << toText(s.lastHost())
                  << (s.tiny() ? "-" : toText(s.broadcast())) << '\n';
    });
}

int main(int argc, char* argv[]) try {
    const Settings s = readSettings({argv + 1, argv + argc});
    if (s.help) {
        printHelp();
        return 0;
    }
    printReport(parseCidr(s.network), parseMask(s.subnetMask));
    return 0;
} catch (const std::exception& e) {
    std::cerr << "Помилка: " << e.what() << "\nДовідка: ./calc --help\n";
    return 1;
}
