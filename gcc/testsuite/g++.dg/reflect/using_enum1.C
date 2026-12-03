// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }
// [enum.udecl]: a using-enum-declaration is equivalent to using-declarations
// for the enumerators, and [expr.reflect] makes reflecting a name that a
// using-declarator introduced ill-formed.

enum class Color { R, G, B };
struct S { using enum Color; };
struct U { using Color::B; };
template <class> struct TS { using enum Color; };

constexpr auto a = ^^S::R;	// { dg-error "cannot be applied to a using-declaration" }
constexpr auto b = ^^U::B;	// { dg-error "cannot be applied to a using-declaration" }
constexpr auto c = ^^TS <int>::G;	// { dg-error "cannot be applied to a using-declaration" }

template <class T> constexpr auto d = ^^T::R;	// { dg-error "cannot be applied to a using-declaration" }
constexpr auto e = d <S>;	// { dg-message "required from here" }

// The enumerators themselves can be reflected, and used through S.
static_assert ([: ^^Color::R :] == S::R);
static_assert (^^Color::R != ^^Color::G);
