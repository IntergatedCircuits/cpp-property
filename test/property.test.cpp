// SPDX-License-Identifier: MIT
#include "cpp-property/property.hpp"
#include <string>
#include <boost/ut.hpp>
#include <type_traits>

using namespace boost::ut;

// the cpp-property-sized-test build defines CPP_PROPERTY_NO_UNIQUE_ADDRESS empty, so that the
// properties take space, and aren't at the start of their owners: this checks that a property
// finds its owner at any offset
#ifdef CPP_PROPERTY_TEST_SIZED
#define ASSERT_ZERO_SIZE(...) static_assert(true)
#else
#define ASSERT_ZERO_SIZE(...) static_assert(__VA_ARGS__)
#endif

namespace
{

// the value of a property, through its conversion
// (generic code, as boost.ut's `that %`, would copy the property itself)
template <typename T>
T value_of(T value)
{
    return value;
}

template <typename T>
concept readable_x = requires(const T& t) { static_cast<int>(t.x); };
template <typename T>
concept writable_x = requires(T& t) { t.x = 1; };
template <typename T>
concept copy_assignable_x = requires(T& a, const T& b) { a.x = b.x; };

#if !CPP_PROPERTY_DECLSPEC
// a property must not be constructed, copied or moved out of its owner,
// a detached property would access memory beyond itself
template <typename TProp>
constexpr bool detached =
    std::is_default_constructible_v<TProp> || std::is_copy_constructible_v<TProp> ||
    std::is_move_constructible_v<TProp>;
#endif

class point
{
  public:
    point() = default;
    point(int x, int y) : x_(x), y_(y) {}

    int get_x() const { return x_; }
    void set_x(int value)
    {
        x_ = value;
        ++x_sets_;
    }
    int get_y() const { return y_; }
    void set_y(int value) { y_ = value; }
    int x_sets() const { return x_sets_; }

  private:
    int x_{};
    int y_{};
    int x_sets_{};

  public:
    PROPERTY(int, x, point, public, get_x, public, set_x);
    PROPERTY(int, y, point, public, get_y, public, set_y);
};

// zero-size, and copying doesn't execute any property code
ASSERT_ZERO_SIZE(sizeof(point) == 3 * sizeof(int));
static_assert(std::is_trivially_copy_constructible_v<point>);
static_assert(std::is_trivially_destructible_v<point>);
static_assert(std::is_nothrow_move_constructible_v<point>);
static_assert(readable_x<point>);
static_assert(writable_x<point>);
static_assert(copy_assignable_x<point>);
static_assert(readable_x<const point>);
static_assert(!writable_x<const point>);
#if !CPP_PROPERTY_DECLSPEC
static_assert(!detached<decltype(point::x)>);
static_assert(std::is_same_v<decltype(point::x)::value_type, int>);
#endif

class gauge
{
  public:
    explicit gauge(int level) : level_(level) {}

    int level() const { return level_; }
    void reset() { x = 0; }

  private:
    void set_level(int level) { level_ = level; }
    int level_;

  public:
    PROPERTY(int, x, gauge, public, level, private, set_level);
};
ASSERT_ZERO_SIZE(sizeof(gauge) == sizeof(int));
static_assert(readable_x<gauge>);
static_assert(!writable_x<gauge>);
static_assert(!copy_assignable_x<gauge>);
static_assert(std::is_copy_assignable_v<gauge>);

class secret
{
  public:
    void set_value(int value) { value_ = value; }
    int peek() const { return x; }

  private:
    int get_value() const { return value_; }
    int value_{};

  public:
    PROPERTY(int, x, secret, private, get_value, public, set_value);
};
static_assert(!readable_x<secret>);
static_assert(writable_x<secret>);
static_assert(!copy_assignable_x<secret>);

class counter
{
  public:
    explicit counter(int count) : count_(count) {}
    int get_count() const noexcept { return count_; }

  private:
    int count_;

  public:
    PROPERTY_RO(int, x, counter, public, get_count);
};
ASSERT_ZERO_SIZE(sizeof(counter) == sizeof(int));
static_assert(std::is_trivially_copyable_v<counter>);
static_assert(readable_x<counter>);
static_assert(!writable_x<counter>);
static_assert(!copy_assignable_x<counter>);
#if !CPP_PROPERTY_DECLSPEC
static_assert(!detached<decltype(counter::x)>);
#endif

class sink
{
  public:
    int last() const { return last_; }
    void write(int value) { last_ = value; }

  private:
    int last_{};

  public:
    PROPERTY_WO(int, x, sink, public, write);
};
ASSERT_ZERO_SIZE(sizeof(sink) == sizeof(int));
static_assert(std::is_trivially_copyable_v<sink>);
static_assert(!readable_x<sink>);
static_assert(writable_x<sink>);
static_assert(!copy_assignable_x<sink>);
static_assert(!writable_x<const sink>);
#if !CPP_PROPERTY_DECLSPEC
static_assert(!detached<decltype(sink::x)>);
#endif

// getters returning a reference, setters taking one
class person
{
  public:
    const std::string& get_name() const { return name_; }
    void set_name(const std::string& value) { name_ = value; }

  private:
    std::string name_;

  public:
    PROPERTY(std::string, name, person, public, get_name, public, set_name);
};
ASSERT_ZERO_SIZE(sizeof(person) == sizeof(std::string));

// a polymorphic owner, with a virtual getter
class shape
{
  public:
    virtual ~shape() = default;
    shape() = default;
    shape(const shape&) = default;
    shape& operator=(const shape&) = default;

    virtual int get_sides() const { return sides_; }
    void set_sides(int value) { sides_ = value; }

  private:
    int sides_{3};

  public:
    PROPERTY(int, sides, shape, public, get_sides, public, set_sides);
};
struct shape_data
{
    virtual ~shape_data() = default;
    int sides_;
};
ASSERT_ZERO_SIZE(sizeof(shape) == sizeof(shape_data));

class square : public shape
{
  public:
    int get_sides() const override { return 4; }
};

// an owner whose data is in a non-empty base class, where cl.exe's [[msvc::no_unique_address]]
// doesn't overlap the property with the data
struct size_data
{
    int width_{};
};
class rect : public size_data
{
  public:
    int width() const { return width_; }
    void set_width(int width) { width_ = width; }
    PROPERTY(int, w, rect, public, width, public, set_width);
};
#if !defined(_MSC_VER) || CPP_PROPERTY_DECLSPEC
ASSERT_ZERO_SIZE(sizeof(rect) == sizeof(size_data));
#endif

// a class template owner
template <typename T>
class box
{
  public:
    T get() const { return value_; }
    void put(T value) { value_ = value; }

  private:
    T value_{};

  public:
    PROPERTY(T, x, box, public, get, public, put);
};
ASSERT_ZERO_SIZE(sizeof(box<char>) == sizeof(char));
ASSERT_ZERO_SIZE(sizeof(box<double>) == sizeof(double));
static_assert(readable_x<box<int>>);
static_assert(writable_x<box<int>>);

} // namespace

const suite<"property"> property_suite = []
{
    "read_write"_test = []
    {
        point p{1, 2};
        expect(that % value_of<int>(p.x) == 1);
        expect(that % value_of<int>(p.y) == 2);

        p.x = 10;
        p.y = 20;
        expect(that % p.get_x() == 10);
        expect(that % p.get_y() == 20);
        expect(that % p.x_sets() == 1);

        const int sum = p.x + p.y;
        expect(that % sum == 30);

        // no chained assignment (p.x = p.y = 5): __declspec(property)'s assignment is the setter
        // call
        p.y = 5;
        p.x = p.y;
        expect(that % p.get_x() == 5 and that % p.get_y() == 5);

        const point& cp = p;
        expect(that % value_of<int>(cp.x) == 5);
    };

    "each_owner_its_own_value"_test = []
    {
        point a{1, 2};
        point b{3, 4};
        point points[] = {{5, 6}, {7, 8}};
        expect(that % value_of<int>(a.x) == 1 and that % value_of<int>(a.y) == 2);
        expect(that % value_of<int>(b.x) == 3 and that % value_of<int>(b.y) == 4);
        expect(that % value_of<int>(points[0].y) == 6 and that % value_of<int>(points[1].x) == 7);
        points[1].y = 0;
        expect(that % value_of<int>(points[0].y) == 6 and that % points[1].get_y() == 0);
    };

    "property_assignment_copies_the_value"_test = []
    {
        point a{1, 2};
        const point b{3, 4};
        a.x = b.y;
        expect(that % a.get_x() == 4);
        a.y = a.x;
        expect(that % a.get_y() == 4);
        a.x = b.x;
        expect(that % a.get_x() == 3);
        expect(that % b.get_x() == 3 and that % b.get_y() == 4);
    };

    "owner_copy"_test = []
    {
        point a{1, 2};
        point b{a};
        expect(that % value_of<int>(b.x) == 1 and that % value_of<int>(b.y) == 2);
        expect(that % b.x_sets() == 0);

        point c{};
        c = a;
        expect(that % value_of<int>(c.x) == 1 and that % value_of<int>(c.y) == 2);
        // the empty-member property's copy assignment calls the setter, after the data members
        // were copied
        expect(that % c.x_sets() == (CPP_PROPERTY_DECLSPEC ? 0 : 1));
        b.x = 100;
        expect(that % value_of<int>(a.x) == 1);

        point d{};
        d = std::move(b);
        expect(that % value_of<int>(d.x) == 100);
    };

    "private_setter"_test = []
    {
        gauge g{7};
        expect(that % value_of<int>(g.x) == 7);
        g.reset();
        expect(that % value_of<int>(g.x) == 0);
        const gauge h{3};
        g = h;
        expect(that % value_of<int>(g.x) == 3);
    };

    "private_getter"_test = []
    {
        secret s;
        s.x = 42;
        expect(that % s.peek() == 42);
    };

    "read_only"_test = []
    {
        counter c{5};
        expect(that % value_of<int>(c.x) == 5);
        counter d{6};
        d = c;
        expect(that % value_of<int>(d.x) == 5);
    };

    "write_only"_test = []
    {
        sink s;
        s.x = 3;
        expect(that % s.last() == 3);
        sink t;
        t = s;
        expect(that % t.last() == 3);
    };

    "references"_test = []
    {
        person p;
        p.name = "Ada";
        const std::string name = p.name;
        expect(that % name == std::string{"Ada"});
        expect(that % p.get_name() == std::string{"Ada"});
    };

    "polymorphic_owner"_test = []
    {
        shape triangle;
        square sq;
        expect(that % value_of<int>(triangle.sides) == 3);
#if !CPP_PROPERTY_DECLSPEC
        // cl.exe (toolset 14.44) calls shape::get_sides() here, on a complete object of the
        // derived class (it does dispatch through references)
        expect(that % value_of<int>(sq.sides) == 4);
#endif
        triangle.sides = 5;
        expect(that % triangle.get_sides() == 5);
        const square& sq_ref = sq;
        expect(that % value_of<int>(sq_ref.sides) == 4);
        const shape& s = sq;
        expect(that % value_of<int>(s.sides) == 4);
    };

    "owner_data_in_base_class"_test = []
    {
        rect r;
        r.w = 8;
        expect(that % r.width_ == 8);
        expect(that % value_of<int>(r.w) == 8);
    };

    "template_owner"_test = []
    {
        box<int> b;
        b.x = 12;
        expect(that % b.get() == 12);
        box<double> d;
        d.x = 0.5;
        expect(that % value_of<double>(d.x) == 0.5);
    };

#if defined(CPP_PROPERTY_TEST_SIZED)
    "nonzero_offsets"_test = []
    {
        point p{1, 2};
        rect r;
        expect(static_cast<const void*>(&p.y) != static_cast<const void*>(&p));
        expect(static_cast<const void*>(&r.w) != static_cast<const void*>(&r));
    };
#endif
};

int main() {}
