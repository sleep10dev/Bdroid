// Complemento de std::atomic_ref (C++20) para a libc++ do NDK.
//
// O NDK removeu `std::atomic_ref` da libc++ (não existe em r27 nem em r28).
// O Blender usa atomic_ref em guardedalloc, BLI_mempool, array_utils e
// offset_indices. Aqui vai uma implementação mínima sobre os builtins
// __atomic_* do clang, incluída com `-include` em todas as unidades C++.
//
// Se algum dia o NDK passar a fornecer atomic_ref, o guard abaixo desliga isto.

#pragma once

/* Injetado com `-include` também em unidades C (extern/wcwidth): nesse caso
 * não há nada a fazer. */
#ifdef __cplusplus

#include <atomic>
#include <cstddef>
#include <type_traits>

#if !defined(__cpp_lib_atomic_ref)

namespace std {

namespace bdroid_detail {

constexpr int to_builtin(memory_order order)
{
  switch (order) {
    case memory_order_relaxed:
      return __ATOMIC_RELAXED;
    case memory_order_consume:
      return __ATOMIC_CONSUME;
    case memory_order_acquire:
      return __ATOMIC_ACQUIRE;
    case memory_order_release:
      return __ATOMIC_RELEASE;
    case memory_order_acq_rel:
      return __ATOMIC_ACQ_REL;
    case memory_order_seq_cst:
      return __ATOMIC_SEQ_CST;
  }
  return __ATOMIC_SEQ_CST;
}

}  // namespace bdroid_detail

template<typename T> class atomic_ref {
  static_assert(is_trivially_copyable_v<T>, "atomic_ref requires a trivially copyable type");
  static_assert(is_integral_v<T> || is_pointer_v<T>,
                "implementação mínima: apenas integral e ponteiro");

 public:
  using value_type = T;

  explicit atomic_ref(T &obj) noexcept : ptr_(&obj) {}
  atomic_ref(const atomic_ref &) noexcept = default;
  atomic_ref &operator=(const atomic_ref &) = delete;

  T load(memory_order order = memory_order_seq_cst) const noexcept
  {
    return __atomic_load_n(ptr_, bdroid_detail::to_builtin(order));
  }

  void store(T desired, memory_order order = memory_order_seq_cst) const noexcept
  {
    __atomic_store_n(ptr_, desired, bdroid_detail::to_builtin(order));
  }

  T exchange(T desired, memory_order order = memory_order_seq_cst) const noexcept
  {
    return __atomic_exchange_n(ptr_, desired, bdroid_detail::to_builtin(order));
  }

  bool compare_exchange_weak(T &expected,
                             T desired,
                             memory_order success,
                             memory_order failure) const noexcept
  {
    return __atomic_compare_exchange_n(ptr_,
                                       &expected,
                                       desired,
                                       true,
                                       bdroid_detail::to_builtin(success),
                                       bdroid_detail::to_builtin(failure));
  }

  bool compare_exchange_weak(T &expected,
                             T desired,
                             memory_order order = memory_order_seq_cst) const noexcept
  {
    return compare_exchange_weak(expected, desired, order, order);
  }

  bool compare_exchange_strong(T &expected,
                               T desired,
                               memory_order success,
                               memory_order failure) const noexcept
  {
    return __atomic_compare_exchange_n(ptr_,
                                       &expected,
                                       desired,
                                       false,
                                       bdroid_detail::to_builtin(success),
                                       bdroid_detail::to_builtin(failure));
  }

  bool compare_exchange_strong(T &expected,
                               T desired,
                               memory_order order = memory_order_seq_cst) const noexcept
  {
    return compare_exchange_strong(expected, desired, order, order);
  }

  T fetch_add(T arg, memory_order order = memory_order_seq_cst) const noexcept
  {
    return __atomic_fetch_add(ptr_, arg, bdroid_detail::to_builtin(order));
  }

  T fetch_sub(T arg, memory_order order = memory_order_seq_cst) const noexcept
  {
    return __atomic_fetch_sub(ptr_, arg, bdroid_detail::to_builtin(order));
  }

  T fetch_and(T arg, memory_order order = memory_order_seq_cst) const noexcept
  {
    return __atomic_fetch_and(ptr_, arg, bdroid_detail::to_builtin(order));
  }

  T fetch_or(T arg, memory_order order = memory_order_seq_cst) const noexcept
  {
    return __atomic_fetch_or(ptr_, arg, bdroid_detail::to_builtin(order));
  }

  T fetch_xor(T arg, memory_order order = memory_order_seq_cst) const noexcept
  {
    return __atomic_fetch_xor(ptr_, arg, bdroid_detail::to_builtin(order));
  }

  operator T() const noexcept
  {
    return load();
  }

  T operator=(T desired) const noexcept
  {
    store(desired);
    return desired;
  }

  static constexpr bool is_always_lock_free = __atomic_always_lock_free(sizeof(T), nullptr);

  bool is_lock_free() const noexcept
  {
    return __atomic_is_lock_free(sizeof(T), ptr_);
  }

 private:
  T *ptr_;
};

}  // namespace std

#endif /* !__cpp_lib_atomic_ref */

#endif /* __cplusplus */
