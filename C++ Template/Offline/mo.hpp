#ifndef CP_OFFLINE_MO_HPP
#define CP_OFFLINE_MO_HPP
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <type_traits>
#include <utility>
#include <vector>

#include <limits>
#include <stdexcept>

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

namespace mo_detail {
// Keep the existing scheduler entry for packed unsigned keys.
template<class Key, class MakeKey>
std::vector<int> static_order(int q, Key, MakeKey make_key, bool radix) {
    return integer_detail::order<Key>(q, make_key, false, radix);
}
}  // namespace mo_detail

// Process zero-based ranges [l,r) using four callbacks taking indices and a snapshot
// callback taking no arguments. Start and finish empty. Return answers in input order.
// At width=0 use O(n sqrt(q)+q) moves. A positive width overrides the estimate.
// Use stable radix passes for q >= 1024. Set radix=false for O(q log q)
// comparison sorting. Both strategies use O(q) space. Tied keys retain input order.
template<class AddLeft, class AddRight, class RemoveLeft, class RemoveRight, class Answer,
         std::enable_if_t<std::is_invocable_v<Answer&>, int> = 0>
auto mo_queries(int n, const std::vector<std::pair<int,int>>& queries,
                AddLeft add_left, AddRight add_right, RemoveLeft remove_left,
                RemoveRight remove_right, Answer answer, int width = 0, bool radix = true) {
    using Value = std::decay_t<decltype(answer())>;
    const int q = static_cast<int>(queries.size());
    std::vector<Value> result(q);
    if (!q) return result;
    assert(n >= 0 && width >= 0);
    int origin = n, end = 0, min_right = n, longest = 0;
    for (auto [l, r] : queries) {
        assert(0 <= l && l <= r && r <= n);
        origin = std::min(origin, l);
        end = std::max(end, r);
        min_right = std::min(min_right, r);
        longest = std::max(longest, r - l);
    }
    if (!longest) {
        for (int i = 0; i < q; ++i) result[i] = answer();
        return result;
    }
    if (!width) {
        width = std::max(1, static_cast<int>((end - origin) / std::sqrt(q)));
        if (min_right == end || longest <= width) width = 1;
    }
    // A fixed right endpoint needs only the block number as its sort key.
    const std::uint64_t stride = std::uint64_t(end - min_right) + 1;
    const auto limit = (std::uint64_t((end - origin) / width) + 1) * stride - 1;
    // Keep narrow keys whenever the full encoded range fits in 32 bits.
    auto build = [&](auto max_key) {
        using Key = decltype(max_key);
        return mo_detail::static_order(q, max_key, [&](int i) {
            const auto [l, r] = queries[i];
            const int block = (l - origin) / width;
            const int right = (block & 1) ? end - r : r - min_right;
            return static_cast<Key>(block * stride + right);
        }, radix);
    };
    const auto order = limit <= UINT32_MAX
        ? build(static_cast<std::uint32_t>(limit)) : build(limit);
    int lo = origin, hi = origin;
    for (int id : order) {
        const auto [l, r] = queries[id];
        if (lo == hi || r <= lo || hi <= l || l == r) {
            while (hi > lo) remove_right(--hi);
            lo = hi = l;
        }
        while (lo > l) add_left(--lo);
        while (hi < r) add_right(hi++);
        while (lo < l) remove_left(lo++);
        while (hi > r) remove_right(--hi);
        result[id] = answer();
    }
    while (hi > lo) remove_right(--hi);
    return result;
}

// Use side-independent add(i) and remove(i) on the same external window state.
template<class Add, class Remove, class Answer>
auto mo_queries(int n, const std::vector<std::pair<int,int>>& queries,
                Add add, Remove remove, Answer answer, int width = 0, bool radix = true) {
    return mo_queries(n, queries, add, add, remove, remove, answer, width, radix);
}

namespace mo_detail {
// Precompute one run per key for pure contributions. Use a wider signed type
// for integer deltas, including negative changes between unsigned values.
// For other types, cache adjacent values and keep the original -= / += order.
template<class Value, class T, class Contribution>
auto cached_sums(const std::vector<T>& a, const std::vector<std::pair<int,int>>& queries,
                 Contribution& contribution, const std::vector<int>& ids, std::size_t distinct,
                 int width, bool radix) {
    constexpr bool integer = std::is_integral_v<Value> && sizeof(Value) <= 8;
    using Wide = std::conditional_t<(sizeof(Value) < 8), std::int64_t, __int128>;
    using Entry = std::conditional_t<integer, Wide, Value>;
    std::vector<std::size_t> pos(distinct);
    std::vector<Entry> cache;
    cache.reserve(a.size() + (integer ? 0 : distinct));
    {
        std::vector<int> representative(distinct);
        for (int i = 0; i < static_cast<int>(a.size()); ++i) {
            ++pos[ids[i]];
            representative[ids[i]] = i;
        }
        for (std::size_t key = 0; key < distinct; ++key) {
            const auto limit = pos[key];
            pos[key] = cache.size();
            const int i = representative[key];
            if constexpr (integer) {
                Wide previous = 0;
                for (std::size_t f = 1; f <= limit; ++f) {
                    const Wide current = contribution(a[i], static_cast<int>(f));
                    cache.push_back(current - previous);
                    previous = current;
                }
            } else {
                for (std::size_t f = 0; f <= limit; ++f) {
                    const Value& current = contribution(a[i], static_cast<int>(f));
                    cache.push_back(current);
                }
            }
        }
    }
    Value total{};
    // Each cursor points to the next delta or to the current cached value.
    auto change = [&](int i, bool add) {
        auto& p = pos[ids[i]];
        if constexpr (integer) {
            const Wide delta = add ? cache[p++] : -cache[--p];
            total = static_cast<Value>(static_cast<Wide>(total) + delta);
        } else {
            // Preserve lvalue callback results. Copy temporaries to avoid moving
            // from a cache slot that will be used by later window movements.
            auto current = [&]() -> decltype(auto) {
                using Result = decltype(contribution(a[i], 0));
                if constexpr (std::is_lvalue_reference_v<Result>)
                    return static_cast<Result>(cache[p]);
                else
                    return Value(cache[p]);
            };
            total -= current();
            if (add) ++p;
            else --p;
            total += current();
        }
    };
    return mo_queries(static_cast<int>(a.size()), queries, [&](int i) { change(i, true); },
                      [&](int i) { change(i, false); }, [&]() { return total; }, width, radix);
}

// Count by dense ID while passing the original value to the user's callback.
template<class T, class Contribution>
auto frequency_sums(const std::vector<T>& a, const std::vector<std::pair<int,int>>& queries,
                    Contribution& contribution, const std::vector<int>& ids, std::size_t distinct,
                    bool cache_deltas, int width, bool radix) {
    using Value = std::decay_t<decltype(contribution(std::declval<T>(), 0))>;
    if (cache_deltas) return cached_sums<Value>(a, queries, contribution, ids, distinct, width, radix);
    std::vector<int> counts(distinct);
    Value total{};
    // Adjust one key by a single occurrence in O(1) for constant-time contributions.
    auto change = [&](int i, int delta) {
        int& count = counts[ids[i]];
        total -= contribution(a[i], count);
        count += delta;
        total += contribution(a[i], count);
    };
    return mo_queries(static_cast<int>(a.size()), queries, [&](int i) { change(i, 1); },
                      [&](int i) { change(i, -1); }, [&]() { return total; }, width, radix);
}
} // namespace mo_detail

// For each [l,r), sum contribution(value, frequency) over distinct values. Require
// contribution(v,0)==0. Return type must hold the aggregate. Compression costs O(n log n).
// Use cache_deltas=true for expensive pure functions. Spend O(n) extra space
// to evaluate each key/frequency pair at most once, before sweeping the queries.
// width and radix control query scheduling independently of value compression.
template<class T, class Contribution>
auto mo_frequency_sums(const std::vector<T>& a, const std::vector<std::pair<int,int>>& queries,
                       Contribution contribution, bool cache_deltas = false,
                       int width = 0, bool radix = true) {
    using Value = std::decay_t<decltype(contribution(std::declval<T>(), 0))>;
    if (queries.empty()) return std::vector<Value>{};
    if constexpr (std::is_integral_v<T> && sizeof(T) <= 8) {
        if (a.size() >= 1024) {
            std::vector<int> ids(a.size());
            int distinct = 0, prev = -1;
            for (int i : integer_detail::order<T>(static_cast<int>(a.size()),
                    [&](int j) { return a[j]; }, false, true)) {
                if (prev < 0 || a[prev] != a[i]) ++distinct;
                ids[i] = distinct - 1;
                prev = i;
            }
            return mo_detail::frequency_sums(a, queries, contribution, ids, distinct,
                                             cache_deltas, width, radix);
        }
    }
    std::vector<T> keys(a);
    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
    std::vector<int> ids(a.size());
    for (std::size_t i = 0; i < a.size(); ++i)
        ids[i] = static_cast<int>(std::lower_bound(keys.begin(), keys.end(), a[i]) - keys.begin());
    return mo_detail::frequency_sums(a, queries, contribution, ids, keys.size(), cache_deltas, width, radix);
}

// Optional for large arrays of integers up to 32 bits. Same contract as
// mo_frequency_sums, including the optional cache for pure contributions.
// Two stable passes cost O(n + 65536) time and extra space.
// Only equality matters for IDs, so signed keys can be grouped in unsigned order.
// Pass radix=false to comparison-sort the queries while still radix-sorting values.
template<class T, class Contribution>
auto mo_frequency_sums_radix(const std::vector<T>& a, const std::vector<std::pair<int,int>>& queries,
                             Contribution contribution, bool cache_deltas = false,
                             int width = 0, bool radix = true) {
    static_assert(std::is_integral_v<T> && sizeof(T) <= 4, "Expected integers up to 32 bits");
    using Value = std::decay_t<decltype(contribution(std::declval<T>(), 0))>;
    if (queries.empty()) return std::vector<Value>{};
    std::vector<int> ids(a.size());
    int distinct = 0;
    if (!a.empty()) {
        std::vector<int> order(a.size()), count(1u << 16);
        std::iota(order.begin(), order.end(), 0);
        for (int shift : {0, 16}) {
            // Extract a 16-bit digit from the current input key.
            auto digit = [&](int i) { return (static_cast<std::uint32_t>(a[i]) >> shift) & 65535u; };
            if (shift) std::fill(count.begin(), count.end(), 0);
            for (int i : order) ++count[digit(i)];
            int offset = 0;
            for (int& x : count) {
                const int size = x;
                x = offset;
                offset += size;
            }
            for (int i : order) ids[count[digit(i)]++] = i;
            order.swap(ids);
        }
        int prev = -1;
        for (int i : order) {
            if (prev < 0 || a[prev] != a[i]) ++distinct;
            ids[i] = distinct - 1;
            prev = i;
        }
    }
    return mo_detail::frequency_sums(a, queries, contribution, ids, distinct, cache_deltas, width, radix);
}
} // namespace cp

#endif  // CP_OFFLINE_MO_HPP
