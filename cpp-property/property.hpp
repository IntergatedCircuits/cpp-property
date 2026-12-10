// SPDX-License-Identifier: MIT
#ifndef CPP_PROPERTY_PROPERTY_HPP_
#define CPP_PROPERTY_PROPERTY_HPP_

#include <cstddef>
#include <functional>
#include <utility>
#include <type_traits>

// On MSVC, the PROPERTY macros expand to the native __declspec(property), which is no member at
// all. cl.exe's [[msvc::no_unique_address]] doesn't overlap an empty member with the data of a
// non-empty base class, so the empty-member version would take space in such owners.
// Define CPP_PROPERTY_NO_DECLSPEC to use the empty-member version on MSVC too.
#if defined(_MSC_VER) && !defined(CPP_PROPERTY_NO_DECLSPEC)
#define CPP_PROPERTY_DECLSPEC 1
#else
#define CPP_PROPERTY_DECLSPEC 0
#endif

#if CPP_PROPERTY_DECLSPEC

#define CPP_PROPERTY_RW_(TYPE, NAME, CLASS, GET_ACCESS, GET_FN, SET_ACCESS, SET_FN)                \
    __declspec(property(get = GET_FN, put = SET_FN)) TYPE NAME
#define CPP_PROPERTY_RO_(TYPE, NAME, CLASS, GET_ACCESS, GET_FN)                                    \
    __declspec(property(get = GET_FN)) TYPE NAME
#define CPP_PROPERTY_WO_(TYPE, NAME, CLASS, SET_ACCESS, SET_FN)                                    \
    __declspec(property(put = SET_FN)) TYPE NAME

#else // the empty-member version

// the attribute of the property members, which makes them take no space in their owner
#if defined(CPP_PROPERTY_NO_UNIQUE_ADDRESS)
// defined by the user
#elif defined(_MSC_VER)
// MSVC ignores the standard attribute, it only honors its own (VS 2019 16.9+)
#define CPP_PROPERTY_NO_UNIQUE_ADDRESS [[msvc::no_unique_address]]
#else
#define CPP_PROPERTY_NO_UNIQUE_ADDRESS [[no_unique_address]]
#endif

// offsetof() is only conditionally supported for classes that aren't standard-layout (e.g. that
// mix public and private data members, as property owners usually do), GCC and Clang support it
// for non-virtual bases, but warn about it
#if defined(__GNUC__) || defined(__clang__) // clang-cl doesn't define __GNUC__
#define CPP_PROPERTY_RETURN_OFFSETOF_(CLASS, NAME)                                                 \
    _Pragma("GCC diagnostic push")                                                                 \
        _Pragma("GCC diagnostic ignored \"-Winvalid-offsetof\"") return offsetof(CLASS, NAME);     \
    _Pragma("GCC diagnostic pop")
#else
#define CPP_PROPERTY_RETURN_OFFSETOF_(CLASS, NAME) return offsetof(CLASS, NAME);
#endif

namespace cpp_property
{

/// @brief The common part of the property types that the PROPERTY macros define.
/// A property is an empty member of its owner, of its own type: properties never conflict with
/// each other, so with [[no_unique_address]] they take no space. A property finds its owner
/// at its own address minus its offset in the owner, and calls the owner's getter and setter.
/// @tparam TProp: the property type (CRTP), which provides owner_offset()
/// @tparam TValue: the value type of the property
/// @tparam TOwner: the class that the property is a member of
/// @tparam Getter: the getter, a pointer to a const member function of TOwner,
///         or nullptr for write-only properties
/// @tparam Setter: the setter, a pointer to a member function of TOwner taking the value,
///         or nullptr for read-only properties
template <typename TProp, typename TValue, typename TOwner, auto Getter, auto Setter>
class property_base
{
  public:
    using value_type = TValue;

  protected:
    static constexpr bool gettable = !std::is_null_pointer_v<decltype(Getter)>;
    static constexpr bool settable = !std::is_null_pointer_v<decltype(Setter)>;
    static_assert(gettable || settable);
    static_assert(!gettable || std::is_member_function_pointer_v<decltype(Getter)>,
                  "the getter must be a member function");
    static_assert(!settable || std::is_member_function_pointer_v<decltype(Setter)>,
                  "the setter must be a member function");

    // trivial, so that constructing and copying the owner doesn't execute any property code
    constexpr property_base() noexcept = default;
    constexpr property_base(const property_base&) noexcept = default;
    constexpr property_base& operator=(const property_base&) noexcept = default;
    ~property_base() = default;

    // not pointer-interconvertible: this relies on the implementation, as offsetof() does
    TOwner& owner() noexcept
    {
        return *reinterpret_cast<TOwner*>(reinterpret_cast<char*>(&derived()) -
                                          TProp::owner_offset());
    }
    const TOwner& owner() const noexcept
    {
        return *reinterpret_cast<const TOwner*>(reinterpret_cast<const char*>(&derived()) -
                                                TProp::owner_offset());
    }

    decltype(auto) get() const
        requires gettable
    {
        static_assert(std::is_invocable_v<decltype(Getter), const TOwner&>,
                      "the getter must be a const member function without parameters");
        return std::invoke(Getter, owner());
    }

    void set(TValue value)
        requires settable
    {
        static_assert(std::is_invocable_v<decltype(Setter), TOwner&, TValue>,
                      "the setter must be a member function taking the value");
        std::invoke(Setter, owner(), std::move(value));
    }

  private:
    TProp& derived() noexcept
    {
        static_assert(std::is_empty_v<TProp>, "a property must not hold any state");
        return static_cast<TProp&>(*this);
    }
    const TProp& derived() const noexcept
    {
        static_assert(std::is_empty_v<TProp>, "a property must not hold any state");
        return static_cast<const TProp&>(*this);
    }
};

} // namespace cpp_property

// the beginning of a property type definition, which the access sections follow
#define CPP_PROPERTY_BEGIN_(TYPE, NAME, CLASS, GETTER, SETTER)                                     \
    class NAME##_property_t                                                                        \
        : public ::cpp_property::property_base<NAME##_property_t, TYPE, CLASS, GETTER, SETTER>     \
    {                                                                                              \
        using base_type_ =                                                                         \
            ::cpp_property::property_base<NAME##_property_t, TYPE, CLASS, GETTER, SETTER>;         \
        friend CLASS;                                                                              \
        friend base_type_;                                                                         \
        static std::size_t owner_offset() noexcept { CPP_PROPERTY_RETURN_OFFSETOF_(CLASS, NAME) }  \
        /* only the owner can construct and copy a property: a detached property would access */   \
        /* memory beyond itself */                                                                 \
        constexpr NAME##_property_t() noexcept = default;                                          \
        constexpr NAME##_property_t(const NAME##_property_t&) noexcept = default;                  \
                                                                                                   \
      public:                                                                                      \
        using typename base_type_::value_type;

// the read access section of a property type definition
#define CPP_PROPERTY_GET_(GET_ACCESS)                                                              \
    GET_ACCESS:                                                                                    \
    operator value_type() const                                                                    \
    {                                                                                              \
        return this->get();                                                                        \
    }

// the write access section of a property type definition
#define CPP_PROPERTY_SET_(NAME, SET_ACCESS)                                                        \
    SET_ACCESS:                                                                                    \
    NAME##_property_t& operator=(value_type value)                                                 \
    {                                                                                              \
        this->set(std::move(value));                                                               \
        return *this;                                                                              \
    }

// the more restrictive of two access levels
#define CPP_PROPERTY_MIN_ACCESS_(A, B) CPP_PROPERTY_MIN_ACCESS_##A##_##B##_
#define CPP_PROPERTY_MIN_ACCESS_public_public_ public
#define CPP_PROPERTY_MIN_ACCESS_public_protected_ protected
#define CPP_PROPERTY_MIN_ACCESS_public_private_ private
#define CPP_PROPERTY_MIN_ACCESS_protected_public_ protected
#define CPP_PROPERTY_MIN_ACCESS_protected_protected_ protected
#define CPP_PROPERTY_MIN_ACCESS_protected_private_ private
#define CPP_PROPERTY_MIN_ACCESS_private_public_ private
#define CPP_PROPERTY_MIN_ACCESS_private_protected_ private
#define CPP_PROPERTY_MIN_ACCESS_private_private_ private

// the end of a property type definition, and the property member
#define CPP_PROPERTY_END_(NAME)                                                                    \
    }                                                                                              \
    ;                                                                                              \
    CPP_PROPERTY_NO_UNIQUE_ADDRESS NAME##_property_t NAME

#define CPP_PROPERTY_RW_(TYPE, NAME, CLASS, GET_ACCESS, GET_FN, SET_ACCESS, SET_FN)                \
    CPP_PROPERTY_BEGIN_(TYPE, NAME, CLASS, &CLASS::GET_FN, &CLASS::SET_FN)                         \
    CPP_PROPERTY_GET_(GET_ACCESS)                                                                  \
    CPP_PROPERTY_SET_(NAME, SET_ACCESS)                                                            \
    /* a.x = b.x copies the value, as __declspec(property) does: it reads and writes */            \
    CPP_PROPERTY_MIN_ACCESS_(GET_ACCESS, SET_ACCESS)                                               \
        : NAME##_property_t & operator=(const NAME##_property_t& other)                            \
    {                                                                                              \
        this->set(other.get());                                                                    \
        return *this;                                                                              \
    }                                                                                              \
    CPP_PROPERTY_END_(NAME)

#define CPP_PROPERTY_RO_(TYPE, NAME, CLASS, GET_ACCESS, GET_FN)                                    \
    CPP_PROPERTY_BEGIN_(TYPE, NAME, CLASS, &CLASS::GET_FN, nullptr)                                \
    CPP_PROPERTY_GET_(GET_ACCESS)                                                                  \
                                                                                                   \
  private:                                                                                         \
    /* only for the owner's copy assignment, where it does nothing */                              \
    constexpr NAME##_property_t& operator=(const NAME##_property_t&) noexcept = default;           \
    CPP_PROPERTY_END_(NAME)

#define CPP_PROPERTY_WO_(TYPE, NAME, CLASS, SET_ACCESS, SET_FN)                                    \
    CPP_PROPERTY_BEGIN_(TYPE, NAME, CLASS, nullptr, &CLASS::SET_FN)                                \
    CPP_PROPERTY_SET_(NAME, SET_ACCESS)                                                            \
                                                                                                   \
  private:                                                                                         \
    /* only for the owner's copy assignment, where it does nothing */                              \
    constexpr NAME##_property_t& operator=(const NAME##_property_t&) noexcept = default;           \
    CPP_PROPERTY_END_(NAME)

#endif // CPP_PROPERTY_DECLSPEC

/// @brief This macro creates a property field of a class with a given getter and setter
/// member function, which must be declared before the property.
/// Assigning a property from another property (a.x = b.x) copies the value. Copy assigning
/// the owner also calls the setter with the getter's value (except with __declspec(property)).
/// @param TYPE: the data type of the property
/// @param NAME: the name of the property member variable
/// @param CLASS: the name of the property owning class
/// @param GET_ACCESS: get access level of the property: public, protected or private
///        (with __declspec(property), the access of the getter applies instead)
/// @param GET_FN: name of the property getter: a const member function without parameters
/// @param SET_ACCESS: set access level of the property: public, protected or private
///        (with __declspec(property), the access of the setter applies instead)
/// @param SET_FN: name of the property setter: a member function taking the value
#define PROPERTY(TYPE, NAME, CLASS, GET_ACCESS, GET_FN, SET_ACCESS, SET_FN)                        \
    CPP_PROPERTY_RW_(TYPE, NAME, CLASS, GET_ACCESS, GET_FN, SET_ACCESS, SET_FN)

/// @brief This macro creates a read-only property field of a class with a given getter
/// member function, which must be declared before the property.
/// @param TYPE: the data type of the property
/// @param NAME: the name of the property member variable
/// @param CLASS: the name of the property owning class
/// @param GET_ACCESS: get access level of the property: public, protected or private
///        (with __declspec(property), the access of the getter applies instead)
/// @param GET_FN: name of the property getter: a const member function without parameters
#define PROPERTY_RO(TYPE, NAME, CLASS, GET_ACCESS, GET_FN)                                         \
    CPP_PROPERTY_RO_(TYPE, NAME, CLASS, GET_ACCESS, GET_FN)

/// @brief This macro creates a write-only property field of a class with a given setter
/// member function, which must be declared before the property.
/// @param TYPE: the data type of the property
/// @param NAME: the name of the property member variable
/// @param CLASS: the name of the property owning class
/// @param SET_ACCESS: set access level of the property: public, protected or private
///        (with __declspec(property), the access of the setter applies instead)
/// @param SET_FN: name of the property setter: a member function taking the value
#define PROPERTY_WO(TYPE, NAME, CLASS, SET_ACCESS, SET_FN)                                         \
    CPP_PROPERTY_WO_(TYPE, NAME, CLASS, SET_ACCESS, SET_FN)

#endif // CPP_PROPERTY_PROPERTY_HPP_
