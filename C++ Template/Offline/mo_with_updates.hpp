#ifndef CP_OFFLINE_MO_WITH_UPDATES_HPP
#define CP_OFFLINE_MO_WITH_UPDATES_HPP
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

#include <limits>
#include <numeric>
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

// Embedded so each Mo header also works as a standalone contest snippet.
#ifndef CP_MO_SORT_IDS_HPP
#define CP_MO_SORT_IDS_HPP
namespace mo_detail {
// Keep a single stable scheduler for all Mo variants, including 93-bit keys.
template<class Key, class MakeKey>
std::vector<int> sorted_ids(int q, Key, MakeKey make_key, bool radix) {
    return integer_detail::order<Key>(q, make_key, false, radix);
}

// Sort by left block, then by alternating right endpoint. Use the actual
// endpoint span for both the origin and the key range.
template<class GetRange>
std::vector<int> range_order(int q, int origin, int end, int width, GetRange range, bool radix) {
    const auto span = static_cast<std::uint64_t>(end - origin);
    const auto limit = (span / width + 1) * (span + 1) - 1;
    // Use a smaller record when all encoded keys fit in 32 bits.
    auto build = [&](auto max_key) {
        using Key = decltype(max_key);
        return sorted_ids(q, max_key, [&](int i) {
            const auto [l, r] = range(i);
            const int block = (l - origin) / width;
            return static_cast<Key>(block * (span + 1) + ((block & 1) ? end - r : r - origin));
        }, radix);
    };
    if (limit <= UINT32_MAX) return build(static_cast<std::uint32_t>(limit));
    return build(limit);
}
}  // namespace mo_detail
#endif  // CP_MO_SORT_IDS_HPP

template<class T>
struct MoOperation {
    int l, r;
    std::optional<T> replacement;

    // Assign x to position i before subsequent queries.
    static MoOperation set(int i, T x) { return {i,0,std::move(x)}; }

    // Query the current half-open interval [l,r).
    static MoOperation query(int l, int r) { return {l,r,std::nullopt}; }
};

// Override only the fields that matter for a particular problem.
struct MoUpdateOptions {
    double block_factor = 1.65;  // Scale the cube-root term for automatic widths.
    bool time_first = false;    // Sort by time block, left block, then right.
    int time_block_size = 0;    // Positive values imply time_first.
    bool history = false;       // Keep one extra old value per change.
    bool radix = true;         // Use radix on large batches. False forces comparisons.
    bool tune = false;          // Compare candidate schedules before the sweep.
    double time_cost = 2.0;     // Estimated base time step cost in endpoint moves.
};

// Pass MoOperation<T> events, order-independent add(i,x), remove(i,x) and
// answer() returning a snapshot. Start and finish with empty callback state.
// T must support copy construction and move assignment. Results must be
// default constructible. Sizes must fit int. Return answers in query order.
// A positive block_size fixes the spatial width. For optional modes pass
// MoUpdateOptions as the last argument, using zero for automatic block_size.
// Tuning spends extra sorts and O(q) scratch without invoking callbacks.
// For example, set opt.radix = true and call mo_with_updates(a, ops, add,
// remove, answer, 0, opt). Lower block_factor for costly endpoint callbacks.
// For n values and n events, default O(n^(5/3)) moves and O(n) storage.
template<class T, class Add, class Remove, class Answer>
auto mo_with_updates(std::vector<T> values, const std::vector<MoOperation<T>>& events,
                     Add add, Remove remove, Answer answer, int block_size = 0,
                     MoUpdateOptions opt = {}) {
    using Result = std::decay_t<decltype(answer())>;
    struct Query { int l, r, t; };
    const int n = static_cast<int>(values.size());
    assert(block_size >= 0 && opt.time_block_size >= 0);
    assert(std::isfinite(opt.block_factor) && opt.block_factor > 0);
    assert(std::isfinite(opt.time_cost) && opt.time_cost >= 0);
    int q = 0, u = 0, updates = 0;
    int origin = n, end = 0, longest = 0, min_right = n;
    for (const auto& e : events) {
        if (e.replacement) {
            assert(0 <= e.l && e.l < n);
            ++updates;
        } else {
            assert(0 <= e.l && e.l <= e.r && e.r <= n);
            ++q;
            u = updates;
            origin = std::min(origin, e.l);
            end = std::max(end, e.r);
            min_right = std::min(min_right, e.r);
            longest = std::max(longest, e.r - e.l);
        }
    }
    std::vector<Result> result(q);
    if (!longest) {
        for (int i = 0; i < q; ++i) result[i] = answer();
        return result;
    }
    const int span = end - origin;
    std::vector<Query> queries;
    std::vector<std::pair<int,T>> changes;
    queries.reserve(q);
    changes.reserve(u);
    for (const auto& e : events) {
        if (e.replacement) {
            if (static_cast<int>(queries.size()) == q) break;
            if (origin <= e.l && e.l < end) changes.emplace_back(e.l, *e.replacement);
        } else {
            queries.push_back({e.l, e.r, static_cast<int>(changes.size())});
        }
    }

    // Updates outside the queried span need no replay and should not affect width.
    u = static_cast<int>(changes.size());
    int width = block_size;
    if (!width) {
        width = std::max(1, static_cast<int>(span / std::sqrt(q)));
        if (u) {
            const double scaled = opt.block_factor * std::cbrt(double(span) * span * u / q);
            width = std::max(width, static_cast<int>(std::round(std::min(double(span), scaled))));
        } else if (min_right == end || longest <= width) {
            width = 1;
        }
    }

    // Compute each packed snake key once. The widest possible int fields
    // need at most 93 bits, including a manual block width of one.
    auto schedule = [&](int b, bool by_time) {
        if (!u) {
            return mo_detail::range_order(q, origin, end, b, [&](int i) {
                return std::pair<int,int>{queries[i].l, queries[i].r};
            }, opt.radix);
        }
        const int tb = opt.time_block_size ? opt.time_block_size : std::max(1, b / 2);
        const auto side = std::uint64_t(span / b) + 1;
        const auto rows = by_time ? std::uint64_t(u / tb) + 1 : side;
        const auto last = std::uint64_t(by_time ? span : u) + 1;
        const auto limit = static_cast<unsigned __int128>(rows) * side * last - 1;
        // Select the smallest safe unsigned type for the sorting record.
        auto build = [&](auto max_key) {
            using Key = decltype(max_key);
            return mo_detail::sorted_ids(q, max_key, [&](int i) {
                const auto [l, r, t] = queries[i];
                const int j = by_time ? t / tb : (l - origin) / b;
                const int k = by_time ? (l - origin) / b : (r - origin) / b;
                const int z = by_time ? r - origin : t;
                const auto second = (j & 1) ? side - 1 - k : k;
                const auto third = ((j ^ k) & 1) ? last - 1 - z : z;
                return static_cast<Key>(static_cast<Key>(j * side + second) * last + third);
            }, opt.radix);
        };
        if (limit <= UINT32_MAX) return build(static_cast<std::uint32_t>(limit));
        if (limit <= UINT64_MAX) return build(static_cast<std::uint64_t>(limit));
        return build(limit);
    };

    const bool time_first = opt.time_first || opt.time_block_size > 0;
    auto order = schedule(width, time_first);
    if (opt.tune && q > 1) {
        // Count exact endpoint moves and estimate update hits under uniform positions.
        auto score = [&](const std::vector<int>& ids) {
            int l = 0, r = 0, t = opt.history ? u : 0;
            double cost = 0;
            for (int id : ids) {
                const auto [x, y, z] = queries[id];
                const int overlap = std::max(0, std::min(y, r) - std::max(x, l));
                cost += double(r - l) + (y - x) - 2.0 * overlap;
                cost += std::abs(z - t) * (opt.time_cost + (overlap ? 2.0 * (r - l) / n : 0));
                l = x;
                r = y;
                t = z;
            }
            return cost + (r - l);
        };
        double best = score(order);
        // Keep explicit widths and time-first requests fixed during tuning.
        auto consider = [&](int b, bool by_time) {
            auto ids = schedule(b, by_time);
            const double cost = score(ids);
            if (cost < best) {
                best = cost;
                order.swap(ids);
            }
        };
        if (u && !time_first) consider(width, true);
        if (!block_size) {
            for (int b : {std::max(1, static_cast<int>(3LL * width / 4)),
                          static_cast<int>(std::min<long long>(span, 3LL * width / 2))}) {
                if (b == width) continue;
                consider(b, time_first);
                if (u && !time_first) consider(b, true);
            }
        }
    }

    std::vector<T> previous;
    if (opt.history) {
        previous.reserve(u);
        for (const auto& [i, x] : changes) {
            previous.push_back(values[i]);
            values[i] = T(x);
        }
    }
    // Select the history policy once, outside the hot time-movement loops.
    auto sweep = [&](auto use_history) {
        int l = 0, r = 0, time = decltype(use_history)::value ? u : 0;
        // Cross a single assignment and update only active positions.
        auto change = [&](int t, bool forward) {
            auto& [i, x] = changes[t];
            const bool inside = l <= i && i < r;
            if (inside) remove(i, values[i]);
            if constexpr (decltype(use_history)::value) {
                values[i] = forward ? T(x) : T(previous[t]);
            } else {
                T old = std::move(values[i]);
                values[i] = std::move(x);
                x = std::move(old);
            }
            if (inside) add(i, values[i]);
        };
        for (int id : order) {
            const auto [x, y, t] = queries[id];
            // Clear a disjoint window before replaying time, skipping the gap.
            if (l == r || r <= x || y <= l || x == y) {
                while (l < r) { remove(l, values[l]); ++l; }
                l = r = x;
            }
            while (time < t) change(time++, true);
            while (time > t) change(--time, false);
            while (l > x) { --l; add(l, values[l]); }
            while (r < y) { add(r, values[r]); ++r; }
            while (l < x) { remove(l, values[l]); ++l; }
            while (r > y) { --r; remove(r, values[r]); }
            result[id] = answer();
        }
        while (l < r) { remove(l, values[l]); ++l; }
    };
    if (opt.history) sweep(std::true_type{});
    else sweep(std::false_type{});
    return result;
}
}  // namespace cp

#endif  // CP_OFFLINE_MO_WITH_UPDATES_HPP
