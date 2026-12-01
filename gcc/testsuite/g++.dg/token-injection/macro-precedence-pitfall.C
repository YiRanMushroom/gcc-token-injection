// P4380R1 §3, project form (raw-token macro) — arguments are raw tokens, the expansion in expression position is one primary-expression: id!(1 + 2) * 3 is 9
// The paper's `__macro id(int x)` gives `id!(1 + 2) * 3 == 9` because its
// typed parameter is a parsed expression and `\(x)` is one token standing for
// it (not-planned/paper-macro-forms.C).  PROJECT DESIGN (milestones-r1.md,
// M4): arguments are raw tokens.  DECIDED (M4): in expression position the
// expansion is parsed as one complete expression and the call is a
// primary-expression, as if the expansion were written in parentheses.  The
// draft of this test assumed in-place parsing among the surrounding tokens
// (7, the C macro pitfall); what is left of the pitfall is inside the
// expansion, between the arguments.
// The same holds for the impl of a `macro_expr` declaration (M8): it gets
// tokens too.  One difference: there the expansion is parsed as ONE
// expression (m8/basic.C).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>
#include <vector>

// Raw-token macros receive everything between the brackets as ONE sequence;
// a macro that wants several arguments splits it itself.  M5 provides
// std::meta::my_split_commas; M4 tests carry their own (P4380R1 §3.12).
consteval auto my_split_commas(std::meta::token_sequence r) -> std::vector<std::meta::token_sequence> {
    using namespace std::meta;
    auto out = std::vector<token_sequence>(1);
    int depth = 0;
    for (token t : r) {
        if (token_kind_of(t) == token_kind::punctuator) {
            switch (punctuator_of(t)) {
            case punctuator::left_paren: case punctuator::left_square: case punctuator::left_brace:
                ++depth; break;
            case punctuator::right_paren: case punctuator::right_square: case punctuator::right_brace:
                --depth; break;
            case punctuator::comma:
                if (depth == 0) { out.emplace_back(); continue; }
                break;
            default: break;
            }
        }
        out.back() += t;
    }
    return out;
}

using seq = std::meta::token_sequence;

// The pitfall.
consteval auto id(seq, seq x) -> seq { return ^^{ \(x) }; }
static_assert(id!(1 + 2) * 3 == 9);
static_assert(3 * id!(1 + 2) == 9);
static_assert(-id!(1 + 2) == -3);

// The parenthesized form.
consteval auto pid(seq, seq x) -> seq { return ^^{ (\(x)) }; }
static_assert(pid!(1 + 2) * 3 == 9);
static_assert(3 * pid!(1 + 2) == 9);
static_assert(-pid!(1 + 2) == -3);

// The same for an expansion that does not come from an argument.
consteval auto sum(seq, seq) -> seq { return ^^{ 1 + 2 }; }
consteval auto psum(seq, seq) -> seq { return ^^{ (1 + 2) }; }
static_assert(2 * sum!() == 6);
static_assert(sum!() * 2 == 6);
static_assert(2 * psum!() == 6);

// Two places need parentheses: around each argument where it is used, and
// around the whole expansion.
consteval auto bad_mul(seq, seq args_) -> seq { auto parts_ = my_split_commas(args_); seq a = parts_[0]; seq b = parts_[1]; return ^^{ \(a) * \(b) }; }
consteval auto mul(seq, seq args_) -> seq { auto parts_ = my_split_commas(args_); seq a = parts_[0]; seq b = parts_[1]; return ^^{ ((\(a)) * (\(b))) }; }
static_assert(bad_mul!(1 + 1, 2 + 2) == 5);
static_assert(mul!(1 + 1, 2 + 2) == 8);
static_assert(100 / bad_mul!(5, 2) == 10);
static_assert(100 / mul!(5, 2) == 10);

// No conversion and no fixed type either: the paper's `decltype(id!(2L))` is
// `int`; here it is whatever the tokens mean.
static_assert(__is_same(decltype(pid!(2L)), long));
static_assert(__is_same(decltype(id!(2L)), long));

// No evaluate-once guarantee: an argument interpolated twice is evaluated
// twice, silently (the paper's §3.3 diagnostic needs expression arguments).
consteval auto twice(seq, seq x) -> seq { return ^^{ ((\(x)) + (\(x))) }; }
constexpr int two_evals() {
  int n = 0;
  auto next = [&] { return ++n; };
  int r = twice!(next());
  return n * 10 + r;
}
static_assert(two_evals() == 23);

// A comma at top level of the expansion is the comma operator: the
// expansion is one expression.
constexpr int count(auto... v) { return sizeof...(v); }
consteval auto pair(seq, seq) -> seq { return ^^{ 1, 2 }; }
static_assert(count(pair!()) == 1);
static_assert(count((pair!())) == 1);
