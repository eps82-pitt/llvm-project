//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03

// <unordered_map>, <unordered_set>

// Self-move-assignment must not lose track of the size of the bucket array, which would cause it to be passed to
// deallocate() with the wrong size. As an extension, libc++ leaves the container unchanged.
// See https://llvm.org/PR250386.

#include <cassert>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>

std::map<void*, std::size_t> allocations;

template <class T, class Propagate>
struct checking_allocator {
  using value_type                             = T;
  using propagate_on_container_move_assignment = Propagate;

  template <class U>
  struct rebind {
    using other = checking_allocator<U, Propagate>;
  };

  checking_allocator() = default;
  template <class U>
  checking_allocator(const checking_allocator<U, Propagate>&) noexcept {}

  T* allocate(std::size_t n) {
    T* p           = std::allocator<T>().allocate(n);
    allocations[p] = n;
    return p;
  }

  void deallocate(T* p, std::size_t n) {
    auto it = allocations.find(p);
    assert(it != allocations.end());
    assert(it->second == n);
    allocations.erase(it);
    std::allocator<T>().deallocate(p, n);
  }

  template <class U>
  bool operator==(const checking_allocator<U, Propagate>&) const noexcept {
    return true;
  }
  template <class U>
  bool operator!=(const checking_allocator<U, Propagate>&) const noexcept {
    return false;
  }
};

template <class Container>
void test(std::initializer_list<typename Container::value_type> init) {
  {
    Container c(init);
    const Container expected = c;
    const auto buckets       = c.bucket_count();

    Container& alias = c; // avoid -Wself-move
    c                = std::move(alias);

    assert(c == expected);
    assert(c.bucket_count() == buckets);
    c.rehash(100);
    assert(c == expected);
  }
  assert(allocations.empty());
}

template <class Propagate>
void test_all() {
  using Hash  = std::hash<int>;
  using Eq    = std::equal_to<int>;
  using SetAl = checking_allocator<int, Propagate>;
  using MapAl = checking_allocator<std::pair<const int, int>, Propagate>;

  test<std::unordered_set<int, Hash, Eq, SetAl>>({});
  test<std::unordered_set<int, Hash, Eq, SetAl>>({1, 2, 3});
  test<std::unordered_multiset<int, Hash, Eq, SetAl>>({1, 1, 2, 3});
  test<std::unordered_map<int, int, Hash, Eq, MapAl>>({{1, 1}, {2, 2}, {3, 3}});
  test<std::unordered_multimap<int, int, Hash, Eq, MapAl>>({{1, 1}, {1, 2}, {3, 3}});
}

int main(int, char**) {
  test_all<std::true_type>();
  test_all<std::false_type>();

  return 0;
}
