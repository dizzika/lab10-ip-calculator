#pragma once
#include <bit>
#include <charconv>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

// Адреса IPv4 як одне 32-бітне число: 192.168.1.0 -> 0xC0A80100
using Addr = std::uint32_t;

// Перетворює весь текст на число від 0 до max, інакше - помилка.
inline int parseNumber(std::string_view text, int max, const char* what) {
    int value = -1;
    const char* end = text.data() + text.size();
    const auto [stop, err] = std::from_chars(text.data(), end, value);
    if (err != std::errc{} || stop != end || value < 0 || value > max)
        throw std::invalid_argument(std::string(what) + ": \"" + std::string(text) +
                                    "\", потрібно число від 0 до " + std::to_string(max));
    return value;
}

inline Addr parseAddr(std::string_view text) {
    Addr addr = 0;
    for (int i = 0; i < 4; ++i) {
        const auto dot = i < 3 ? text.find('.') : text.size();
        if (dot == std::string_view::npos)
            throw std::invalid_argument("адреса має складатися з 4 чисел через крапку");
        addr = addr << 8 | parseNumber(text.substr(0, dot), 255, "неправильний октет");
        text.remove_prefix(i < 3 ? dot + 1 : dot);
    }
    return addr;
}

inline std::string toText(Addr a) {
    return std::to_string(a >> 24) + '.' + std::to_string(a >> 16 & 255) + '.' +
           std::to_string(a >> 8 & 255) + '.' + std::to_string(a & 255);
}

// /26 -> 255.255.255.192. Зсув на 32 біти в C++ не визначений, тому /0 окремо.
inline Addr maskBits(int prefix) {
    return prefix == 0 ? 0 : ~Addr{0} << (32 - prefix);
}

// Приймає обидва формати маски: "26" і "255.255.255.192".
inline int parseMask(std::string_view text) {
    if (text.find('.') == std::string_view::npos)
        return parseNumber(text, 32, "неправильна маска");
    const Addr mask = parseAddr(text);
    const int ones = std::countl_one(mask);
    if (mask != maskBits(ones))
        throw std::invalid_argument("у масці " + std::string(text) +
                                    " одиниці мають іти підряд");
    return ones;
}

struct Subnet {
    Addr net = 0;
    int prefix = 0;

    // Мережі /31 і /32 не мають окремих адрес мережі та broadcast.
    bool tiny() const { return prefix >= 31; }
    Addr broadcast() const { return net | ~maskBits(prefix); }
    Addr firstHost() const { return tiny() ? net : net + 1; }
    Addr lastHost() const { return tiny() ? broadcast() : broadcast() - 1; }
    std::uint64_t hosts() const {
        const std::uint64_t all = std::uint64_t{1} << (32 - prefix);
        return tiny() ? all : all - 2;
    }
    std::string text() const { return toText(net) + '/' + std::to_string(prefix); }
};

// "10.0.0.0/22" -> Subnet. Біти хоста відкидаються: 10.0.0.7/22 -> 10.0.0.0/22
inline Subnet parseCidr(std::string_view text) {
    const auto slash = text.find('/');
    if (slash == std::string_view::npos)
        throw std::invalid_argument("вкажіть маску через \"/\", наприклад 10.0.0.0/22");
    const int prefix = parseMask(text.substr(slash + 1));
    return {parseAddr(text.substr(0, slash)) & maskBits(prefix), prefix};
}

// На скільки підмереж /newPrefix ділиться мережа.
inline std::uint64_t subnetCount(const Subnet& big, int newPrefix) {
    if (newPrefix < big.prefix)
        throw std::invalid_argument("нова маска /" + std::to_string(newPrefix) +
                                    " коротша за маску мережі /" +
                                    std::to_string(big.prefix));
    return std::uint64_t{1} << (newPrefix - big.prefix);
}

// Викликає action для кожної підмережі по черзі.
template <class Action>
void forEachSubnet(const Subnet& big, int newPrefix, Action action) {
    const std::uint64_t count = subnetCount(big, newPrefix);
    const std::uint64_t step = std::uint64_t{1} << (32 - newPrefix);
    for (std::uint64_t i = 0; i < count; ++i)
        action(Subnet{static_cast<Addr>(big.net + i * step), newPrefix});
}
