#pragma once

#include <string_view>

namespace penta::native_functions::detail {
inline constexpr std::string_view kernelControlSupport = R"PENTA(
#include <cstdint>
#include <deque>
#include <memory_resource>
#include <tuple>
#include <type_traits>

namespace penta_generated {
template<class S> long double kernel_number(const S& input) {
    if constexpr (std::is_arithmetic_v<S>) return static_cast<long double>(input);
    else return value(input);
}

template<class S> std::int64_t kernel_integer(const S& input) {
    constexpr long double limit = 9007199254740991.0L;
    const auto numeric = kernel_number(input);
    if (!std::isfinite(numeric) || std::trunc(numeric) != numeric || numeric < -limit || numeric > limit)
        throw std::domain_error("A native integer calculation exceeded the exact range of +/- (2^53-1).");
    return static_cast<std::int64_t>(numeric);
}

template<class S> S kernel_add(const S& left, const S& right, bool subtract) {
    const auto a = kernel_integer(left), b = kernel_integer(right);
    return S(kernel_integer(subtract ? a-b : a+b));
}

template<class S> S kernel_multiply(const S& left, const S& right) {
    constexpr std::int64_t limit = 9007199254740991LL;
    const auto a = kernel_integer(left), b = kernel_integer(right);
    if (a && std::abs(b) > limit / std::abs(a))
        throw std::domain_error("A native integer product exceeded the exact range of +/- (2^53-1).");
    return S(a*b);
}

template<class S> unsigned kernel_subscript(const S& input, unsigned extent) {
    const auto index = kernel_integer(input);
    if (index < 1 || index > extent) throw std::domain_error("Native array or collection index is outside its one-based bounds.");
    return static_cast<unsigned>(index - 1);
}

template<class S, unsigned Rows, unsigned Columns, int Tag, class E>
void kernel_write_linear(FixedArray<S,Rows,Columns,Tag>& output, unsigned index, const E& element) {
    array_put(output, (index%Rows)*Columns + index/Rows, element);
}

struct KernelRange {
    std::int64_t current, step, end;
    bool active;
    KernelRange(std::int64_t first, std::int64_t stride, std::int64_t last)
        : current(first), step(stride), end(last), active(step > 0 ? first <= last : first >= last) {
        if (step == 0) throw std::domain_error("A native for range must have a nonzero step.");
    }
    void advance() {
        current += step;
        active = step > 0 ? current <= end : current >= end;
    }
};

enum class KernelSequenceKind { List, Queue, Stack, Deque, Ring, Array };

class KernelSequenceMemory final : public std::pmr::memory_resource {
    static constexpr std::size_t limit = 16 * 1024 * 1024;
    std::size_t used_ = 0;

    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        if (bytes > limit - used_)
            throw std::domain_error("Native sequences exceeded the 16 MiB allocation budget for this call.");
        void* storage = std::pmr::new_delete_resource()->allocate(bytes, alignment);
        used_ += bytes;
        return storage;
    }
    void do_deallocate(void* storage, std::size_t bytes, std::size_t alignment) override {
        std::pmr::new_delete_resource()->deallocate(storage, bytes, alignment);
        used_ -= bytes;
    }
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }
};

template<class T> struct KernelSequence {
    KernelSequenceKind kind;
    std::size_t capacity;
    std::pmr::deque<T> values;

    KernelSequence(KernelSequenceKind sequenceKind, std::size_t maximum, KernelSequenceMemory& memory)
        : kind(sequenceKind), capacity(maximum), values(&memory) {}
    KernelSequence(const KernelSequence& other)
        : kind(other.kind), capacity(other.capacity), values(other.values, other.values.get_allocator()) {}
    KernelSequence(KernelSequence&&) = default;
    KernelSequence& operator=(const KernelSequence&) = default;
    KernelSequence& operator=(KernelSequence&&) = default;
};

template<class T, class S>
KernelSequence<T> kernel_sequence(KernelSequenceKind kind, const T& sample, const S& size, KernelSequenceMemory& memory) {
    const auto capacity = kernel_integer(size);
    if (capacity < 1 || capacity > 16384) throw std::domain_error("Native sequence capacity must be in 1..16384.");
    KernelSequence<T> result(kind, static_cast<std::size_t>(capacity), memory);
    if (kind == KernelSequenceKind::Array) result.values.assign(result.capacity, sample);
    return result;
}

template<class T> KernelSequence<T> kernel_push(KernelSequence<T> sequence, const T& value, bool front) {
    if (sequence.kind == KernelSequenceKind::Array || (front && sequence.kind != KernelSequenceKind::List &&
        sequence.kind != KernelSequenceKind::Deque)) throw std::domain_error("Invalid insertion for this native sequence kind.");
    if (sequence.values.size() == sequence.capacity) {
        if (sequence.kind != KernelSequenceKind::Ring) throw std::domain_error("Native sequence capacity is full.");
        sequence.values.pop_front();
    }
    if (front) sequence.values.push_front(value);
    else sequence.values.push_back(value);
    return sequence;
}

template<class T> KernelSequence<T> kernel_pop(KernelSequence<T> sequence, bool back) {
    if (sequence.values.empty() || sequence.kind == KernelSequenceKind::Array ||
        (back && sequence.kind != KernelSequenceKind::List && sequence.kind != KernelSequenceKind::Deque))
        throw std::domain_error("Invalid removal for this native sequence kind or length.");
    if (back || sequence.kind == KernelSequenceKind::List || sequence.kind == KernelSequenceKind::Stack) sequence.values.pop_back();
    else sequence.values.pop_front();
    return sequence;
}

template<class T, class S> KernelSequence<T> kernel_set(KernelSequence<T> sequence, const S& index, const T& value) {
    sequence.values[kernel_subscript(index, static_cast<unsigned>(sequence.values.size()))] = value;
    return sequence;
}

template<class T, class S> T kernel_get(const KernelSequence<T>& sequence, const S& index) {
    return sequence.values[kernel_subscript(index, static_cast<unsigned>(sequence.values.size()))];
}

template<class T> T kernel_peek(const KernelSequence<T>& sequence) {
    if (sequence.values.empty()) throw std::domain_error("Cannot peek at an empty native sequence.");
    if (sequence.kind == KernelSequenceKind::Stack) return sequence.values.back();
    return sequence.values.front();
}
}
)PENTA";
} // namespace penta::native_functions::detail
