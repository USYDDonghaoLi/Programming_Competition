#ifndef CP_FAST_IO_HPP
#define CP_FAST_IO_HPP
#include <algorithm>
#include <vector>
#if __has_include(<charconv>)
#include <charconv>
#endif
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>

namespace cp {

// Replace value with a strictly smaller candidate. Return true only on assignment.
template<class T>
constexpr bool chmin(T& value, const T& candidate) {
    if (candidate < value) {
        value = candidate;
        return true;
    }
    return false;
}

// Replace value with a strictly larger candidate. Return true only on assignment.
template<class T>
constexpr bool chmax(T& value, const T& candidate) {
    if (value < candidate) {
        value = candidate;
        return true;
    }
    return false;
}

// Strict C++17 libraries can omit the 128-bit specializations of make_unsigned.
template<class T>
struct FastIOWord { using type = std::make_unsigned_t<T>; };
template<>
struct FastIOWord<__int128> { using type = unsigned __int128; };
template<>
struct FastIOWord<unsigned __int128> { using type = unsigned __int128; };

// Buffered batch I/O. Use one reader per stream. Do not mix with cin or scanf.
class FastInput {
    static constexpr std::size_t capacity = 1u << 16;
    std::FILE* file;
    unsigned char buffer[capacity];
    std::size_t at = 0, end = 0;

    // Consume one unsigned byte or return EOF without treating byte 255 as EOF.
    int next() {
        if (at == end) {
            end = std::fread(buffer, 1, capacity, file);
            at = 0;
            if (!end) return EOF;
        }
        return buffer[at++];
    }

    // Skip ASCII whitespace and return the first byte of the next token.
    int start() {
        int c;
        do { c = next(); } while (c != EOF && c <= 32);
        return c;
    }

public:
    // Bind to a readable FILE without taking ownership. Defaults to standard input.
    explicit FastInput(std::FILE* source = stdin) : file(source) {}

    // Read a whitespace-separated decimal integer fitting T. Return false at EOF.
    // Accumulate unsigned magnitude so the minimum signed value is representable.
    template<class T>
    bool read(T& out) {
        static_assert(std::numeric_limits<T>::is_integer && !std::is_same_v<T, bool>);
        using U = typename FastIOWord<T>::type;
        int c = start();
        const bool neg = c == '-';
        if (neg || c == '+') c = next();
        if (c < '0' || c > '9' || (neg && !std::numeric_limits<T>::is_signed)) return false;
        U value = 0;
        do {
            value = static_cast<U>(value * 10 + (c - '0'));
            c = next();
        } while (c >= '0' && c <= '9');
        if (c != EOF) --at;
        if constexpr (std::numeric_limits<T>::is_signed) {
            if (neg && value) {
                out = static_cast<T>(-static_cast<T>(value - 1) - 1);
                return true;
            }
        }
        out = static_cast<T>(value);
        return true;
    }

    // Read count integers into an existing vector. Retain its capacity across
    // test cases. On EOF return false and keep the successfully read prefix.
    template<class T>
    bool read_array(std::vector<T>& values, std::size_t count) {
        values.resize(count);
        for (std::size_t i = 0; i < count; ++i) {
            if (!read(values[i])) { values.resize(i); return false; }
        }
        return true;
    }

    // Read a nonempty whitespace-delimited token into a reused string, or return false at EOF.
    bool read(std::string& token) {
        int c = start();
        if (c == EOF) return false;
        token.clear();
        do { token.push_back(static_cast<char>(c)); c = next(); } while (c > 32);
        if (c != EOF) --at;
        return true;
    }

    // Read the remainder of the current line, stripping LF or CRLF. Empty lines are valid.
    bool line(std::string& text) {
        int c = next();
        if (c == EOF) return false;
        text.clear();
        while (c != EOF && c != '\n') { text.push_back(static_cast<char>(c)); c = next(); }
        if (!text.empty() && text.back() == '\r') text.pop_back();
        return true;
    }
};

class FastOutput {
    static constexpr std::size_t capacity = 1u << 16;
    std::FILE* file;
    char buffer[capacity];
    std::size_t used = 0;

    // Send all buffered bytes to a writable contest stream.
    void drain() {
        if (used) std::fwrite(buffer, 1, used, file);
        used = 0;
    }

public:
    // Bind to a writable FILE that outlives the writer. Defaults to standard output.
    explicit FastOutput(std::FILE* target = stdout) : file(target) {}
    // Prevent copies that would flush a second copy of the buffered bytes.
    FastOutput(const FastOutput&) = delete;
    // Keep each buffer attached to a single stream.
    FastOutput& operator=(const FastOutput&) = delete;
    // Write any remaining bytes at scope exit.
    ~FastOutput() { drain(); }

    // Send pending output immediately, including the FILE buffer.
    void flush() { drain(); std::fflush(file); }

    // Append a single character in amortized O(1).
    void put(char c) {
        if (used == capacity) drain();
        buffer[used++] = c;
    }

    // Append the supplied text without an implicit newline.
    void write(std::string_view s) {
        while (!s.empty()) {
            if (used == capacity) drain();
            const auto n = std::min(s.size(), capacity - used);
            std::memcpy(buffer + used, s.data(), n);
            used += n;
            s.remove_prefix(n);
        }
    }

    // Print a range of integers with one trailing line break, including empty ranges.
    template<class Range>
    void write_array(const Range& values, char sep = ' ') {
        bool first = true;
        for (auto value : values) {
            if (!first) put(sep);
            write_int(value);
            first = false;
        }
        put('\n');
    }

    // Write a decimal integer directly into the buffer, with an optional separator.
    // Keep the portable digit loop for 128-bit values and older standard libraries.
    template<class T>
    void write_int(T value, char sep = 0) {
        static_assert(std::numeric_limits<T>::is_integer && !std::is_same_v<T, bool>);
        using U = typename FastIOWord<T>::type;
        char digits[3 * sizeof(T) + 1];
        // Reserve space for both the sign and the separator before conversion.
        if (used > capacity - sizeof(digits) - 2) drain();
        U x = static_cast<U>(value);
        if constexpr (std::numeric_limits<T>::is_signed) {
            if (value < 0) { buffer[used++] = '-'; x = static_cast<U>(U(0) - x); }
        }
#if __has_include(<charconv>)
        if constexpr (sizeof(U) <= 8) {
            using Word = std::conditional_t<(sizeof(U) <= 4), unsigned, unsigned long long>;
            char* first = buffer + used;
            const auto end = std::to_chars(first, first + sizeof(digits), static_cast<Word>(x));
            used = static_cast<std::size_t>(end.ptr - buffer);
        } else
#endif
        {
            int n = 0;
            do {
                digits[n++] = static_cast<char>('0' + x % 10);
                x = static_cast<U>(x / 10);
            } while (x);
            while (n) buffer[used++] = digits[--n];
        }
        if (sep) buffer[used++] = sep;
    }
};
// For noninteractive programs, create one FastIO io and use io.in/io.out
// across all test cases. Keep the streams alive until the object is destroyed.
struct FastIO {
    FastInput in;
    FastOutput out;
    // Supply optional FILE streams without transferring ownership.
    explicit FastIO(std::FILE* source = stdin, std::FILE* target = stdout)
        : in(source), out(target) {}
};

} // namespace cp

#endif  // CP_FAST_IO_HPP
