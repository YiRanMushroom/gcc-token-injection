// \( ) takes a token sequence, a token or a reflection; anything else is an
// error (user decision 2026-12-04, IMPLEMENTATION_NOTES "Interpolation takes
// no plain values"), at the operand, in templates where they are
// instantiated.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <string_view>

struct P { int a, b; };
constexpr int k = 3;

constexpr auto t1 = ^^{ \(P{1, 2}) };   // { dg-error "takes a token sequence, a token or a reflection, not a value of type 'P'" }
constexpr auto t2 = ^^{ \(1.5) };       // { dg-error "not a value of type 'double'" }
constexpr auto t3 = ^^{ \(nullptr) };   // { dg-error "not a value of type 'std::nullptr_t'" }
constexpr auto t4 = ^^{ \(k) };         // { dg-error "not a value of type 'const int'" }
constexpr auto t5 = ^^{ $k };           // { dg-error "not a value of type 'const int'" }
constexpr auto t6 = ^^{ ${k + 1} };     // { dg-error "not a value of type 'int'" }
constexpr auto t7 = ^^{ \(std::string_view("x")) };  // { dg-error "not a value of type" }
// { dg-message "a value is inserted as '.\\(std::meta::reflect_constant\\(v\\)\\)'" "" { target *-*-* } 0 }

template <class T>
consteval std::meta::token_sequence f(T v) { return ^^{ \(v) }; }  // { dg-error "not a value of type 'int'" }
constexpr auto t8 = f(1);
constexpr auto t9 = f(^^int);   // a reflection: fine

template <class... Ts>
consteval std::meta::token_sequence g(Ts... vs) { return ^^{ \(vs...) }; }  // { dg-error "not a value of type 'long int'" }
constexpr auto t10 = g(^^int, 2l);

// Accepted.
struct R { consteval operator std::meta::info() const { return ^^int; } };
constexpr auto ok1 = ^^{ \(std::meta::reflect_constant(k)) \(^^k) \(R{}) \(std::meta::id("a"))
			 \(std::meta::operators::op_plus) \(std::meta::punctuator::comma) \(^^{ x }) };
