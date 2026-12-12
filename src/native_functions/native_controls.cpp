#include "pentarnion/native_controls.hpp"

#include <cmath>
#include <stdexcept>

namespace penta_generated {
namespace {
constexpr std::int64_t integerLimit = 9007199254740991LL;
constexpr std::size_t memoryLimit = 16 * 1024 * 1024;
}

std::int64_t checked_kernel_integer(long double number) {
    if (!std::isfinite(number) || std::trunc(number) != number ||
        number < -integerLimit || number > integerLimit)
        throw std::domain_error("A native integer calculation exceeded the exact range of +/- (2^53-1).");
    return static_cast<std::int64_t>(number);
}

std::int64_t checked_kernel_add(long double left, long double right, bool subtract) {
    const auto a = checked_kernel_integer(left), b = checked_kernel_integer(right);
    return checked_kernel_integer(subtract ? a - b : a + b);
}

std::int64_t checked_kernel_multiply(long double left, long double right) {
    const auto a = checked_kernel_integer(left), b = checked_kernel_integer(right);
    if (a && std::abs(b) > integerLimit / std::abs(a))
        throw std::domain_error("A native integer product exceeded the exact range of +/- (2^53-1).");
    return a * b;
}

unsigned checked_kernel_subscript(long double input, unsigned extent) {
    const auto index = checked_kernel_integer(input);
    if (index < 1 || index > extent)
        throw std::domain_error("Native array or collection index is outside its one-based bounds.");
    return static_cast<unsigned>(index - 1);
}

std::size_t checked_kernel_capacity(long double input) {
    const auto capacity = checked_kernel_integer(input);
    if (capacity < 1 || capacity > 16384)
        throw std::domain_error("Native sequence capacity must be in 1..16384.");
    return static_cast<std::size_t>(capacity);
}

bool kernel_drop_front(KernelSequenceKind kind, std::size_t length, std::size_t capacity, bool front) {
    if (kind == KernelSequenceKind::Array ||
        (front && kind != KernelSequenceKind::List && kind != KernelSequenceKind::Deque))
        throw std::domain_error("Invalid insertion for this native sequence kind.");
    if (length != capacity) return false;
    if (kind != KernelSequenceKind::Ring) throw std::domain_error("Native sequence capacity is full.");
    return true;
}

bool kernel_pop_back(KernelSequenceKind kind, std::size_t length, bool back) {
    if (length == 0 || kind == KernelSequenceKind::Array ||
        (back && kind != KernelSequenceKind::List && kind != KernelSequenceKind::Deque))
        throw std::domain_error("Invalid removal for this native sequence kind or length.");
    return back || kind == KernelSequenceKind::List || kind == KernelSequenceKind::Stack;
}

bool kernel_peek_back(KernelSequenceKind kind, std::size_t length) {
    if (length == 0) throw std::domain_error("Cannot peek at an empty native sequence.");
    return kind == KernelSequenceKind::Stack;
}

KernelRange::KernelRange(std::int64_t first, std::int64_t stride, std::int64_t last)
    : current(first), step(stride), end(last), active(step > 0 ? first <= last : first >= last) {
    if (step == 0) throw std::domain_error("A native for range must have a nonzero step.");
}

void KernelRange::advance() {
    current += step;
    active = step > 0 ? current <= end : current >= end;
}

KernelSequenceMemory::KernelSequenceMemory() = default;
KernelSequenceMemory::~KernelSequenceMemory() = default;

void* KernelSequenceMemory::do_allocate(std::size_t bytes, std::size_t alignment) {
    if (bytes > memoryLimit - used_)
        throw std::domain_error("Native sequences exceeded the 16 MiB allocation budget for this call.");
    void* storage = std::pmr::new_delete_resource()->allocate(bytes, alignment);
    used_ += bytes;
    return storage;
}

void KernelSequenceMemory::do_deallocate(void* storage, std::size_t bytes, std::size_t alignment) {
    std::pmr::new_delete_resource()->deallocate(storage, bytes, alignment);
    used_ -= bytes;
}

bool KernelSequenceMemory::do_is_equal(const std::pmr::memory_resource& other) const noexcept {
    return this == &other;
}

} // namespace penta_generated
