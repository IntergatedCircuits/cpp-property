# Properties for C++!

This single C++20 header gives free (as in no added size) [properties][wikipedia] to your classes:
member syntax (`t.celsius = 21;`, `int c = t.celsius;`) that calls the class's getter and setter.

```cpp
#include <cpp-property/property.hpp>

class temperature
{
  public:
    int celsius() const { return millicelsius_ / 1000; }
    void set_celsius(int c) { millicelsius_ = c * 1000; }
    int kelvin() const { return celsius() + 273; }

  private:
    int millicelsius_ = 0;

  public:
    PROPERTY(int, C, temperature, public, celsius, public, set_celsius);
    PROPERTY_RO(int, K, temperature, public, kelvin);
};
static_assert(sizeof(temperature) == sizeof(int));

temperature t;
t.C = 21;     // t.set_celsius(21)
int k = t.K;  // t.kelvin(): 294
// t.K = 300; // error: read-only
```

| Macro | |
|---|---|
| `PROPERTY(TYPE, NAME, CLASS, GET_ACCESS, GET_FN, SET_ACCESS, SET_FN)` | read-write property |
| `PROPERTY_RO(TYPE, NAME, CLASS, GET_ACCESS, GET_FN)` | read-only property |
| `PROPERTY_WO(TYPE, NAME, CLASS, SET_ACCESS, SET_FN)` | write-only property |

- The getter is a const member function without parameters, the setter a member function taking
  the value. Both must be declared before the property.
- The access levels (`public`, `protected`, `private`) restrict reading and writing the property
  separately. Assigning one property from another (`a.x = b.x`) copies the value, which needs
  both.

## How it works

Each property is an empty member of its own nested type, declared `[[no_unique_address]]`, so it
takes no space. The property finds its owner at its own address minus its `offsetof()` in the
owner, and calls the owner's getter or setter.

- Copying the owner doesn't execute any property code: a property's copy constructor is trivial,
  but private, and only the owner may use it. A property can't be copied out of its owner, as a
  detached copy would access memory beyond itself. So `auto c = t.C;` doesn't compile, while
  `int c = t.C;` does.
- Assigning the owner assigns its properties too, and the read-write properties call the setter
  with the source's value (after the data members were copied).
- `offsetof()` is only conditionally supported for classes that aren't standard-layout, such as
  owners that mix private data with public properties. GCC, Clang and MSVC support it for classes
  without virtual bases. The cast from the property to its owner relies on the implementation too.

## MSVC

MSVC ignores `[[no_unique_address]]`, and its own `[[msvc::no_unique_address]]` doesn't overlap
an empty member with the data of a non-empty base class. So on MSVC (also clang-cl), the macros
expand to the native `__declspec(property)`, which is no member at all.
Define `CPP_PROPERTY_NO_DECLSPEC` to use the empty-member version there too.

Differences of `__declspec(property)`:
- The access of the getter and setter applies, instead of `GET_ACCESS` and `SET_ACCESS`.
- An assignment is the setter call, so it can't be chained (`a.x = b.x = 1`).
- `auto c = t.C;` deduces the value type.
- Assigning the owner doesn't call the setters.
- cl.exe (toolset 14.44) calls the getter of the class declaring the property non-virtually on a
  complete object of a derived class (it does dispatch through references).

Portable code uses the common subset: no chained assignments, no `auto` copies, and getters and
setters with the same access as their properties.

## Building and testing

The library is header-only; with CMake, link the `cpp-property::cpp-property` target
(`add_subdirectory`, or `find_package(cpp-property CONFIG REQUIRED)` after installing).

The unit tests use [boost.ut](https://github.com/boost-ext/ut), fetched with CPM:

```sh
cmake -S . -B build/gcc -DCMAKE_CXX_COMPILER=g++
cmake --build build/gcc
ctest --test-dir build/gcc --output-on-failure
```

`cpp-property-sized-test` runs the same tests with properties that take space (and without
`__declspec(property)` on MSVC), so that they aren't at the start of their owners: it checks that
a property finds its owner at any offset.

From WSL, `tools/wsl-msvc.sh` builds and tests with the MSVC toolchain of the Windows host
(Visual Studio 2022+ with the C++ workload). Pass `--fresh` to reconfigure, `--build-type Debug`
for a debug build, and ctest arguments after `--`.

[wikipedia]: https://en.wikipedia.org/wiki/Property_(programming)
