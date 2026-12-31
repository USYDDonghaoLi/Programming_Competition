#ifndef CP_OFFLINE_INTEGER_SORT_HPP
#define CP_OFFLINE_INTEGER_SORT_HPP

#include <algorithm>
#include <cstdint>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace cp {

// Embedded for standalone submissions. All copies share this definition.
#ifndef CP_INTEGER_ORDER_DETAIL_HPP
#define CP_INTEGER_ORDER_DETAIL_HPP
// Optional per-key-type scratch storage. Returned IDs always own their data.
template<class Key>
struct IntegerSortWorkspace {
    using Word = std::conditional_t<(sizeof(Key) <= 4), std::uint32_t,
                 std::conditional_t<(sizeof(Key) <= 8), std::uint64_t, unsigned __int128>>;
    std::vector<Word> keys;
    std::vector<int> tmp;

    // Drop retained capacity after the last large sort.
    void release() {
        std::vector<Word>().swap(keys);
        std::vector<int>().swap(tmp);
    }
};

namespace integer_detail {
// Return stable IDs for integral keys. Comparisons avoid bucket setup for
// short inputs. A uniform digit has no effect on a stable permutation.
template<class Key, class Get>
std::vector<int> order(int n, Get get, bool reverse, bool radix,
                       IntegerSortWorkspace<Key>* workspace = nullptr) {
    using U = typename IntegerSortWorkspace<Key>::Word;
    static_assert(std::numeric_limits<Key>::is_integer && sizeof(Key) <= sizeof(U));
    std::vector<int> ids(n);
    if (n < 2) return ids;
    if (!radix || n < 1024) {
        struct Item { Key key; int id; };
        std::vector<Item> items;
        items.reserve(n);
        for (int i = 0; i < n; ++i) items.push_back({get(i), i});
        // Original IDs break ties even in descending order.
        std::sort(items.begin(), items.end(), [reverse](const Item& a, const Item& b) {
            if (a.key == b.key) return a.id < b.id;
            return reverse ? a.key > b.key : a.key < b.key;
        });
        for (int i = 0; i < n; ++i) ids[i] = items[i].id;
        return ids;
    }
    constexpr U sign = std::numeric_limits<Key>::is_signed ? U(1) << (8 * sizeof(U) - 1) : 0;
    const U mask = reverse ? ~sign : sign;
    IntegerSortWorkspace<Key> local;
    auto& work = workspace ? *workspace : local;
    auto& keys = work.keys;
    keys.resize(n);
    U diff = 0;
    bool sorted = true;
    for (int i = 0; i < n; ++i) {
        keys[i] = static_cast<U>(get(i)) ^ mask;
        diff |= keys[0] ^ keys[i];
        if (i && keys[i] < keys[i-1]) sorted = false;
    }
    if (sorted) {
        std::iota(ids.begin(), ids.end(), 0);
        return ids;
    }
    auto& tmp = work.tmp;
    bool first = true;
    for (int shift = 0; diff; shift += 11, diff >>= 11) {
        if (!(diff & 2047u)) continue;
        int count[2048] = {};
        for (U x : keys) ++count[(x >> shift) & 2047u];
        int start = 0;
        for (int& x : count) {
            int len = x;
            x = start;
            start += len;
        }
        if (first) {
            for (int i = 0; i < n; ++i) ids[count[(keys[i] >> shift) & 2047u]++] = i;
            first = false;
        } else {
            tmp.resize(n);
            for (int i : ids) tmp[count[(keys[i] >> shift) & 2047u]++] = i;
            ids.swap(tmp);
        }
    }
    return ids;
}

// Apply a new-position-to-old-position permutation by disjoint cycles.
template<class T>
void permute(std::vector<T>& values, std::vector<int> ids) {
    for (int i = 0; i < static_cast<int>(ids.size()); ++i) {
        if (ids[i] == i) continue;
        T saved = std::move(values[i]);
        int j = i;
        while (ids[j] != i) {
            const int k = ids[j];
            values[j] = std::move(values[k]);
            ids[j] = j;
            j = k;
        }
        values[j] = std::move(saved);
        ids[j] = j;
    }
}
}  // namespace integer_detail
#endif  // CP_INTEGER_ORDER_DETAIL_HPP

// Return stable sorted IDs for integer keys. Set reverse for descending
// order or radix=false to force comparisons. Use sizes that fit int.
template<class T>
std::vector<int> integer_order(const std::vector<T>& keys, bool reverse = false, bool radix = true,
                               IntegerSortWorkspace<T>* workspace = nullptr) {
    if (workspace && (static_cast<const void*>(&keys) == &workspace->keys ||
                      static_cast<const void*>(&keys) == &workspace->tmp))
        throw std::invalid_argument("Pass input storage separate from the workspace");
    if (keys.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        throw std::length_error("Too many keys");
    return integer_detail::order<T>(static_cast<int>(keys.size()),
        [&](int i) { return keys[i]; }, reverse, radix, workspace);
}

// Sort integers in place, using O(n) scratch storage.
template<class T>
void integer_sort(std::vector<T>& data, bool reverse = false, bool radix = true,
                  IntegerSortWorkspace<T>* workspace = nullptr) {
    integer_detail::permute(data, integer_order(data, reverse, radix, workspace));
}

// Return (zero-based ranks, sorted distinct keys) without modifying the input.
template<class T>
std::pair<std::vector<int>, std::vector<T>>
compress_integers(const std::vector<T>& data, bool radix = true) {
    std::vector<int> rank(data.size());
    std::vector<T> unique;
    for (int i : integer_order(data, false, radix)) {
        if (unique.empty() || data[i] != unique.back()) unique.push_back(data[i]);
        rank[i] = static_cast<int>(unique.size()) - 1;
    }
    return {std::move(rank), std::move(unique)};
}
}  // namespace cp
#endif  // CP_OFFLINE_INTEGER_SORT_HPP
