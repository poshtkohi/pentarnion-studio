#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory_resource>
#include <tuple>
#include <type_traits>

#if defined(PENTA_NATIVE_CONTROLS_EXPORTS)
#define PENTA_CONTROLS_API __declspec(dllexport)
#else
#define PENTA_CONTROLS_API __declspec(dllimport)
#endif

namespace penta_generated {

enum class KernelSequenceKind { List, Queue, Stack, Deque, Ring, Array };

PENTA_CONTROLS_API std::int64_t checked_kernel_integer(long double);
PENTA_CONTROLS_API std::int64_t checked_kernel_add(long double, long double, bool subtract);
PENTA_CONTROLS_API std::int64_t checked_kernel_multiply(long double, long double);
PENTA_CONTROLS_API unsigned checked_kernel_subscript(long double, unsigned extent);
PENTA_CONTROLS_API std::size_t checked_kernel_capacity(long double);
PENTA_CONTROLS_API bool kernel_drop_front(KernelSequenceKind, std::size_t length,
                                         std::size_t capacity, bool front);
PENTA_CONTROLS_API bool kernel_pop_back(KernelSequenceKind, std::size_t length, bool back);
PENTA_CONTROLS_API bool kernel_peek_back(KernelSequenceKind, std::size_t length);

struct KernelRange {
    std::int64_t current, step, end;
    bool active;
    PENTA_CONTROLS_API KernelRange(std::int64_t first, std::int64_t stride, std::int64_t last);
    PENTA_CONTROLS_API void advance();
};

class PENTA_CONTROLS_API KernelSequenceMemory final : public std::pmr::memory_resource {
public:
    KernelSequenceMemory();
    ~KernelSequenceMemory() override;

private:
    std::size_t used_ = 0;
    void* do_allocate(std::size_t bytes, std::size_t alignment) override;
    void do_deallocate(void* storage, std::size_t bytes, std::size_t alignment) override;
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override;
};

// These adapters bind each generated value type to the compiled control API.
template<class S> long double kernel_number(const S& input) {
    if constexpr (std::is_arithmetic_v<S>) return static_cast<long double>(input);
    else return value(input);
}

template<class S> std::int64_t kernel_integer(const S& input) {
    return checked_kernel_integer(kernel_number(input));
}

template<class S> S kernel_add(const S& left, const S& right, bool subtract) {
    return S(checked_kernel_add(kernel_number(left), kernel_number(right), subtract));
}

template<class S> S kernel_multiply(const S& left, const S& right) {
    return S(checked_kernel_multiply(kernel_number(left), kernel_number(right)));
}

template<class S> unsigned kernel_subscript(const S& input, unsigned extent) {
    return checked_kernel_subscript(kernel_number(input), extent);
}

template<class Array, class E>
void kernel_write_linear(Array& output, unsigned index, const E& element) {
    array_put(output, (index % Array::rows) * Array::columns + index / Array::rows, element);
}

template<class T> struct KernelSequence {
    KernelSequenceKind kind;
    std::size_t capacity;
    std::pmr::deque<T> values;

    KernelSequence(KernelSequenceKind kind, std::size_t capacity, KernelSequenceMemory& memory)
        : kind(kind), capacity(capacity), values(&memory) {}
    KernelSequence(const KernelSequence& other)
        : kind(other.kind), capacity(other.capacity), values(other.values, other.values.get_allocator()) {}
    KernelSequence(KernelSequence&&) = default;
    KernelSequence& operator=(const KernelSequence&) = default;
    KernelSequence& operator=(KernelSequence&&) = default;
};

template<class T, class S>
KernelSequence<T> kernel_sequence(KernelSequenceKind kind, const T& sample,
                                  const S& size, KernelSequenceMemory& memory) {
    KernelSequence<T> result(kind, checked_kernel_capacity(kernel_number(size)), memory);
    if (kind == KernelSequenceKind::Array) result.values.assign(result.capacity, sample);
    return result;
}

template<class T> KernelSequence<T> kernel_push(KernelSequence<T> sequence, const T& value, bool front) {
    if (kernel_drop_front(sequence.kind, sequence.values.size(), sequence.capacity, front))
        sequence.values.pop_front();
    if (front) sequence.values.push_front(value);
    else sequence.values.push_back(value);
    return sequence;
}

template<class T> KernelSequence<T> kernel_pop(KernelSequence<T> sequence, bool back) {
    if (kernel_pop_back(sequence.kind, sequence.values.size(), back)) sequence.values.pop_back();
    else sequence.values.pop_front();
    return sequence;
}

template<class T, class S>
KernelSequence<T> kernel_set(KernelSequence<T> sequence, const S& index, const T& value) {
    sequence.values[kernel_subscript(index, static_cast<unsigned>(sequence.values.size()))] = value;
    return sequence;
}

template<class T, class S> T kernel_get(const KernelSequence<T>& sequence, const S& index) {
    return sequence.values[kernel_subscript(index, static_cast<unsigned>(sequence.values.size()))];
}

template<class T> T kernel_peek(const KernelSequence<T>& sequence) {
    return kernel_peek_back(sequence.kind, sequence.values.size()) ? sequence.values.back() : sequence.values.front();
}

} // namespace penta_generated

#undef PENTA_CONTROLS_API
