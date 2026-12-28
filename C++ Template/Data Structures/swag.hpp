#ifndef CP_DATA_STRUCTURES_SWAG_HPP
#define CP_DATA_STRUCTURES_SWAG_HPP
#include <cassert>
#include <cstddef>
#include <utility>
#include <vector>

namespace cp {

// C++17: SWAG queue(op, identity). Use a pure associative operation.
template<class Op, class T>
class SWAG {
    Op op;
    T identity, tail;
    std::vector<T> incoming;
    std::vector<std::pair<T,T>> outgoing;

    // Transfer each value once, prepending to each suffix in original order.
    void prepare() {
        if (!outgoing.empty()) return;
        assert(!incoming.empty());
        if (outgoing.capacity() < incoming.size()) outgoing.reserve(incoming.size());
        T suffix = identity;
        while (!incoming.empty()) {
            suffix = op(incoming.back(), suffix);
            outgoing.emplace_back(std::move(incoming.back()), suffix);
            incoming.pop_back();
        }
        tail = identity;
    }
public:
    // Create an empty queue. Require a two-sided identity and a const-callable op.
    SWAG(Op operation, T neutral) : op(std::move(operation)), identity(neutral), tail(neutral) {}

    // Return the number of stored elements in O(1).
    std::size_t size() const { return incoming.size() + outgoing.size(); }

    // Check whether pop and front are invalid.
    bool empty() const { return !size(); }

    // Append in amortized O(1) operations.
    void push(T x) {
        tail = op(tail, x);
        incoming.push_back(std::move(x));
    }

    // Read the oldest value in a nonempty queue in amortized O(1).
    const T& front() { prepare(); return outgoing.back().first; }

    // Remove and return the oldest element in amortized O(1).
    T pop() {
        prepare();
        T x = std::move(outgoing.back().first);
        outgoing.pop_back();
        return x;
    }

    // Fold in insertion order in O(1), returning the identity when empty.
    T prod() const { return outgoing.empty() ? tail : op(outgoing.back().second, tail); }
};
}  // namespace cp

#endif  // CP_DATA_STRUCTURES_SWAG_HPP
